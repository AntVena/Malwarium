// game_core.cpp: how a game begins, and the tick that runs it. The pet's own clock and the
// heartbeat are here; game_cadence.cpp has the faster clocks and game_deadlines.cpp what
// time ends.
#include "core/app/game.h"

#include <algorithm>
#include <utility>

#include "tunables.h"
#include "version.h"
#include "core/render/canvas.h"   // kHeartbeatMs
#include "core/ui/modals.h"   // feedingHoldBeats

namespace mal {

Game::Game(StartMode mode, const char* hatchedCreature, ISaveStore* store, uint32_t seed)
    : registry_(ContentRegistry::embedded()), store_(store), rng_(seed) {
    player_.bag = Inventory::starting();
    player_.pet.mods = ModSlots::starting();

    // The palette is outside this object (core/render/palette.h), so each Game states its theme.
    setThemePick(settings_.theme);

    if (store_) {
        SaveData d;
        if (deserializeSave(store_->load(), d)) {
            applySave(d);
            if (d.firmwareCode < kFirmwareVersionCode) grantPatchBuff();
            if (player_.pet.creature) { show(Nav::Idle); return; }
            startHatch();   // saved between storing one pet and laying the next
            return;
        }
    }

    if (mode == StartMode::Hatched) {
        // Tests and the dev build start on a raised pet, whose operator has met every tip.
        installPet(registry_.creature(hatchedCreature));
        if (player_.pet.inEggPhase()) player_.pet.bootHatchRemainMs = kBootHatchMs;
        seams_.awayDigestOn = false;   // see enableAwayDigest
        for (Tip t : {Tip::MenuOpened, Tip::CareFed, Tip::CareFrag,
                      Tip::CareHappy, Tip::FirstWalk, Tip::FirstError,
                      Tip::NearTheLine, Tip::FirstCache})
            player_.op.reveals.setTipSeen(t);
        player_.pet.generation = 1;
        player_.op.petsRaised = 1;
        player_.pet.learnLine(registry_);
    } else {
        startHatch();
    }
}

bool Game::petReplicates() const {
    if (!player_.pet.hatched()) return false;
    const CreatureLine* line = registry_.creatureLine(player_.pet.creature->line);
    return line && hasLinePassive(line->passives, LinePassive::Replication);
}

int Game::idleCompanionCount() const {
    if (!petReplicates()) return 0;
    // One more for each stage raised, until a Daemon fills every slot the line has.
    static_assert(static_cast<int>(Stage::Daemon) == kWormReplicaSlots);
    return stageIndex(player_.pet.creature->stage);
}

// --- Tick ------------------------------------------------------------------

bool Game::tick(uint32_t nowMs) {
    nowMs_ = nowMs;
    // All six, in this order, every tick: each feeds the next.
    tickModelClocks();
    tickHeartbeat();
    tickAnimClocks();
    tickLifecycle();
    tickHeldGestures();
    tickIdleDefocus();
    return std::exchange(dirty_, false);
}

// Everything measured in real elapsed time and not in beats.
void Game::tickModelClocks() {
    // One sweep finds every row that counts something, wherever the count moved.
    if (lastAchSweepMs_ == 0 || nowMs_ - lastAchSweepMs_ >= kAchSweepIntervalMs) {
        lastAchSweepMs_ = nowMs_;
        sweepAchievements();
    }
    tickAchievementBanner();

    linkPlay_.tickDuel(*this);

    // An egg does not hunger, but its Bandwidth still comes back, so it can be walked.
    if (nowMs_ > lastModelMs_) {
        const uint32_t elapsed = nowMs_ - lastModelMs_;
        if (player_.pet.hatched())
            tickHungerAndAwardXp(elapsed);
        bandwidth_.refill(elapsed, player_.pet.upgrades.bandwidthRegenMinutes() * 60u * 1000u,
                          rig().bandwidthMax(), rig().owned(kRigRowLinkAggregator),
                          kLinkAggregatorPct);
        // Held on every screen that is part of the hatch (Incubation::Holds).
        if (player_.pet.inEggPhase() && screenRow(nav_).incubation == Incubation::Runs) {
            accelerateEggHatch(elapsed);
            if (player_.pet.bootHatchRemainMs == 0) completeHatch();
        }
    }
    lastModelMs_ = nowMs_;
    player_.pet.armed.lapseBuffs(lifetimeUptimeMs());
    player_.op.cant.lapseFlagLocks(lifetimeUptimeMs());
    // The capture's windows; the radio itself is elsewhere.
    air_.capture().tick(nowMs_);
    linkPlay_.tickFlags(*this);   // after the capture, whose window closing banks a flag
}

// The shared ~4fps beat, and everything paced by it. Every beat repaints.
void Game::tickHeartbeat() {
    if (nowMs_ - lastBeatMs_ < static_cast<uint32_t>(kHeartbeatMs)) return;
    lastBeatMs_ = nowMs_;
    beat_++;
    home_.step(habitatBeat(), *this);
    stepScreenBeat();
    dirty_ = true;
}

HabitatBeat Game::habitatBeat() const {
    HabitatBeat habitat;
    habitat.creature = player_.pet.creature;
    habitat.inView = face_ != Face::Hacker &&
                     (nav_ == Nav::Idle || nav_ == Nav::Cursor || nav_ == Nav::ExploreControl);
    // An egg does none of its line's tricks. The colour drift above all: the Metamorphic
    // hatch board (game_chroma.cpp) is about that effect, and the player meets it there.
    if (!player_.pet.hatched()) return habitat;
    const PetModel& m = player_.pet.model;
    if (m.hungerZone() != Zone::Critical && m.fragZone() != Zone::Critical)
        habitat.mood = m.happiness();
    if (const CreatureLine* line = registry_.creatureLine(player_.pet.creature->line)) {
        habitat.trick = line->restingTrick;
        habitat.wearsBorrowedColours = line->wearsBorrowedColours;
    }
    habitat.companions = idleCompanionCount();
    habitat.replicates = petReplicates();
    return habitat;
}

// What is wrong first, so a hand on the pet is also a way to ask it. Only what is critical: a pet
// is a little fragmented or peckish most of the day, and would never be glad of the company.
Emote Game::answerToAHand() const {
    if (player_.pet.inEggPhase()) return Emote::Exclaim;
    const PetModel& m = player_.pet.model;
    if (m.fragZone() == Zone::Critical) return Emote::Sweat;
    if (m.isHungry()) return Emote::Question;
    if (m.happyZone() == Zone::Critical) return Emote::Cross;
    return Emote::Love;
}

void Game::petIt() {
    if (!player_.pet.creature) return;
    const Emote answer = answerToAHand();
    if (home_.playingEmote() == answer) return;   // pressed again, it finishes the one it is on
    if (answer == Emote::Love && bondEarnsTricks(player_.pet.upgrades) &&
        home_.perform(habitatBeat()))
        return;
    home_.emote(answer);
    dirty_ = true;
}

void Game::stepScreenBeat() {
    if (const auto beat = screenRow(nav_).beat) beat(*this);
}

// `then`, once a walk event's screen has stood `beats` unanswered. A press starts it over.
void Game::stepEventHold(int beats, void (Game::*then)()) {
    if (++walk_.eventBeat >= beats) (this->*then)();
}

void Game::stepFeedingBeat() {
    if (feeding_ && ++feeding_->beat >= feedingHoldBeats()) endFeeding();
}

void Game::stepProcessBeat() {
    if (maint_ && !maint_->resolved && ++maint_->beat >= kProcessBeats) resolveMaint();
}

void Game::stepHomeBeat() {
    if (walk_.active) stepWalkPacer();
}

// The walk steps itself on the bare habitat alone, so opening anything pauses it. So does a pet
// worn into the danger band, until a defrag. A+C then A still forces a step.
void Game::stepWalkPacer() {
    if (!walksOn()) {
        walk_.say("TOO FRAGMENTED - DEFRAG");
    } else if (++walk_.stepBeat >= kWalkAutoStepBeats) {
        doExploreStep();
    }
}

void Game::tickHungerAndAwardXp(uint32_t elapsedMs) {
    // The Rig Shop's Passive XP Farming pays for Hunger lost while above its threshold.
    const int hungerBefore = player_.pet.model.hunger();
    player_.pet.model.tick(elapsedMs);
    // Going hungry at all ends a run of stacking food (ItemEffect::Kind::HungerStacking).
    if (player_.pet.model.hunger() < hungerBefore) player_.pet.armed.stackingFoodRun = 0;
    const int rate = rig().level[kRigRowHungerXpRate];
    if (rate <= 0) return;
    const int pointsAboveThreshold =
        hungerBefore - std::max(player_.pet.model.hunger(), rig().hungerXpThreshold());
    if (pointsAboveThreshold > 0) addCombatXp(pointsAboveThreshold * rate);
}

} // namespace mal
