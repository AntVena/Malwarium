// game_core.cpp: how a game begins, and the tick that runs it. The pet's own clock and the
// heartbeat are here; game_cadence.cpp has the faster clocks and game_deadlines.cpp what
// time ends.
#include "core/app/game.h"

#include <algorithm>

#include "tunables.h"
#include "version.h"
#include "core/render/canvas.h"   // kHeartbeatMs
#include "core/ui/modals.h"   // feedingHoldBeats

namespace mal {

Game::Game(StartMode mode, const char* hatchedCreature, ISaveStore* store, uint32_t seed)
    : registry_(ContentRegistry::embedded()), store_(store), rng_(seed) {
    player_.bag = Inventory::starting();
    player_.pet.mods = ModSlots::starting();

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
        if (player_.pet.inEggPhase()) player_.pet.bootHatchRemainMs = kBootHatchMs;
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
        player_.pet.learnLine(registry_);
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
    if (tickModelClocks())  changed = true;
    if (tickHeartbeat())    changed = true;
    if (tickAnimClocks())   changed = true;
    if (tickLifecycle())         changed = true;
    if (tickHeldGestures()) changed = true;
    if (tickIdleDefocus())  changed = true;
    return changed;
}

// The pet clock and the sweeps that do not answer to a beat: the achievement sweep and
// its banner queue, the duel handshake, the model decay this tick pays for, Bandwidth
// regen, the Boot-Sector incubation countdown, and the audit-capture policy windows.
// Everything here is measured in real elapsed ms against its own anchor.
bool Game::tickModelClocks() {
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

    linkPlay_.tickDuel(*this);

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
        if (player_.pet.inEggPhase() && screenRow(nav_).incubation == Incubation::Runs) {
            accelerateEggHatch(elapsed);
            if (player_.pet.bootHatchRemainMs == 0) { completeHatch(); changed = true; }
        }
    }
    lastModelMs_ = nowMs_;
    player_.pet.armed.lapseBuffs(lifetimeUptimeMs());
    player_.op.cant.lapseFlagLocks(lifetimeUptimeMs());

    // Audit-capture policy: expire the hot-broadcast window and
    // clear the re-arm cooldown on schedule (runtime-only timing; no radio here).
    air_.capture().tick(nowMs_);
    linkPlay_.tickFlags(*this);   // after the capture, whose window closing banks a flag
    return changed;
}

// The shared ~4fps heartbeat, and everything paced by it: the resting wander and colour
// drift, and the per-Nav modal/process/combat timers. One beat repaints, so this always
// reports a change when it fires.
bool Game::tickHeartbeat() {
    if (nowMs_ - lastBeatMs_ < static_cast<uint32_t>(kHeartbeatMs)) return false;
    lastBeatMs_ = nowMs_;
    beat_++;
    home_.step(habitatBeat(), *this);
    stepScreenBeat();
    return true;
}

HabitatBeat Game::habitatBeat() const {
    HabitatBeat habitat;
    habitat.creature = player_.pet.creature;
    habitat.inView = face_ != Face::Hacker &&
                     (nav_ == Nav::Idle || nav_ == Nav::Cursor || nav_ == Nav::ExploreControl);
    // An egg does none of its line's tricks. The colour drift above all: the Metamorphic
    // hatch board (game_chroma.cpp) is about that effect, and the player meets it there.
    if (!player_.pet.hatched()) return habitat;
    if (const CreatureLine* line = registry_.creatureLine(player_.pet.creature->line)) {
        habitat.trick = line->restingTrick;
        habitat.wearsBorrowedColours = line->wearsBorrowedColours;
    }
    habitat.companions = idleCompanionCount();
    habitat.replicates = petReplicates();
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
        walk_.say("TOO FRAGMENTED - DEFRAG");
    } else if (++walk_.stepBeat >= kWalkAutoStepBeats) {
        doExploreStep();
    }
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
