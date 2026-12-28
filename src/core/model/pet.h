// pet.h: everything about one creature (CONTRIBUTING, "Where state lives"), grouped by how long it
// lasts. That decides what a move to ARCH's rack does: the lifetime and current-life parts are
// kept, and PetArmed is cleared, since all of it can be armed again.
// Pet::stored and Pet::thawed are the only mapping between a Pet and its save record, the active
// pet's included.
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

// Unset until Pet::settleSlots first fills it, then locked for the pet's life.
enum class SlotKind : uint8_t { Unset, Attack, Defend };

// The USB port. The patch is the pet's, and only an Eject-USB or a new egg removes it.
struct UsbPatch {
    // Bad-USB and Signed-USB both write this, so the latest fires. Read it through Pet::pathBranch.
    // Spent at the evolution it steers.
    BranchOverride branch = BranchOverride::None;
    // Sandbox/Hypervisor-USB: 1 is none; 2 or 4 stretches this stage and multiplies its XP. Armed
    // at Process only, and spent at the evolution it stretched. Above 1, the port is full
    // (Game::usbPortGate).
    int soakFactor = 1;
    // Halt-USB: no next stage while it is in.
    bool hold = false;

    // A soak or a hold takes nothing but an Eject-USB. The rest never lock: the last one in wins.
    bool locked() const { return soakFactor > 1 || hold; }
};

// One a life. While Armed it takes the next care mistake.
enum class RestorePoint : uint8_t { Unused, Armed, Spent };

// Once-per-life item grants.
struct PetGrants {
    RestorePoint restorePoint = RestorePoint::Unused;
    bool yubiSpent = false;      // the Yubi-Cookie has been used on this pet
};

// What waits for the pet's next run of one endless zone (Game::startEndlessZone). A run in progress
// spends the walk's own (ExploreWalk::arming).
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

struct PetArmed {
    // Ambig-USB: the next Process to Script evolution takes its Trojan divert. Spent when the pet
    // changes, whether or not it had one to take.
    bool trojanDivert = false;
    // Backup Drive: when the death-save lapses, on the lifetimeUptimeMs() clock. A Sim Battle
    // fights without it.
    Deadline backupShield;
    ZoneGear gear[kEndlessZoneCount];
    // FRESH PATCH: the power a boot on newer firmware grants (Game::grantPatchBuff), on the same
    // clock. Saved, so a reboot keeps what is left.
    Deadline patchBuff;
    // Stacking foods (Polltatoes) eaten since the last decay tick, which ends the run. Not saved.
    int stackingFoodRun = 0;
    // Hunger hit zero, and the modal is counting down.
    bool lockoutActive = false;
    Deadline lockout;
    bool lockoutReminded = false;
    // This hunger's care error was already charged by the save it came back from.
    bool hungerCharged = false;

    void lapseBuffs(uint32_t uptimeMs) {
        backupShield.lapse(uptimeMs);
        patchBuff.lapse(uptimeMs);
    }

    // The Backup Drive, FRESH PATCH and Ambig-USB. The rest comes back as a reboot leaves it.
    SaveArmedPet saved() const;
    static PetArmed loaded(const SaveArmedPet& s);
};

// kLevelXpBase, grown by kLevelXpGrowthPct a level.
int xpForLevel(int level);

struct Pet {
    // Null between an ARCH Store and the next egg, and while a line is being chosen.
    const CreatureDef* creature = nullptr;
    const EggLineDef* line = nullptr;   // the egg line that laid it
    PetModel model;

    // --- Kept for life ----------------------------------------------------------
    PetUpgrades upgrades;
    // Written where a dish is EATEN (markFoodEaten): holding one is not tasting it.
    std::vector<const ItemDef*> foodsEaten;
    PetGrants grants;
    UsbPatch usb;
    // Its deepest run in each of kEndlessZones. Kept apart, since depths in two zones do not
    // compare.
    int bestDepth[kEndlessZoneCount] = {};
    int generation = 0;    // its ordinal among every egg laid
    int defragCount = 0;   // successful defrags

    // --- Progress through this life ---------------------------------------------
    int level = 0;   // always the sum of statPoints: food's points are upgrades.statBonus
    int xp = 0;      // banked toward the next level
    // Earned points by LevelStat. Rollback sheds one and Repartition moves one.
    int statPoints[kLevelStatCount] = {0};
    // What the last level-up raised, or -1. Not saved.
    int lastLevelUpStat = -1;
    SlotKind slotKinds[kMaxMoveSlots] = {SlotKind::Unset, SlotKind::Unset, SlotKind::Unset,
                                         SlotKind::Unset};
    MoveLoadout moves;
    ModSlots mods;
    uint32_t stageEnteredMs = 0;      // game-ms the current stage began
    uint32_t bootHatchRemainMs = 0;   // the egg's incubation clock
    bool eggOfferMade = false;        // the egg was offered an accelerator; not saved
    DyingWindow dying;                // the 5/5 recovery window

    // --- Armed for now -----------------------------------------------------------
    PetArmed armed;

    bool hasEaten(const char* foodId) const;
    // What is left of a failing pet's kCsfDyingGraceMs window, or -1 when it is not at 5/5 errors.
    int32_t failingLeftMs() const;

    // --- The USB port, which an Ambig-USB's divert is in too ------------------
    bool usbPortOccupied() const {
        return usb.locked() || armed.trojanDivert || usb.branch != BranchOverride::None;
    }
    void ejectUsb() {
        usb = {};
        armed.trojanDivert = false;
    }

    // What this pet has already taken of the grants it gets once in a life.
    PetLifetimeGates lifetimeGates() const {
        return {upgrades, grants.yubiSpent, grants.restorePoint != RestorePoint::Unused};
    }

    // Points granted by a dish and not earned: they are never shed, and count toward no level.
    int statBonusPoint(int i) const {
        if (i < 0 || i >= kLevelStatCount) return 0;
        return upgrades.statBonus[i] + (upgrades.favouriteFound ? kFavouriteFoodStatBonus : 0);
    }
    // Earned and granted: what combat fights with.
    int totalStatPoint(int i) const {
        return ((i >= 0 && i < kLevelStatCount) ? statPoints[i] : 0) + statBonusPoint(i);
    }
    // The equipped mods' sum for one effect, line affinity folded in.
    int modTotal(const ContentRegistry& reg, ModEffect kind) const;

    // --- Growing. The level always equals the earned points --------------------
    int xpToNextLevel() const { return xpForLevel(level); }
    int xpWorth(int award) const;
    // Climbs as many levels as the award covers, each a point in a stat `rng` picks. Returns how
    // many.
    int gainXp(int award, uint32_t& rng);
    // Only an earned point can go.
    bool canGiveUpPoint(int stat) const {
        return stat >= 0 && stat < kLevelStatCount && statPoints[stat] > 0;
    }
    // Banked XP keeps its share of the way up the shorter rung below, so exactly the level shed is
    // ground again.
    bool shedLevel(int stat);
    // The level and XP stand.
    bool movePoint(int from, int to);

    // --- Growing up (pet_growth.cpp) -------------------------------------------
    // What care has earned, unless a USB steers it. A Dying pet is Dying whatever is plugged in.
    CareBranch pathBranch() const;
    // Null at the end of its chain.
    const CreatureDef* successor(const ContentRegistry& reg) const;
    // What can cut in on that evolution, or null.
    const CreatureDef* trojanDivert(const ContentRegistry& reg) const;
    // An armed soak included.
    uint32_t stageDwellMs() const;
    // An egg's is its hatch. A Halt-USB leaves none.
    bool hasNextStage(const ContentRegistry& reg) const;
    uint32_t nextStageInMs(const ContentRegistry& reg, uint32_t nowMs) const;   // 0 = due, or none
    bool readyToEvolve(const ContentRegistry& reg, uint32_t nowMs) const;

    // An unstamped or missing slot reads as Attack.
    MoveDef::Kind slotTakes(int slot) const {
        const bool defend = slot >= 0 && slot < kMaxMoveSlots &&
                            slotKinds[slot] == SlotKind::Defend;
        return defend ? MoveDef::Kind::Defend : MoveDef::Kind::Attack;
    }
    // Every install ends here. A slot takes its kind from whoever the pet is when the stage opens
    // it, for good. Then any move its slot does not take goes back, and empty slots fill from the
    // moves known, in roster order.
    void settleSlots(const ContentRegistry& reg);
    // Its opening moves, and slots typed afresh.
    void learnLine(const ContentRegistry& reg);

    void noteDepth(int zone, int depth) {
        if (depth > bestDepth[zone]) bestDepth[zone] = depth;
    }

    // Null while it is a secret, so the FOODS grid and 'Pedia cannot give it away.
    const ItemDef* foundFavouriteFood() const {
        return upgrades.favouriteFound ? upgrades.favouriteFood : nullptr;
    }
    // Until the moment it hatches: a clock cut to nothing is still an egg.
    bool inEggPhase() const { return creature && creature->stage == Stage::BootSector; }
    bool hatched() const { return creature && !inEggPhase(); }

    // Down to the reveal window and no further: the last stretch is the player's to crack by hand.
    void cutIncubation(uint32_t ms);

    // PetArmed is left behind; PetArmed::saved keeps the active pet's.
    SaveStoredPet stored(uint32_t nowMs) const;
    // With nothing armed. Ids the content no longer defines are dropped.
    static Pet thawed(const SaveStoredPet& s, const ContentRegistry& reg, uint32_t nowMs);
    // With nothing of any earlier pet. Game::installPet seats the creature, and Game numbers the
    // generation.
    static Pet laid(const EggLineDef* line, MoveLoadout moves, ModSlots mods, uint32_t nowMs);
};

}  // namespace mal
