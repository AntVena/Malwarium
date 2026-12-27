// pet.h: the Pet record (CONTRIBUTING, "Where state lives"). Everything about one
// creature, grouped by how long it lasts. Game holds the active pet as Player::pet; ARCH's
// rack holds stored pets as SaveStoredPet.
//
// The part a field sits in decides what moving the pet does to it: storing a pet on the
// rack keeps the lifetime and current-life parts and clears PetArmed, since everything in
// it can be armed again. Pet::stored and Pet::thawed are that move, and the only mapping
// between a Pet and its save record: the save writes the active pet through them too, with
// PetArmed::saved beside it. A new egg is a new Pet (Pet::laid).
#pragma once

#include <cstdint>
#include <vector>

#include "tunables.h"   // kLevelStatCount, kMaxMoveSlots
#include "core/content/areas/endless_zone.h"
#include "core/content/defs.h"
#include "core/deadline.h"
#include "core/model/dying_window.h"
#include "core/model/explore_walk.h"   // DepthArming
#include "core/model/loadout.h"
#include "core/model/move_loadout.h"
#include "core/model/pet_model.h"
#include "core/model/pet_upgrades.h"

namespace mal {

class ContentRegistry;
struct SaveArmedPet;
struct SaveStoredPet;

// A move slot's stamped kind: Unset until Pet::settleSlots first fills it, then
// locked for the pet's life.
enum class SlotKind : uint8_t { Unset, Attack, Defend };

// The USB port. A device is applied to the pet like an injection, so its patch is the
// pet's, and only an Eject-USB or a new egg removes it.
struct UsbPatch {
    // Bad-USB and Signed-USB write the same field, so the most recent one fires. Read
    // through Pet::pathBranch wherever the care budget would pick a branch, and
    // consumed at the evolution it steers (completeEvolution).
    BranchOverride branch = BranchOverride::None;
    // Sandbox/Hypervisor-USB: 1 = none; 2 or 4 stretches this stage's evolution dwell
    // (stageDwellMs) and multiplies every XP award (xpWorth) by that much. Armable at
    // Process only and spent at the evolution it stretched. While above 1 the port is
    // full and no USB item is usable (Game::usbPortGate).
    int soakFactor = 1;
    // Halt-USB: hasNextStage() is false while it is in. Never consumed at a boundary,
    // because none arrives while it holds.
    bool hold = false;
};

// Once-per-life item grants, and the shield one of them arms (save v21).
struct PetGrants {
    bool shieldActive = false;   // Restore Point: blocks the next care mistake (addCareMistake)
    bool shieldSpent = false;    // the Restore Point has been used on this pet
    bool yubiSpent = false;      // the Yubi-Cookie has been used on this pet
};

// What waits for the pet's next run of one endless zone (kEndlessZones), handed to the run as
// it starts (Game::startEndlessZone). What a run in progress spends is the walk's
// (ExploreWalk::arming).
struct ZoneGear {
    static constexpr int kNoStart = -1;
    static constexpr int kUseBest = -2;   // this pet's best depth, read as the run starts
    DepthArming next;
    int startDepth = kNoStart;
    int startBonusPct = 0;                // the pay that rides with the start depth
    void armStart(int depth) {
        startDepth = depth;
        startBonusPct = 0;
    }
};

// Effects armed on the pet for now, by items a player can use again.
struct PetArmed {
    // Ambig-USB (save v28): guarantees the next Process->Script Trojan divert
    // (fireEvolution), and is spent when the pet changes, whether or not it had a target.
    bool trojanDivert = false;
    // Backup Drive (save v30): how long the death-save stays armed, on the
    // lifetimeUptimeMs() clock. A fight that spends it clears it early; using the item again
    // overwrites it. A Sim Battle fights without it.
    Deadline backupShield;
    ZoneGear gear[kEndlessZoneCount];
    // The FRESH PATCH buff: the power bonus a boot on newer firmware grants
    // (Game::grantPatchBuff), on the lifetimeUptimeMs() clock. Saved (v76), so a reboot
    // inside the window keeps what is left of it.
    Deadline patchBuff;
    // Stacking foods (Polltatoes) eaten since the pet last lost a Hunger point to decay.
    // The next decay tick ends the run, so it is not saved.
    int stackingFoodRun = 0;
    // The Lockout: Hunger hit zero and the modal is counting down.
    bool lockoutActive = false;
    Deadline lockout;
    bool lockoutReminded = false;
    // This hunger's error is already on the pet: it was starving in the save it came back
    // from, and the Lockout that save was written under had charged it.
    bool hungerCharged = false;

    // Drop the timed buffs that have run out, as the clock runs.
    void lapseBuffs(uint32_t uptimeMs) {
        backupShield.lapse(uptimeMs);
        patchBuff.lapse(uptimeMs);
    }

    // What the active pet's save keeps of this part: the Backup Drive and FRESH PATCH
    // deadlines and the Ambig-USB divert. Everything else comes back as a reboot
    // leaves it, with no gear armed and no Lockout running.
    SaveArmedPet saved() const;
    static PetArmed loaded(const SaveArmedPet& s);
};

// XP to climb from `level` to the next: kLevelXpBase grown by kLevelXpGrowthPct a level.
int xpForLevel(int level);

struct Pet {
    // Null between an ARCH Store and the next egg, and while a line is being chosen.
    const CreatureDef* creature = nullptr;
    const EggLineDef* line = nullptr;   // the egg line that laid it
    PetModel model;

    // --- Kept for life ----------------------------------------------------------
    PetUpgrades upgrades;
    // Every distinct food it has been fed (save v62), written where a dish is eaten
    // (a feeding or a fight, via markFoodEaten): holding a dish is not tasting it.
    std::vector<const ItemDef*> foodsEaten;
    PetGrants grants;
    UsbPatch usb;
    // Its deepest run in each endless zone, in kEndlessZones order, kept apart because a
    // depth in one is not worth a depth in another. The Checkpoint Bell targets the dive's.
    int bestDepth[kEndlessZoneCount] = {};
    int generation = 0;    // its ordinal among every egg laid
    int defragCount = 0;   // successful defrags (save v16)

    // --- Progress through this life ---------------------------------------------
    int level = 0;   // always the sum of statPoints: food's points are upgrades.statBonus
    int xp = 0;      // banked toward the next level
    // Earned combat-stat points, indexed by LevelStat. A level-up
    // adds one at random; Rollback sheds one and Repartition moves one (save v11).
    int statPoints[kLevelStatCount] = {0};
    // The LevelStat index the most recent level-up raised, -1 before the first. Not saved.
    int lastLevelUpStat = -1;
    SlotKind slotKinds[kMaxMoveSlots] = {SlotKind::Unset, SlotKind::Unset, SlotKind::Unset,
                                         SlotKind::Unset};
    MoveLoadout moves;
    ModSlots mods;
    uint32_t stageEnteredMs = 0;      // game-ms the current stage began
    uint32_t bootHatchRemainMs = 0;   // the egg's incubation clock (save v9)
    bool eggOfferMade = false;        // the egg was offered an accelerator; not saved
    DyingWindow dying;                // the 5/5 recovery window (save v42)

    // --- Armed for now -----------------------------------------------------------
    PetArmed armed;

    // OFF-LEVEL points in combat stat `i` (a LevelStat), granted by an Epic dish or a
    // found favourite dish rather than earned: neither sheddable nor counted toward the level.
    // Out-of-range → 0.
    int statBonusPoint(int i) const {
        if (i < 0 || i >= kLevelStatCount) return 0;
        return upgrades.statBonus[i] + (upgrades.favouriteFound ? kFavouriteFoodStatBonus : 0);
    }
    // What combat actually fights with: earned + granted. The single answer to "how many
    // points does this pet have in stat `i`", so no fighter is built from half of it.
    int totalStatPoint(int i) const {
        return ((i >= 0 && i < kLevelStatCount) ? statPoints[i] : 0) + statBonusPoint(i);
    }
    // What an equipped kit adds up to for one mod effect, line affinity folded in.
    int modTotal(const ContentRegistry& reg, ModEffect kind) const;

    // --- Growing. The level always equals the earned points --------------------
    int xpToNextLevel() const { return xpForLevel(level); }
    // What this pet banks from a raw award.
    int xpWorth(int award) const;
    // Bank an award and climb as many levels as it covers, each a point in a stat `rng`
    // picks. Returns the levels gained.
    int gainXp(int award, uint32_t& rng);
    // A stat can give up only an earned point.
    bool canGiveUpPoint(int stat) const {
        return stat >= 0 && stat < kLevelStatCount && statPoints[stat] > 0;
    }
    // Give up a point and its level. Banked XP keeps its share of the way up the shorter rung
    // below, so exactly the level shed is ground again. False if the stat has none.
    bool shedLevel(int stat);
    // Move an earned point between two stats; the level and XP stand.
    bool movePoint(int from, int to);

    // --- Growing up (pet_growth.cpp) -------------------------------------------
    // The branch the next branching evolution takes: what care has earned, unless a Bad-USB
    // or Signed-USB is in the port. A Dying pet is Dying whatever is plugged in.
    CareBranch pathBranch() const;
    // What this pet becomes next, or nullptr at the end of its chain.
    const CreatureDef* successor(const ContentRegistry& reg) const;
    // The Trojan that can cut in on that evolution, or nullptr when none does.
    const CreatureDef* trojanDivert(const ContentRegistry& reg) const;
    // How long the current stage lasts, an armed soak included.
    uint32_t stageDwellMs() const;
    // Is there a boundary ahead? An egg's is its hatch. A Halt-USB leaves none.
    bool hasNextStage(const ContentRegistry& reg) const;
    uint32_t nextStageInMs(const ContentRegistry& reg, uint32_t nowMs) const;   // 0 = due, or none
    bool readyToEvolve(const ContentRegistry& reg, uint32_t nowMs) const;

    // The kind of move slot `slot` holds. An unstamped or missing slot reads as Attack.
    MoveDef::Kind slotTakes(int slot) const {
        const bool defend = slot >= 0 && slot < kMaxMoveSlots &&
                            slotKinds[slot] == SlotKind::Defend;
        return defend ? MoveDef::Kind::Defend : MoveDef::Kind::Attack;
    }
    // Every install ends here. Stamps each slot the stage opens with the creature's kind for
    // it, once and for good, so whoever the pet is when a slot opens decides it. Then puts
    // back any move its slot does not take, and fills what is empty from the moves the pet
    // knows, in roster order, so no slot idles on the innate while something could sit there.
    void settleSlots(const ContentRegistry& reg);
    // Start over on this creature's line: its opening moves, and slots typed afresh.
    void learnLine(const ContentRegistry& reg);

    void noteDepth(int zone, int depth) {
        if (depth > bestDepth[zone]) bestDepth[zone] = depth;
    }

    // The favourite dish, or nullptr while it is still a secret, so the FOODS grid and
    // the 'Pedia cannot give it away.
    const ItemDef* foundFavouriteFood() const {
        return upgrades.favouriteFound ? upgrades.favouriteFood : nullptr;
    }
    // Still an unhatched egg, up to the moment it hatches: a clock cut to nothing is an egg
    // that hatches next, not a pet.
    bool inEggPhase() const { return creature && creature->stage == Stage::BootSector; }
    // A creature out of its egg: there is a pet to care for, fight and evolve.
    bool hatched() const { return creature && !inEggPhase(); }

    // Take an item's `ms` off the incubation clock, down to the reveal window and no
    // further: the last stretch is where the player cracks the shell by hand, so a cut
    // that skipped past it would take that away rather than hand it over.
    void cutIncubation(uint32_t ms);

    // This pet as a save record, at game-ms `nowMs`: a rack slot, or the active pet in
    // the save. PetArmed is left behind (PetArmed::saved keeps the active pet's).
    SaveStoredPet stored(uint32_t nowMs) const;
    // The pet a save record thaws into, at game-ms `nowMs`, with nothing armed. Ids the
    // running content no longer defines are dropped.
    static Pet thawed(const SaveStoredPet& s, const ContentRegistry& reg, uint32_t nowMs);
    // A newly laid egg of `line`, incubating from game-ms `nowMs`, with nothing of any
    // earlier pet. The moves and mods are the caller's: the starting kit is the line's,
    // and a device's first egg keeps the sample mods. Game::installPet seats the
    // creature, and Game numbers the generation.
    static Pet laid(const EggLineDef* line, MoveLoadout moves, ModSlots mods, uint32_t nowMs);
};

}  // namespace mal
