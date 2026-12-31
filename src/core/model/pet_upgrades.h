// pet_upgrades.h: what a PET carries for the rest of its life. Most is granted ONCE by an Epic dish
// (items/dishes.h). BOND is earned by raising it, and the FAVOURITE DISH and CABINET are rolled for
// it and found by feeding it and playing with it.
// It belongs to the CREATURE, so evolution and the rack keep it.
//
// Adding one: a field here, its ItemEffect::Kind and applier (item_defs.h, Game::applyItemEffects),
// its line in the save codec's tail, and a BUFFS row.
#pragma once

#include <algorithm>
#include <cstdint>

#include "tunables.h"   // kLevelStatCount: the combat-stat axis statBonus is indexed on
#include "core/content/content_arcade.h"
#include "core/content/defs.h"

namespace mal {

// A meal counts only below full, and XP only from fights: passive farming builds none.
enum class BondSource : uint8_t { Food, Games, Adventure };
static_assert(static_cast<int>(BondSource::Adventure) + 1 == kBondSources);

// In basis points of extra XP (1 is +0.01%), so one XP of adventure is a whole number.
inline constexpr int kBondFoodBp = 100;          // +1% per meal, only below full
inline constexpr int kBondGameBp = 50;           // +0.5% per arcade game finished
inline constexpr int kBondAdventureBpPerXp = 1;  // +0.01% per XP won in a fight
inline constexpr int kBondSourceCapBp = 10000;   // each source tops out at +100%

struct PetUpgrades {
    // Minutes off the wait for each point of Bandwidth. Tiramisudo.
    int bandwidthRegenMin = 0;
    // OFF-LEVEL points, by LevelStat. They count fully in combat, and in neither the level nor the
    // Rollback picker, so a Rollback never takes a pet below what it was fed.
    int statBonus[kLevelStatCount] = {0};
    // Percent on every XP award this pet takes.
    int xpRatePct = 0;
    // Null until it is rolled (Game::ensureFavouriteFood), and hidden until it is fed. Kept apart
    // from statBonus, so finding it never closes an Epic dish's once-a-life gate.
    const ItemDef* favouriteFood = nullptr;
    bool favouriteFound = false;
    // The same way (Game::ensureFavouriteCabinet), and hidden until it is played.
    const ArcadeGameDef* favouriteCabinet = nullptr;
    bool cabinetFound = false;
    // By BondSource, in basis points, each capped at kBondSourceCapBp.
    int bondBp[kBondSources] = {0};

    // Minutes awake per +1 Bandwidth.
    uint32_t bandwidthRegenMinutes() const {
        return static_cast<uint32_t>(
            std::max(static_cast<int>(kBandwidthRegenMinutesFloor),
                     static_cast<int>(kBandwidthRegenMinutesPerPoint) - bandwidthRegenMin));
    }
};

inline void addBond(PetUpgrades& u, BondSource s, int bp) {
    int& v = u.bondBp[static_cast<int>(s)];
    v = std::min(kBondSourceCapBp, v + bp);
}

inline int bondTotalBp(const PetUpgrades& u) {
    int total = 0;
    for (int bp : u.bondBp) total += bp;
    return total;
}

// At this much Bond a pet does its line's resting trick when asked (Game::petIt), and not only when
// it feels like it.
inline constexpr int kBondTrickBp = 2500;

inline bool bondEarnsTricks(const PetUpgrades& u) { return bondTotalBp(u) >= kBondTrickBp; }

// To each combat stat.
inline constexpr int kFavouriteFoodStatBonus = 3;

// Rare or better, so a favourite is worth finding.
inline bool favouriteFoodEligible(const ItemDef& d) {
    return itemCategory(d) == ItemDef::Category::Food && d.rarity >= ItemDef::Rarity::Rare;
}

// One any pet can meet from the start, so none is stuck behind an unlock.
inline bool favouriteCabinetEligible(const ArcadeGameDef& d) {
    return d.unlock == ArcadeUnlock::Always;
}

// Every ONCE-PER-PET gate a row can be held to, so one function answers for the engine, the ITEMS
// screens and the 'Pedia. Pet::lifetimeGates() fills it.
struct PetLifetimeGates {
    PetUpgrades upgrades;
    bool careMistakeWipeSpent = false;   // ItemEffect::Kind::RemoveCareMistakeOnce
    bool mistakeShieldSpent = false;     // ItemEffect::Kind::ClearMistakeShieldOnce
};

// False for a row with no such grant. To DISPLAY it, ask itemIsOncePerPetLifetime(d) first: "no
// grant" and "already taken" must never read the same.
inline bool lifetimeGrantSpent(const ItemDef& d, const PetLifetimeGates& g) {
    for (const ItemEffect& e : d.effects) {
        switch (e.kind) {
            case ItemEffect::Kind::RemoveCareMistakeOnce:
                if (g.careMistakeWipeSpent) return true;
                break;
            case ItemEffect::Kind::ClearMistakeShieldOnce:
                if (g.mistakeShieldSpent) return true;
                break;
            case ItemEffect::Kind::BandwidthRegenBonusMin:
                if (g.upgrades.bandwidthRegenMin > 0) return true;
                break;
            case ItemEffect::Kind::StatPointPower:
            case ItemEffect::Kind::StatPointDefense:
            case ItemEffect::Kind::StatPointSpeed:
            case ItemEffect::Kind::StatPointHealth: {
                const int stat = statPointEffectIndex(e.kind);
                if (stat >= 0 && g.upgrades.statBonus[stat] > 0) return true;
                break;
            }
            case ItemEffect::Kind::XpRateBonusPct:
                if (g.upgrades.xpRatePct > 0) return true;
                break;
            default:
                break;
        }
    }
    return false;
}

}  // namespace mal
