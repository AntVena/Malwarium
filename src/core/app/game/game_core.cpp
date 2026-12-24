#include "core/app/game.h"

#include <algorithm>
#include <cstdio>

#include "tunables.h"
#include "version.h"
#include "core/render/canvas.h"   // kHeartbeatMs/kCombatAnimMs: the tick cadences
#include "core/ui/combat_screen.h"
#include "core/ui/items_screen.h"
#include "core/ui/modals.h"
#include "core/ui/stat_pages.h"    // StatSources: what the STAT index opens over

namespace mal {

Game::Game(StartMode mode, const char* hatchedCreature, ISaveStore* store, uint32_t seed)
    : registry_(ContentRegistry::embedded()), store_(store), rng_(seed) {
    player_.bag = Inventory::starting();
    player_.pet.mods = ModSlots::starting();
    player_.pet.moves = MoveLoadout::startingForLine(registry_, nullptr);  // overwritten below

    // The palette index lives outside this object (core/render/palette.h) (a drawing
    // call reads it without being handed it), so a Game sets its theme explicitly. A
    // save read below re-states it with whatever the operator chose.
    setThemePick(settings_.theme);

    // Boot from a persisted save when one exists. A valid blob
    // always restores the lifetime/economy/rack state; if it also names a live
    // active pet, we go straight to idle on it. A blob with an empty active pet
    // (vacated by Store) restores the rack but resumes at the Hatch.
    if (store_) {
        SaveData d;
        if (deserializeSave(store_->load(), d)) {
            applySave(d);
            if (d.firmwareCode < kFirmwareVersionCode) grantPatchBuff();
            if (player_.pet.creature) { show(Nav::Idle); return; }
            startHatch();   // active save was vacated mid-Store; rack survives
            return;
        }
    }

    if (mode == StartMode::Hatched) {
        // Test/dev seam: skip the egg, start on a raised pet.
        // Creature is a parameter so the start pet is flexible (dev_config.h).
        installPet(registry_.creature(hatchedCreature));
        seams_.awayDigestOn = false;   // see enableAwayDigest
        // A raised pet's operator has met every first-run tip, and a seam pet that stopped
        // to explain itself would be a different pet from the one every gate written
        // against it expects. Set on the record rather than through markTipSeen, so
        // starting on the seam does not itself dirty the save.
        for (Tip t : {Tip::MenuOpened, Tip::CareFed, Tip::CareFrag,
                      Tip::CareHappy, Tip::FirstWalk, Tip::FirstError,
                      Tip::NearTheLine, Tip::FirstCache})
            player_.op.reveals.setTipSeen(t);
        player_.pet.generation = 1;       // the seam pet is the first generation
        player_.op.petsRaised = 1;
        player_.pet.moves = MoveLoadout::startingForLine(registry_,
                                                         player_.pet.creature ? player_.pet.creature->line : nullptr);
        stampSlotKinds();      // this is a pet install too: lock its slots
        // startingForLine's auto-equip may not match THIS creature's stamped slot 0
        // kind: drop it if it no longer fits (e.g. a Defend-first line vs. an
        // Attack-first slotKinds row; see embedded_content).
        enforceSlotKindInvariant();
    } else {
        // Real first boot: empty save -> Decryption Hatch.
        startHatch();
    }
}

bool Game::petReplicates() const {
    // an egg has no copies; nor has an empty save
    if (!player_.pet.hatched()) return false;
    const CreatureLine* line = registry_.creatureLine(player_.pet.creature->line);
    return line && hasLinePassive(line->passives, LinePassive::Replication);
}

int Game::idleCompanionCount() const {
    if (!petReplicates()) return 0;
    // One more copy per stage raised, which is Nodeatode's own hint text made visible:
    // a Process worm has found one friend, and by the Daemon the family fills every
    // replication slot the line ever gets. The clamp is what keeps the two agreeing if
    // a fifth stage or a fourth slot ever lands.
    const int byStage = stageIndex(player_.pet.creature->stage);
    return byStage < kWormReplicaSlots ? byStage : kWormReplicaSlots;
}

// --- Tick ------------------------------------------------------------------

bool Game::tick(uint32_t nowMs) {
    nowMs_ = nowMs;
    bool changed = dirty_;
    dirty_ = false;
    // All six run, in this order, every tick. None is skipped on an early answer,
    // because each step feeds the next (the model clock feeds the heartbeat, the
    // heartbeat feeds the lifecycle gates). Keep this order. Each reports
    // separately whether the screen has to be repainted.
    if (tickModelClocks(nowMs))  changed = true;
    if (tickHeartbeat(nowMs))    changed = true;
    if (tickAnimClocks(nowMs))   changed = true;
    if (tickLifecycle())         changed = true;
    if (tickHeldGestures(nowMs)) changed = true;
    if (tickIdleDefocus(nowMs))  changed = true;
    return changed;
}

// The pet clock and the sweeps that do not answer to a beat: the achievement sweep and
// its banner queue, the duel handshake, the model decay this tick pays for, Bandwidth
// regen, the Boot-Sector incubation countdown, and the audit-capture policy windows.
// Everything here is measured in real elapsed ms against its own anchor.
bool Game::tickModelClocks(uint32_t nowMs) {
    bool changed = false;
    // Achievements: one rate-limited sweep catches every countable row without a
    // dedicated call at each of the dozens of sites that could move a counter (a Bits
    // credit, a boss round, a network resolve, a rig purchase). Then the announcement
    // queue, which only ever raises a banner while the home screen is up.
    if (lastAchSweepMs_ == 0 || nowMs_ - lastAchSweepMs_ >= kAchSweepIntervalMs) {
        lastAchSweepMs_ = nowMs_;
        sweepAchievements();
    }
    tickAchievementBanner();

    // Duel session upkeep (game_pvp.cpp): repeat whatever frame is holding the
    // handshake open, and time an unanswered one out. A no-op whenever no duel is in
    // flight, which is nearly always.
    pvpTick();

    // Decay the pet clock by the real elapsed time (event-driven, fractional
    // accumulation is carried in the model). The raising loop now owns Hunger.
    // Vitals are frozen while the pet is an egg (an egg doesn't get hungry) and
    // during the decrypt modal, but lastModelMs_ still advances so post-hatch
    // decay starts clean, and Bandwidth still regenerates (so the egg can be
    // walked to accelerate its hatch).
    if (nowMs_ > lastModelMs_) {
        const uint32_t elapsed = nowMs_ - lastModelMs_;
        if (player_.pet.hatched())
            tickHungerAndAwardXp(elapsed);      // no pet (empty save / line-select): nothing decays
        // Bandwidth regenerates slowly over real active time, whether or not
        // EXPL is open, so a walk cannot be farmed in one sitting but recovers
        // between sessions.
        // The interval is per PET (bandwidthRegenMinutes: Tiramisudo shaves it).
        bandwidth_.refill(elapsed, bandwidthRegenMinutes() * 60u * 1000u, bandwidthMax(),
                          linkAggregatorUnlocked(), kLinkAggregatorPct);
        // Boot-Sector incubation clock (egg-at-idle): counts down in real time while the
        // egg sits at idle. Held on every screen that is part of the hatch (its row says
        // Incubation::Holds, and why). Reaching 0 out here auto-hatches straight to
        // Process (no soft-lock if the player never opens any of them).
        //
        // Note what Pet::inEggPhase means for anything that shaves the clock from OUTSIDE
        // this block: it requires a remainder above zero, so an egg shaved straight to 0
        // elsewhere leaves the phase in the same instant and this will never see it.
        // Such a caller has to hatch the egg itself: Game::finishIsolation does.
        if (player_.pet.inEggPhase() && screenRow(nav_).incubation == Incubation::Runs) {
            player_.pet.bootHatchRemainMs = player_.pet.bootHatchRemainMs > elapsed
                                     ? player_.pet.bootHatchRemainMs - elapsed : 0;
            if (player_.pet.bootHatchRemainMs == 0) { completeHatch(); changed = true; }
        }
    }
    lastModelMs_ = nowMs_;
    player_.pet.armed.lapseBuffs(lifetimeUptimeMs());
    player_.op.cant.lapseFlagLocks(lifetimeUptimeMs());

    // Audit-capture policy: expire the hot-broadcast window and
    // clear the re-arm cooldown on schedule (runtime-only timing; no radio here).
    auditCapture_.tick(nowMs_);
    homeWatchTick();
    flagTick();   // game_flag.cpp: bank a flag whose window just closed
    return changed;
}

// The shared ~4fps heartbeat, and everything paced by it: the resting wander and colour
// drift, and the per-Nav modal/process/combat timers. One beat repaints, so this always
// reports a change when it fires.
bool Game::tickHeartbeat(uint32_t nowMs) {
    if (nowMs - lastBeatMs_ < static_cast<uint32_t>(kHeartbeatMs)) return false;
    lastBeatMs_ = nowMs;
    beat_++;
    home_.step(habitatBeat(), *this);
    stepScreenBeat();
    return true;
}

HabitatBeat Game::habitatBeat() const {
    const CreatureLine* petLine =
        player_.pet.creature ? registry_.creatureLine(player_.pet.creature->line) : nullptr;
    HabitatBeat habitat;
    habitat.creature = player_.pet.creature;
    habitat.trick = petLine && !player_.pet.inEggPhase() ? petLine->restingTrick
                                                         : RestingTrick::None;
    habitat.companions = idleCompanionCount();
    habitat.replicates = petReplicates();
    // An egg is left out of the colour drift, because the Metamorphic hatch board
    // (game_chroma.cpp) is a minigame about this effect and the player should first see
    // it there.
    habitat.wearsBorrowedColours = petLine && petLine->wearsBorrowedColours &&
        !player_.pet.inEggPhase();
    habitat.inView = face_ != Face::Hacker &&
                     (nav_ == Nav::Idle || nav_ == Nav::Cursor || nav_ == Nav::ExploreControl);
    return habitat;
}

// The timer the screen that is up runs on the heartbeat: its row's beat column
// (game_screens.cpp), or nothing.
void Game::stepScreenBeat() {
    if (const auto beat = screenRow(nav_).beat) beat(*this);
}

// A hands-off hold on a walk event's screen: `then` once it has stood `beats` heartbeats
// unanswered. Only while explore mode is armed; any button press on those screens
// restarts it (walk_.eventBeat).
void Game::stepEventHold(int beats, void (Game::*then)()) {
    if (walk_.active && ++walk_.eventBeat >= beats) (this->*then)();
}

void Game::stepFeedingBeat() {
    if (feeding_ && ++feeding_->beat >= feedingHoldBeats()) endFeeding();
}

// The MAINT process bar: it fills over kProcessBeats, then the process resolves once.
void Game::stepProcessBeat() {
    if (maint_ && !maint_->resolved && ++maint_->beat >= kProcessBeats) resolveMaint();
}

// The habitat's own beat: the walk's auto-step while explore mode is armed.
void Game::stepHomeBeat() {
    if (walk_.active) stepWalkPacer();
}

// Autonomous auto-battle: one turn every combatBeatsForTurn() heartbeats so each exchange
// is readable, paused while the override picker is open (the fight waits for the human).
// A same-actor streak (a lopsided speed edge, e.g. a Phishing speed siphon) shortens that
// wait each consecutive hit, so the extra turns it buys visibly speed up into a feeding
// frenzy instead of ticking at one flat cadence. The A "SKIP" fast-forward steps
// immediately, bypassing this pace. Once resolved it parks on the result beat.
void Game::stepCombatBeat() {
    if (fight_.introLeft > 0) return;
    if (fight_.combat.outcome() == Combat::Outcome::Ongoing) {
        if (!fight_.combat.overrideOpen() && ++fight_.turnBeat >= combatBeatsForTurn())
            advanceCombatTurn();
        return;
    }
    // The result beat's own clock, held back while a dissolve is still playing over the
    // beaten rival: the verdict banner shares that space and waits for it (drawCombat),
    // so starting the auto-dismiss underneath would leave the words a fraction of a
    // second before the screen went.
    if (!combatDissolveRunning()) ++fight_.resultBeat;
    // Hands-off auto-explore: a wild or boss fight's result is a REVEAL with no human to
    // press B, so hold it ~3s then auto-dismiss back to the habitat (finishCombat
    // advances the streak / cancels on a loss) or straight into the gauntlet's next round
    // (finishBossRound). Sim fights stay player-driven, with nothing automatic.
    // A flag duel too: the holder never asked for it and may not be looking, and the flag
    // cannot bank until it closes.
    const bool handsOff = (walk_.active && fight_.againstTheWorld()) ||
                          (fight_.isDuel() && pvp_->staked());
    if (handsOff && fight_.resultBeat >= kExploreRevealHoldBeats) finishCombat();
}

// Explore-mode: while resting on the BARE idle habitat, the game auto-steps a guaranteed
// event ~every kWalkAutoStepBeats. No cap, hands-free. Summoning the carousel or opening
// a submenu leaves Idle, so stepping PAUSES; it resumes when the player returns here.
// doExploreStep() re-arms the pacer, and if it types a full-screen event
// (Encounter/Wifi/Shop/Combat) this stops firing until it returns. Stepping PAUSES (mode
// stays armed) once battle fatigue has fragmented the pet into the danger band: a defrag
// drops frag below the gate and stepping resumes. Manual Network Ping (A+C then A) still
// forces a step.
void Game::stepWalkPacer() {
    if (player_.pet.model.fragmentation() >= kBattleFatigueAutoPauseFrag) {
        std::snprintf(walk_.flavor, sizeof(walk_.flavor), "TOO FRAGMENTED - DEFRAG");
    } else if (++walk_.stepBeat >= kWalkAutoStepBeats) {
        doExploreStep();
    }
}

// The cadences faster than the heartbeat, each gated on the one screen that needs it and
// each PRIMED to `nowMs` while that screen is closed, so arriving on one never
// burst-catches-up: combat sprite motion (and the FX_CAMO it drives), the dissolve sweep,
// the Decryptogram cursor repeat, and the arcade boards that move on their own clock.
// Zero cost off those screens.
bool Game::tickAnimClocks(uint32_t nowMs) {
    // Evaluated left to right: a braced list fixes the order.
    const Cadence cadences[] = {
        tickCombatAnim(nowMs),     tickFxSweep(nowMs),       tickCryptogramRepeat(nowMs),
        tickStackerSlide(nowMs),   tickFraggerFall(nowMs),   tickIsolationCrawl(nowMs),
        tickChromaSweep(nowMs),
    };
    bool changed = false;
    // Latched into fastCadenceActive_ for Game::highFrameRate() (device CPU-clock
    // scaling). Each cadence reports its own gate, so this tracks the real fast-frame set
    // with no parallel list.
    bool fast = false;
    for (Cadence c : cadences) {
        fast = fast || c != Cadence::Closed;
        changed = changed || c == Cadence::Fired;
    }
    fastCadenceActive_ = fast;
    return changed;
}

// The Combat screen's stage clock (FightScreen::tick): sprite motion, the hit punch, a
// guardian's swarm and the camo, on kCombatAnimMs.
Game::Cadence Game::tickCombatAnim(uint32_t nowMs) {
    if (nav_ != Nav::Combat) {
        fightScreen_.closed(nowMs);
        return Cadence::Closed;
    }
    return fightScreen_.tick(*this, nowMs) ? Cadence::Fired : Cadence::Open;
}

// The dissolve clock (FxClock). Fastest tick on the device, and the only one gated on a
// specific effect being on screen: it runs for the ~2s a sweep takes and costs nothing the
// rest of the time. The screens whose row names a sweep (FxSweep) are its hosts, and every
// screen opens with it at zero (show), so this only has to decide when to ADVANCE.
//
// The guardian's SWARM rides the same clock, and is the one thing on it that is not a
// dissolve: a flock is redrawn every frame it is up for the reason a sweep is, and at
// 4fps a boid moving a pixel a step reads as a blink rather than as flight. It runs on
// the two screens that DRAW the body (game_render.cpp) and skips the riddle board between
// them, where only the patience bar moves and a 16fps repaint would be wasted.
Game::Cadence Game::tickFxSweep(uint32_t nowMs) {
    const FxSweep fx = screenRow(nav_).fx;
    const bool sweeping = fx == FxSweep::FightOutro
                              ? fight_.combat.outcome() != Combat::Outcome::Ongoing
                              : fx != FxSweep::None;
    if (!sweeping) {
        fx_.prime(nowMs);
        return Cadence::Closed;
    }
    if (!fx_.advance(nowMs)) return Cadence::Open;
    if (fx == FxSweep::Swarm) shib_.flock.step(guardianFlockMood());
    return Cadence::Fired;
}

// THE DECRYPTOGRAM's cursor repeats while A or C is held, on its own cadence for the same
// reason the boards below have one: a board opens with thirty-odd closed cells, and
// stepping those on the shared 4fps heartbeat would take ten seconds to lap. Exactly one
// of the two held. Both held is the drop chord, which has already fired and must not move
// the cursor.
Game::Cadence Game::tickCryptogramRepeat(uint32_t nowMs) {
    const bool aHeld = held_.held(Button::A);
    if (nav_ != Nav::Cryptogram || !cryptogramRun_ || !cryptogramRun_->board.running() ||
        aHeld == held_.held(Button::C) || gameBrief_.isOpen()) {
        held_.primeBoardRepeat(nowMs);
        return Cadence::Closed;
    }
    if (!held_.boardRepeatDue(nowMs)) return Cadence::Open;
    if (aHeld) cryptogramRun_->board.cycle();
    else cryptogramRun_->board.cycleBack();
    return Cadence::Fired;
}

// A played board's own clock, faster than the shared 4fps heartbeat, which is legible for a
// progress bar and far too slow for a timing test. It is live only while there is a run to
// move: under the RULES page the board waits, and a finished one holds still under its
// verdict, where the heartbeat is all it needs. Fired once `stepMs` has passed, for the
// board's own tick to step it.
Game::Cadence Game::boardCadence(Nav board, bool running, RunClock& clock, int stepMs,
                                 uint32_t nowMs) {
    if (nav_ != board || !running || gameBrief_.isOpen()) {
        clock.restart(nowMs);
        return Cadence::Closed;
    }
    if (clock.since(nowMs) < static_cast<uint32_t>(stepMs)) return Cadence::Open;
    clock.restart(nowMs);
    return Cadence::Fired;
}

Game::Cadence Game::tickStackerSlide(uint32_t nowMs) {
    const Cadence c = boardCadence(Nav::Stacker, stacker_.running(), stacker_.clock(),
                                   playStepMs(kStackerStepMs), nowMs);
    if (c == Cadence::Fired) stepStacker();
    return c;
}

// FRAGGER sets its cadence from the run's score, so the game speeds up as it is played. The
// dial is not read here: FRAGGER's difficulty is its lane count (beginFraggerRun).
Game::Cadence Game::tickFraggerFall(uint32_t nowMs) {
    const Cadence c = boardCadence(Nav::Fragger, fragger_.running(), fragger_.clock(),
                                   fragger_.stepMs(), nowMs);
    if (c == Cadence::Fired) stepFragger();
    return c;
}

// The Isolation Protocol's worm is never allowed to stand still, so the beat it walks to IS
// the difficulty.
Game::Cadence Game::tickIsolationCrawl(uint32_t nowMs) {
    const Cadence c = boardCadence(Nav::Isolation, isolation_.running(), isolation_.clock(),
                                   playStepMs(kIsolationStepMs), nowMs);
    if (c != Cadence::Fired) return c;
    const int ate = isolation_.dots();
    isolation_.step();
    if (isolation_.clean()) playSound(Sound::Clear);
    else if (!isolation_.running()) playSound(Sound::Crash);
    else if (isolation_.dots() > ate) playSound(Sound::Point);
    return c;
}

// The CHROMATOPHORE's sweep runs on real time because it measures time: how much of the
// window a repaint had left to finish in. It ticks at the dissolve cadence (kFxAnimMs)
// for the reason a dissolve does: the scatter crossing the creature is the readout, and
// at the 4fps heartbeat a kChromaSettleMs change would land on four frames total. Deltas,
// not a fixed step, so the model always sees the time that actually passed.
Game::Cadence Game::tickChromaSweep(uint32_t nowMs) {
    const uint32_t elapsed = chroma_.clock().since(nowMs);
    const Cadence c = boardCadence(Nav::Chroma, chroma_.running(), chroma_.clock(), kFxAnimMs, nowMs);
    if (c != Cadence::Fired) return c;
    const int passed = chroma_.passes();
    chroma_.tick(elapsed);
    if (chroma_.clean()) playSound(Sound::Clear);
    else if (!chroma_.running()) playSound(Sound::Crash);
    else if (chroma_.passes() > passed) playSound(Sound::Point);
    return c;
}

// The deadlines that end things, ordered by modal priority (CSF > Lockout > Evolution); each
// gate is written so the one above it wins outright.
bool Game::tickLifecycle() {
    bool changed = tickReaders();
    changed = tickDying() || changed;
    changed = tickPetMilestones() || changed;
    changed = tickLockout() || changed;
    tickAutosave();
    return changed;
}

// The pages that turn or close themselves when nobody presses.
bool Game::tickReaders() {
    bool changed = false;
    // Post-encounter status readout: a real-ms auto-dismiss window, like
    // kSdIconRevealMs. Informational only, so it times out on its own rather
    // than parking forever like a modal.
    if (nav_ == Nav::PostEncounter && !fight_.result.readout.pending(nowMs_)) {
        dismissPostEncounter();
        changed = true;
    }

    // A STORY panel turning itself over (kStoryPanelMs, the same real-ms shape as the
    // readout above). It is what lets a chapter fire on a HANDS-OFF walk: auto-progress
    // runs the ladder with nobody watching, so a reader that waited for a thumb would
    // stop an unattended device dead at the first area it reached. Every press re-arms
    // the clock (StoryRun::armPanel), so it only ever overtakes a page nobody is
    // reading, and the countdown rule above the hint band is what says so before it
    // happens.
    if (nav_ == Nav::Story && story_ && !story_->turnsOver.pending(nowMs_)) {
        turnStoryPage();
        changed = true;
    }
    return changed;
}

// Critical System Failure: the only death path, and the highest modal priority (CSF >
// Lockout > Evolution). Dropping below 5/5 inside the window recovers the pet (a
// Yubi-Cookie, a Daemon sold for a HOTFIX); once it runs out the pet is lost. The
// habitat's FAILING banner counts it down. Between the window's transitions the
// periodic autosave keeps the written figure close enough (a sixtieth of the window);
// marking dirty every tick would write flash every kSaveDebounceMs for half an hour.
bool Game::tickDying() {
    if (!player_.pet.creature || nav_ == Nav::ModalCSF) return false;
    const DyingWindow::Step step =
        player_.pet.dying.tick(player_.pet.model.careBranch() == CareBranch::Dying, nowMs_);
    if (step.saveNow) markSaveDirty();
    if (step.alert) playSound(Sound::Failing);
    if (step.expired) fireCSF();
    return step.expired;
}

// What an egg or a pet at rest is due.
bool Game::tickPetMilestones() {
    bool changed = false;
    // Evolution boundary. Fires from rest once the time-in-stage + care gate
    // is met; preempts like the other Area-5 modals (below CSF/Lockout in priority).
    if (nav_ == Nav::Idle && evolveEligible()) {
        fireEvolution();
        changed = true;
    }

    // An incubating egg, back at rest after its hatch game, with a Boot Accelerator in
    // the bag: offer it now, once per egg (game_offer.cpp). This is the only stretch of
    // a pet's life the item does anything, so it is asked here rather than left for the
    // player to go and find in ITEMS.
    if (nav_ == Nav::Idle && player_.pet.inEggPhase() && !player_.pet.eggOfferMade) {
        openItemOffer();
        changed = true;
    }
    return changed;
}

bool Game::tickLockout() {
    bool changed = false;
    // Lockout crisis fires when Hunger bottoms out, except over a screen whose row says it
    // waits (LockoutCrisis::Waits, each saying why). The crisis loses nothing by
    // waiting: its deadline starts when it fires, and this check runs again the moment
    // the screen is left.
    if (player_.pet.creature && !player_.pet.armed.lockoutActive &&
        screenRow(nav_).crisis == LockoutCrisis::Fires && player_.pet.model.isStarving()) {
        fireLockout();
        changed = true;
    }
    // Expiry is global while the crisis is live: even if the player is in the
    // ITEMS-in-Lockout list, the deadline resolves the modal.
    if (player_.pet.armed.lockoutActive && lockoutMsLeft() == 0) {
        expireLockout();
        changed = true;
    }
    // No reminder while ITEMS is open from the modal: the owner is already answering. A
    // Lockout leaves only for that list or by ending, so off the modal, a list entered
    // from it is the one up.
    const bool answering = nav_ != Nav::ModalLockout && items_.from() == ItemUseFrom::Lockout;
    if (player_.pet.armed.lockoutActive && !player_.pet.armed.lockoutReminded && !answering &&
        lockoutMsLeft() <= kLockoutReminderMs) {
        player_.pet.armed.lockoutReminded = true;
        playSound(Sound::Lockout);
    }
    return changed;
}

// Autosave. Persist a debounced write after a meaningful
// change, plus a slower periodic write so passive decay is captured. Only
// once there's something worth saving (a raised pet or a populated rack): a
// bare first-boot Hatch leaves the save empty, so the next boot re-hatches.
void Game::tickAutosave() {
    if (!store_ || (!player_.pet.creature && player_.op.arch.rack.empty())) return;
    if (save_.due(nowMs_)) persistSave();
}

// Every held-button gesture, resolved on the dwell time: A's list repeat and C's step-back
// (tickListNav, game_listnav.cpp), and B's second actions (tickHoldB, game_holds.cpp).
bool Game::tickHeldGestures(uint32_t /*nowMs*/) {
    bool changed = false;
    if (tickListNav()) changed = true;
    if (tickHoldB()) changed = true;
    return changed;
}

// How long the screen that is up is left alone (its row's MenuIdle).
MenuIdle Game::screenIdle() const {
    const MenuIdle idle = screenRow(nav_).idle;
    return idle == MenuIdle::BySlot ? slotIdle() : idle;
}

// The menu tree's two levels, answered by the entered slot. A radio screen on the Hacker
// face (CREW's picker, PEERS, LINK) lingers: each is a hands-off screen you walk around
// with, and an open one arms the radio (radioScanWanted / linkWanted), so the standard 5s
// would power it down before a sweep or a peer's beacon lands. CFG's pages answer for
// themselves (CfgMenu::idle). Every other slot's list and page collapse.
MenuIdle Game::slotIdle() const {
    if (nav_ == Nav::Submenu)
        return crewScreenOpen() || peersScreenOpen() || linkScreenOpen() ? MenuIdle::Lingers
                                                                         : MenuIdle::Collapses;
    return enteredId() == SubmenuId::Cfg ? cfg_.idle() : MenuIdle::Collapses;
}

// The global idle timer collapsing the menu tree back to the habitat. The last of tick()'s
// steps, because what counts as activity is re-stamped by several of those before it.
bool Game::tickIdleDefocus(uint32_t nowMs) {
    bool changed = false;
    // The global idle timer collapses the menu tree after a quiet spell whose length the
    // screen that is up decides (its row's MenuIdle; the menu tree's levels ask the
    // entered slot, slotIdle). Beyond the screen, it is held while a Lockout is live, while
    // B is held, and while travel sleep is on its way down.
    //
    // A held B is one of the four hold gestures mid-flight and must not be collapsed
    // under. A held A is only the list repeat, which is not in the same position: every
    // step it fires re-stamps lastInputMs_ (Game::tickListNav), so a genuinely held A keeps
    // the tree open by USING it. Holding for it too would let one lost release edge (a
    // bounce, a screen change under the thumb) hold the menu tree open until the next
    // press. Travel sleep's notice frame has to stay put until the device tier powers the
    // panel off, or the last thing the operator sees is the idle screen and not the
    // gesture that brings the device back.
    const MenuIdle idle = screenIdle();
    const bool held = player_.pet.armed.lockoutActive || idle == MenuIdle::Holds ||
        held_.held(Button::B) ||
                      device_.travelSleepRequested();
    // The long budget (kRadioScreenDefocusMs) is for a screen that lingers, and for as
    // long as a duel or an update job has this device on the air: the panel must stay up
    // to report what the radio is doing for the operator.
    const bool lingers = idle == MenuIdle::Lingers || pvpSessionLive() || netConnectWanted();
    const uint32_t defocusMs = lingers ? kRadioScreenDefocusMs : kAutoDefocusMs;
    if (!held && nowMs - lastInputMs_ >= defocusMs) {
        dropCursor();
        changed = true;
    }
    return changed;
}

void Game::tickHungerAndAwardXp(uint32_t elapsedMs) {
    // Passive XP Farming (j/k, Rig Shop): count hunger points lost to decay
    // while Hunger stayed above hungerXpThreshold() and pay RigAccount::level
    // XP per point. Only the portion of this decay step that fell above the
    // threshold counts: e.g. threshold 90, hunger 92 -> 88 pays for 2 points
    // (92..91), not all 4.
    const int hungerBefore = player_.pet.model.hunger();
    player_.pet.model.tick(elapsedMs);
    // A Hunger point lost to decay also ends any stacking-food run
    // (ItemEffect::Kind::HungerStacking): the pet has moved on, so the next
    // Polltatoes starts counting from one again.
    if (player_.pet.model.hunger() < hungerBefore) player_.pet.armed.stackingFoodRun = 0;
    const int rate = player_.op.rig.level[kRigRowHungerXpRate];
    if (rate <= 0) return;
    const int pointsAboveThreshold =
        hungerBefore - std::max(player_.pet.model.hunger(), hungerXpThreshold());
    if (pointsAboveThreshold > 0) addCombatXp(pointsAboveThreshold * rate);
}

} // namespace mal
