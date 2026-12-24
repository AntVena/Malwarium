#include "core/app/game.h"

#include <cstdio>
#include <cstring>

#include "tunables.h"
#include "core/content/content_tables.h"   // kDefragToolId
#include "core/render/sprite.h"
#include "core/ui/expl_screen.h"
#include "core/model/lcg.h"

namespace mal {

// --- Care-mistake shield (v21) ---------------------------------------------

void Game::addCareMistakeShielded(int n) {
    // The single DRY seam for Game-level POSITIVE care mistakes. If a Restore-Point
    // shield is armed, the next positive increment is BLOCKED and the shield consumed;
    // negative adjustments (e.g. Yubi-Cookie's −1) pass through untouched.
    if (n > 0 && player_.pet.grants.shieldActive) {
        player_.pet.grants.shieldActive = false;   // consume the shield, block this one mistake
        markSaveDirty();
        return;
    }
    if (n > 0) {
        away_.errors += n;
        cueEmote(Emote::Cross);
    }
    player_.pet.model.addCareMistake(n);
}

// --- Lockout ---------------------------------------------------------------

// A cabinet's run took nothing at the door, so it ends unscored. A MAINT run was paid for,
// so it is settled with what it has: its roll, or its board as it stands.
void Game::settleCutRun() {
    arcade_.reset();
    if (maint_ && maint_->boardLive()) finishMaintBoard();
    else if (maint_ && !maint_->resolved) resolveMaint();
    maint_.reset();
}

void Game::fireLockout() {
    settleCutRun();
    // Hunger hit 0: charge the "went hungry" care mistake (split budget). One
    // half of a fully-failed Lockout's 2-mistake cost; the other +1 lands on expiry.
    // Shielded like every Game-level positive mistake.
    addCareMistakeShielded(kWentHungryMistakes);
    log_.push(LogEventType::CareMistake, "went hungry");
    ++away_.hungry;
    // A crisis modal preempts AND cancels explore-mode: the streak resets. It also drops
    // what the pet armed for its next dive.
    walk_.end();
    player_.pet.armed.nextDive = DiveArming{};
    player_.pet.armed.lockoutActive = true;
    player_.pet.armed.lockout = Deadline::in(nowMs_, kLockoutDurationMs);
    player_.pet.armed.lockoutReminded = false;
    playSound(Sound::Lockout);
    lockoutScreen_.open(*this);
    show(Nav::ModalLockout);
}

void Game::expireLockout() {
    ++away_.missed;
    addCareMistakeShielded(kLockoutExpiryMistakes);
    player_.pet.model.setHappiness(player_.pet.model.happiness() - kLockoutHappyPenalty);
    player_.pet.model.setHunger(kLockoutRecoveryHunger);
    char buf[28];
    std::snprintf(buf, sizeof(buf), "HAPPY -%d EXPIRED", kLockoutHappyPenalty);
    log_.push(LogEventType::CareMistake, buf);
    player_.pet.armed.lockoutActive = false;
    show(Nav::Idle);
    stat_.reset();
    markSaveDirty();
}

void Game::resolveLockout() {
    // 'Pedia SURVIVED_LOCKOUT: the RESOLVED path only (feed /
    // pay-Bits / item-use). Every call site funnels through here, never through
    // expireLockout()'s failure path.
    unlockAchievement(ach::kSurvivedLockout);
    player_.pet.armed.lockoutActive = false;
    if (player_.pet.model.hunger() == 0) player_.pet.model.setHunger(kLockoutRecoveryHunger);
    show(Nav::Idle);
    stat_.reset();
    markSaveDirty();
}

uint32_t Game::lockoutMsLeft() const {
    return player_.pet.armed.lockout.leftMs(nowMs_);
}

bool Game::canPayLockout() const { return player_.op.canAfford(kLockoutBitsCost); }

void Game::payLockout() {
    if (!player_.op.spend(kLockoutBitsCost)) return;
    resolveLockout();
}

void Game::feedLockout() {
    if (yubiWouldSave()) {   // the one meal that saves it
        feedYubiToSave();
        return;
    }
    // The ITEMS list, in its Lockout context: C there comes back here.
    cursor_ = carouselSlotOf(SubmenuId::Items);
    items_.enter(*this, ItemUseFrom::Lockout);
    show(Nav::Submenu);
}

// --- Decryption Hatch ------------------------------------------------------

void Game::endEveryRun() {
    walk_.end();
    maint_.reset();
    feeding_.reset();
    arcade_.reset();
    cryptogramRun_.reset();
    eggPick_.reset();
    wifi_.reset();
    fight_ = Fight{};
    gauntlet_.reset();
    tourney_.reset();
}

void Game::startHatch() {
    endEveryRun();
    // a fresh save LAYS THE EGG at idle. Line-select precursor: when more than one
    // egg line is unlocked, first present the choice (Ransomware vs Phishing);
    // layEgg() runs on the player's B. With a single line the modal skips itself and
    // boot goes straight to the egg.
    const auto lines = availableEggLines();   // only UNLOCKED lines (Phishing gates on DEEPWEB_DEPTH_8)
    if (lines.size() > 1) {
        installPet(nullptr);         // empty save while choosing (no egg laid yet)
        player_.pet.line = nullptr;
        lineSelect_.open();
        show(Nav::ModalLineSelect);
        return;
    }
    layEgg(lines.empty() ? registry_.eggLine("ransomware") : lines.front());
}

void Game::layEgg(const EggLineDef* line) {
    // Commit a chosen line (or the sole line via startHatch's auto-skip): lay its
    // Boot-Sector egg at idle. The egg IS the Boot-Sector creature, on-screen and
    // interactable, incubating over kBootHatchMs. It counts as a new pet immediately
    // (the egg is laid now; generation = its ordinal).
    if (!line) line = registry_.eggLine("ransomware");
    // A new egg is a whole new Pet, so nothing of the last pet carries over: its level,
    // moves, mods, upgrades, palate, grants, USB patch and anything armed. This is the
    // single new-egg chokepoint (fresh boot, Store, CSF, resetToHatch). The egg owns its
    // line's moves. Installed mods are per-pet hardware, so an egg starts with none,
    // except the device's first egg, which keeps the sample mods Game() and resetToHatch
    // install. The spare pool is the player's and is untouched.
    player_.pet = Pet::laid(line,
                            MoveLoadout::startingForLine(registry_, line ? line->id : nullptr),
                     player_.op.petsRaised > 0 ? ModSlots{} : player_.pet.mods, nowMs_);
    installPet(registry_.creature(line ? line->eggCreatureId : "cryptoshell"));
    lastModelMs_ = nowMs_;
    // lifetime egg count; this pet's generation = its ordinal
    ++player_.op.petsRaised;
    player_.pet.generation = player_.op.petsRaised;
    // The generation ladder is swept off player_.op.petsRaised (AchSeries::PetsRaised), so
    // incrementing it here is the trigger, and it fires when the new egg is laid without
    // waiting for the hatch.
    show(Nav::Idle);
    persistSave();                       // a laid egg survives an immediate reboot
    startHatchGame(player_.pet.line);          // some lines play for the hatch bonus right now
}

void Game::startHatchGame(const EggLineDef* line) {
    // The applier for EggLineDef::hatchGame, where a line's hatch shape becomes
    // behaviour. Called with the egg already laid and parked at idle, so a kind that
    // does nothing here simply leaves the player there.
    if (!line) return;
    switch (line->hatchGame) {
        case HatchGame::Decrypt:
            // The hatch board plays by the standard rules: no duplicate colours in the
            // key, and the feedback stays anonymous. Both are the arcade's dials, and
            // neither moves here.
            startDecryption(ArcadeDifficulty::Medium);
            break;
        case HatchGame::Clutch:
            startEggPick(kEggPickRounds);
            break;
        case HatchGame::Isolation:
            // The goal is the whole incubation clock, priced in bytes, so a clean
            // run is one that hatched the egg by itself, which WORM_WHISPERER tests.
            // Rounded up, so a clock that isn't a whole number of minutes still has
            // to be finished rather than merely reached.
            startIsolation(static_cast<int>(
                (player_.pet.bootHatchRemainMs + kIsolationDotMs - 1) / kIsolationDotMs));
            break;
        case HatchGame::Chroma:
            // The board as shipped: the window shrinks round by round and the water
            // never changes under the pet mid-window. Switching is only on the
            // arcade's HARD setting, because a hatch is a player's first minute with
            // a new line.
            startChroma(kChromaRounds, kChromaWindowMs, ChromaWater::Steady);
            break;
    }
    // The first egg of each line lays straight onto a board the player has never
    // seen, so that once the board opens paused under its own RULES page, led by
    // what the egg stakes (game_onboard.cpp). Every later egg of the line skips it.
    const Tip tip = line->hatchGame == HatchGame::Clutch    ? Tip::HatchClutch
                  : line->hatchGame == HatchGame::Isolation ? Tip::HatchIsolation
                  : line->hatchGame == HatchGame::Chroma    ? Tip::HatchChroma
                                                            : Tip::HatchDecrypt;
    if (!tipSeen(tip)) {
        markTipSeen(tip);
        openGameBrief();
        gameBrief_.markIntro();
    }
}

void Game::accelerateEggHatch(uint32_t ms) {
    if (!player_.pet.inEggPhase()) return;
    uint32_t& left = player_.pet.bootHatchRemainMs;
    left = left > ms ? left - ms : 0;
    // Reaching 0 by acceleration auto-hatches on the next tick (see update()); we
    // don't force the modal here so a walk/network step never yanks the screen away.
}

const CreatureDef* Game::rollHatchProcess(const EggLineDef* line) {
    // Egg -> Process is a RANDOM equal-weight draw across the line's Process pool
    // every Process creature whose `line` matches the egg line's id
    // is a candidate. One member -> a deterministic pick; the ransomware egg's pool is
    // {Paypup, Conkittenate}, so a CryptoShell egg hatches one of the two at random.
    const char* lineId = line ? line->id : nullptr;
    std::vector<const CreatureDef*> pool;
    for (const CreatureDef* c : registry_.allCreatures())
        if (c->stage == Stage::Process && c->line && lineId &&
            std::strcmp(c->line, lineId) == 0 && hatchProcessUnlocked(c))
            pool.push_back(c);
    if (pool.empty()) {
        // Fallback for a lineless/legacy egg with no pool: the egg's linear successor.
        const CreatureDef* egg =
            registry_.creature(line ? line->eggCreatureId : "cryptoshell");
        return egg && egg->evolvesToId ? registry_.creature(egg->evolvesToId) : nullptr;
    }
    lcgAdvance(rng_);
    return pool[(rng_ >> 16) % pool.size()];
}

void Game::completeHatch() {
    // The egg hatches straight to Process. The Boot-Sector shell and the egg share a
    // sprite, so revealing the shell would look unhatched. Target = a RANDOM Process
    // from the egg line's pool (rollHatchProcess), so the same egg can hatch
    // different species.
    const CreatureDef* egg = registry_.creature(player_.pet.line ? player_.pet.line->eggCreatureId
                                                           : "cryptoshell");
    const CreatureDef* next = rollHatchProcess(player_.pet.line);
    installPet(next ? next : egg); // fall back to the egg if content is missing
    player_.pet.model = PetModel();          // fresh Process vitals (unfreeze the raising loop)
    player_.pet.defragCount = 0;             // a brand-new pet has never been defragged
    stampSlotKinds();             // lock this pet's newly-unlocked slot(s)
    // The Game constructor pre-equips slot 1 with a Defend move (MoveLoadout::
    // starting()) before any creature has stamped a kind onto it. This is the
    // first stamp slot 1 ever gets, so validate now rather than carry a possible
    // mismatch silently into the raise.
    enforceSlotKindInvariant();
    player_.pet.bootHatchRemainMs = 0;       // no longer an egg
    // The device's first pet hatches into the Caution band (kStartFragmentation), so
    // MAINT's "!" invites a defrag from its first minute, and a QUICK one can fail into
    // a care ERROR before the player knows what one is. One Defrag Tool makes that first
    // defrag a sure thing; MAINT lists it as the GUARANTEED row, one press of A away.
    if (player_.op.petsRaised == 1) {
        player_.bag.add(kDefragToolId, 1);
        log_.push(LogEventType::ItemGained, "GOT A DEFRAG TOOL");
    }
    lastModelMs_ = nowMs_;        // post-hatch decay starts now (no jump)
    player_.pet.stageEnteredMs = nowMs_;     // Process in-stage clock starts at hatch
    away_.hatched = player_.pet.creature;
    show(Nav::Idle);
    playSound(Sound::Hatch);
    persistSave();                // a freshly hatched pet survives an immediate reboot
}

const SpriteData* Game::hatchEggSprite() const {
    if (!player_.pet.line) return nullptr;
    const CreatureDef* egg = registry_.creature(player_.pet.line->eggCreatureId);
    return egg ? registry_.creatureSprite(*egg) : nullptr;
}

CareBranch Game::effectiveCareBranch() const {
    // A Dying pet has no branch: 5/5 is Critical System Failure, which no USB
    // overrides. Everything else answers to whatever is in the override slot.
    const CareBranch earned = player_.pet.model.careBranch();
    if (earned == CareBranch::Dying) return earned;
    switch (player_.pet.usb.branch) {
        case BranchOverride::Good: return CareBranch::Good;
        case BranchOverride::Bad:  return CareBranch::Bad;
        case BranchOverride::None: break;
    }
    return earned;
}

const char* Game::evolutionTargetId() const {
    if (!player_.pet.creature) return nullptr;
    // Script->Daemon: a weighted pool for this care-branch, when the Script has one.
    // 0-2 mistakes -> Good, 3-4 -> Bad; 5/5 (Dying) never reaches here (evolveEligible
    // gates it out -> Critical System Failure). Single-entry pools today, so the pick
    // is deterministic (entries[0]); the weighted draw lands with the real roster. The
    // branch is read through effectiveCareBranch(), so a Bad-USB/Signed-USB in the
    // port decides it instead, including on this pool, the branch the player spent the
    // stage earning.
    const CreatureBranch branch = effectiveCareBranch() == CareBranch::Bad
                                      ? CreatureBranch::Bad
                                      : CreatureBranch::Good;
    if (const DaemonPoolDef* pool = registry_.daemonPool(player_.pet.creature->id, branch)) {
        if (pool->count > 0) return pool->entries[0].daemonId;
    }
    // Everything else is on the creature's own row: a care branch when it defines
    // both successors, otherwise the linear hop (null at a terminus).
    if (player_.pet.creature->evolvesToGoodId && player_.pet.creature->evolvesToBadId)
        return branch == CreatureBranch::Bad ? player_.pet.creature->evolvesToBadId
            : player_.pet.creature->evolvesToGoodId;
    return player_.pet.creature->evolvesToId;
}

namespace {
// The dwell required in the CURRENT stage before its evolution gate opens
// (Process and Script are the only stages that reach this: Boot exits via
// the Decryption Hatch, Daemon is a terminus with no successor).
uint32_t evolveStageDurationMs(Stage current) {
    return current == Stage::Script ? kEvolveScriptToDaemonMs : kEvolveProcessToScriptMs;
}
}  // namespace

uint32_t Game::evolveDwellMs() const {
    // The soak multiplies the WAIT, which is the half of the trade the player feels;
    // addCombatXp multiplies the other half. On a SCRIPT the wait costs double what the
    // XP pays: only the late soak (Hypervisor-USB) plugs in there at all, and a Script's
    // boundary is the branch the whole raise was aimed at, so stretching the last stage
    // before an ending is deliberately the more expensive thing to do. The stage is read
    // live, which is safe because a soak is spent at the boundary it stretched, so the
    // stage cannot change while it is in.
    //
    // Nothing overflows: the longest stage is 32h, the deepest soak x8 (the Hypervisor-USB,
    // items/rare_kit.h), doubled on a Script = x16, so 512h in ms. Under half of what a
    // u32 holds.
    const Stage stage = player_.pet.creature ? player_.pet.creature->stage : Stage::Process;
    const uint32_t base = evolveStageDurationMs(stage);
    const int factor = player_.pet.usb.soakFactor < 1 ? 1 : player_.pet.usb.soakFactor;
    const int scale = (factor > 1 && stage == Stage::Script) ? 2 * factor : factor;
    return base * static_cast<uint32_t>(scale);
}

bool Game::evolveEligible() const {
    // Walk the chain on time-in-stage + not-Dying + a real successor. Boot->Script
    // are linear; Script->Daemon branches (evolutionTargetId picks Good/Bad from the
    // care budget). The Daemon successors are termini (no successor), so they never
    // qualify. 5/5 routes to Critical System Failure, not evolution. An unhatched
    // egg never takes the normal Boot->Process boundary: the Decryption Hatch is
    // that transition, so completeHatch owns it; the egg-at-idle incubation clock,
    // not time-in-stage, gates it.
    if (player_.pet.inEggPhase()) return false;
    // A Halt-USB in the port blocks the boundary entirely, which parks a pet at its
    // stage. Checked before the clock, because a held pet's clock is not the reason it
    // isn't evolving.
    if (player_.pet.usb.hold) return false;
    const char* next = evolutionTargetId();
    if (!next || !registry_.creature(next)) return false;      // terminus / unknown
    if (player_.pet.model.careMistakes() >= kCareDying) return false;
    return nowMs_ - player_.pet.stageEnteredMs >= evolveDwellMs();          // time-in-stage gate
}

bool Game::hasNextEvolution() const {
    if (player_.pet.inEggPhase()) return true;                    // the hatch is the next boundary
    // A held pet has no next boundary for as long as the hold is in, so STAT's EVOLVE
    // row reads MAX, as it does at a terminus. WHY it reads MAX is on the BUFFS page and
    // on the habitat's armed-buff strip, which is where every other armed state already
    // explains itself.
    if (player_.pet.usb.hold) return false;
    const char* next = evolutionTargetId();
    return next && registry_.creature(next);          // false at a Daemon terminus
}

uint32_t Game::evolveRemainMs() const {
    // egg -> hatch countdown
    if (player_.pet.inEggPhase()) return player_.pet.bootHatchRemainMs;
    if (!hasNextEvolution()) return 0;                 // terminus: nothing left
    const uint32_t duration = evolveDwellMs();
    const uint32_t elapsed = nowMs_ - player_.pet.stageEnteredMs;
    return elapsed >= duration ? 0 : duration - elapsed;
}

void Game::fireEvolution() {
    const char* id = evolutionTargetId();
    const CreatureDef* next = id ? registry_.creature(id) : nullptr;
    if (!next) return;
    // Cross-line Trojan infiltration: a pet whose row names a divert target has a
    // kTrojanDivertPct chance to become a Trojan instead of its normal successor. Rolled
    // once here: fireEvolution runs once per boundary, whereas evolutionTargetId is
    // const and called repeatedly, so the roll can't live there. Same LCG as the hatch draw.
    //
    // The ROW is the gate, not the stage. A `stage == Process` test here would fit only a
    // roster where every divert is Phishlet's and a Trojan is by definition a Script you
    // got instead of your own. The Worm line diverts one boundary later (Rootgrub trades
    // its Daemon for one, not its Script), so a stage test would need a second mechanism
    // for it. Nothing is needed in its place: a creature with no successor never reaches
    // fireEvolution at all, and a row that must not divert says so by leaving
    // evolvesToTrojanId null.
    //
    // An armed Ambig-USB (player_.pet.armed.trojanDivert, save v28) skips the roll and guarantees
    // the divert instead; consumed here either way, even if there's no divert target
    // to trigger (the flag doesn't linger onto the pet's next lifecycle).
    if (player_.pet.creature) {
        const bool forced = player_.pet.armed.trojanDivert;
        player_.pet.armed.trojanDivert = false;
        if (player_.pet.creature->evolvesToTrojanId) {
            const bool rolled = rollD100() < kTrojanDivertPct;
            if (forced || rolled) {
                // A divert that lands on a Daemon is a BRANCH, read off the same care
                // budget the normal Script->Daemon hop reads (evolutionTargetId). The
                // divert takes the pet's line away from it; it does not also take away
                // the one thing the player spent the whole stage deciding.
                const char* to = player_.pet.creature->evolvesToTrojanId;
                if (player_.pet.creature->evolvesToTrojanBadId &&
                    effectiveCareBranch() == CareBranch::Bad)
                    to = player_.pet.creature->evolvesToTrojanBadId;
                if (const CreatureDef* t = registry_.creature(to))
                    next = t;
            }
        }
    }
    evolve_.open(next);         // player_.pet.creature holds the OLD sprite through the cinematic
    show(Nav::ModalEvolve);
    playSound(Sound::Evolve);
}

void Game::completeEvolution(const CreatureDef* to) {
    if (to) away_.evolved = to;
    if (to) {
        // 'Pedia achievements, evaluated BEFORE the swap: player_.pet.model still holds the care
        // budget that decided which branch fired. The branch not taken is not marked
        // seen: seen means faced in combat (Game::markCreatureSeen), and the evolution
        // cinematic's sibling was never fought. Flawless reads the raw mistake count, so
        // no device can make a run flawless. Gone Rogue is about the DAEMON that came
        // out, so it reads effectiveCareBranch(): a pet that ended up on the bad line
        // went rogue whether a Bad-USB steered it there or five months of neglect did.
        if (to->stage == Stage::Daemon) {
            if (player_.pet.model.careMistakes() == 0) unlockAchievement(ach::kFlawlessRun);
            if (effectiveCareBranch() == CareBranch::Bad)
                unlockAchievement(ach::kGoneRogue);
        }
        // A cross-line divert (or any line change) makes the pet a member of a NEW line:
        // its old line's moves no longer apply, so re-seed the loadout to the new line's
        // kit and let the new creature's slot layout govern (reset + re-stamp). The first
        // Trojan divert unlocks the family.
        const char* oldLine = player_.pet.creature ? player_.pet.creature->line : nullptr;
        const char* newLine = to->line;
        const bool lineChanged =
            (oldLine == nullptr) != (newLine == nullptr) ||
            (oldLine && newLine && std::strcmp(oldLine, newLine) != 0);
        installPet(to);   // commit the swap; the stage indicator advances
        if (lineChanged) {
            player_.pet.moves = MoveLoadout::startingForLine(registry_, player_.pet.creature->line);
            for (SlotKind& k : player_.pet.slotKinds) k = SlotKind::Unset;
            stampSlotKinds();
            enforceSlotKindInvariant();
            // Arriving on a line can be an achievement in its own right, and the line's
            // row is what says so (CreatureLine::raisedAchievement): the Trojan divert
            // is the only arrival recognised today, but this seam never learns that.
            if (const CreatureLine* cl = registry_.creatureLine(newLine))
                if (cl->raisedAchievement) unlockAchievement(cl->raisedAchievement);
        }
    }
    evolve_ = EvolveScreen{};
    // The USB port empties at the boundary it was steering. The branch override is
    // consumed HERE rather than in fireEvolution (where the Ambig-USB's divert flag goes)
    // because the achievements above still had to see which branch fired; the soak is
    // consumed here too, so the next stage counts down at its own pace and pays its own
    // XP. Both are per-pet state and clear again on a new egg (layEgg).
    player_.pet.usb.branch = BranchOverride::None;
    player_.pet.usb.soakFactor = 1;
    // The hold is deliberately NOT cleared here: it is the one device a boundary never
    // reaches, so reaching one means it was never in.
    // restart the in-stage clock for the next boundary
    player_.pet.stageEnteredMs = nowMs_;
    stampSlotKinds();                  // lock this pet's newly-unlocked slot(s)
    show(Nav::Idle);
    persistSave();                     // a structural change: persist immediately
    // Not logged in v1.
}

void Game::forceEvolution() {
    const char* id = evolutionTargetId();
    if (nav_ == Nav::Idle && id && registry_.creature(id)) fireEvolution();
}

// --- Move-slot rework: per-pet Attack/Defend slot typing -------------

void Game::stampSlotKinds() {
    if (!player_.pet.creature) return;
    const int unlocked = MoveLoadout::slotsForStage(player_.pet.creature->stage);
    for (int i = 0; i < unlocked && i < kMaxMoveSlots; ++i) {
        if (player_.pet.slotKinds[i] != SlotKind::Unset) continue;   // locked in, never rewritten
        player_.pet.slotKinds[i] = player_.pet.creature->slotKinds[i] == MoveKind::Defend
            ? SlotKind::Defend
                                                                : SlotKind::Attack;
    }
    // A pet always fights with everything it's earned: an unlocked slot that's
    // still empty (never equipped, or a slot whose only candidate unlocked AFTER
    // it was stamped; e.g. a second Attack slot stamped at Process, still empty,
    // gets filled the moment Script unlocks a second owned Attack move) falls back
    // to the strongest owned+unlocked move of its stamped kind instead of sitting
    // on the generic Quick Jab. Walked in slot order, live-checking slotOf() as it
    // goes, so two empty same-kind slots never both grab the same move.
    for (int i = 0; i < unlocked && i < kMaxMoveSlots; ++i) {
        if (player_.pet.moves.equipped(i) || player_.pet.slotKinds[i] == SlotKind::Unset) continue;
        const MoveDef::Kind kind = slotRequiredKind(i);
        for (const MoveDef* m : registry_.allMoves()) {
            if (!player_.pet.moves.owns(m->id) || m->kind != kind) continue;
            if (player_.pet.moves.isInnate(m->id)) continue;       // not slottable (equip refuses)
            if (!moveUnlockedAtStage(*m, player_.pet.creature->stage)) continue;
            if (!moveAllowedForLine(*m, player_.pet.creature->line)) continue;
            if (player_.pet.moves.slotOf(m->id) >= 0) continue;    // already filling another slot
            player_.pet.moves.equip(i, m->id);
            break;
        }
    }
}

void Game::enforceSlotKindInvariant() {
    if (!player_.pet.creature) return;
    const int unlocked = MoveLoadout::slotsForStage(player_.pet.creature->stage);
    for (int i = 0; i < unlocked && i < kMaxMoveSlots; ++i) {
        const char* id = player_.pet.moves.equipped(i);
        if (!id) continue;
        const MoveDef* m = registry_.move(id);
        if (m && m->kind != slotRequiredKind(i)) player_.pet.moves.unequip(i);
    }
}

// Critical System Failure ---------------------------------------

void Game::fireCSF() {
    // The dying state's recovery window expired: terminal. CSF is the top modal
    // priority, so it clears any lower-priority modal state it preempts,
    // including explore-mode.
    walk_.end();
    player_.pet.armed.nextDive = DiveArming{};
    player_.pet.armed.lockoutActive = false;
    evolve_ = EvolveScreen{};
    player_.pet.dying.reset();
    csf_.open();
    show(Nav::ModalCSF);
    playSound(Sound::PetLost);
}

void Game::acknowledgeCSF() {
    // The pet becomes a permanent [CORRUPTED] ARCH record (greyed, NO rack slot,
    // ) and the active save is vacated -> the Decryption Hatch. Not
    // logged in v1; the record is the lasting trace.
    if (player_.pet.creature) {
        SaveRecord rec;
        std::strncpy(rec.id, player_.pet.creature->id, kSaveIdCap - 1);
        rec.status = static_cast<uint8_t>(RecordStatus::Corrupted);
        rec.generation = player_.pet.generation;
        player_.op.arch.records.push_back(rec);
    }
    player_.pet.dying.reset();
    startHatch();      // player_.pet.creature = nullptr -> line-select, then a fresh egg
    persistSave();     // the record + vacated active survive an immediate reboot
}

}  // namespace mal
