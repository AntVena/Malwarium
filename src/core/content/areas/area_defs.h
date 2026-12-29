// area_defs.h: the EXPL ladder, one AreaDef per folder under src/core/content/areas/. Everything
// that makes an area itself is in its own area.cpp. Its DIFFICULTY is not: that is its place in
// kAreaList (areaTier), so the ladder can be reordered or spliced without re-tuning a row.
// The endless zones have no ladder in them and are not AreaDefs (endless_zone.h).
#pragma once

#include <cstdint>
#include <cstring>

#include "core/content/areas/endless_zone.h"
#include "core/content/defs.h"
#include "core/content/story.h"
#include "core/is_index.h"
#include "core/render/scene_id.h"

namespace mal {

constexpr int kSubAreasPerArea = 5;

template <typename T, int N>
constexpr int arrLen(const T (&)[N]) { return N; }

constexpr int kMaxShopCostItems = 3;

// Taken from the bag on purchase (Shop::buy), beside the listing's Bits.
struct ShopItemCost {
    const char* itemId = nullptr;
    int qty = 0;
};

// One row of a storefront: an ItemDef id in an item shop, a ModDef id in a mod shop. `bitsPrice` is
// what THIS shop charges, and may differ from the item's own on purpose.
struct ShopListingDef {
    const char* id;
    int stock;
    int bitsPrice;
    ShopItemCost costs[kMaxShopCostItems] = {};
};

// An item shop or a mod shop. Its stock refills on every visit.
struct AreaStorefrontDef {
    const char* name;
    const ShopListingDef* listings;
    int listingCount;
};

constexpr int kMaxSubBossRounds = 3;

// One round of a sub-area boss fight. `rung` is a DELTA on the sub-area's own depth: -1 is an
// escort a sub-area shallower than the boss it guards (subBossEnemy, boss_roster.cpp).
struct SubBossRound {
    const char* name;
    int rung = 0;
    // For a round that is a DIFFERENT malbeast from its boss, as the Joker's pawns are; nullptr
    // wears the boss's.
    const char* sprite = nullptr;
};

// How many moves a boss carries BEYOND the shared spine. A fighter picks evenly over its kit
// (Combat::chooseMove), so every one added is a slice of its turns.
constexpr int kMaxBossTeaches = 2;

// One sub-area boss. `name` is the BANNER, and `rounds` what it is FOUGHT as: back to back, with
// carried Health.
struct SubBossDef {
    const char* name;
    // Two rows, idle then attack (tools/gen_malbeast_art.py). nullptr = not drawn yet, and the
    // fight borrows kUndrawnBossSprite.
    const char* sprite;
    // Moves on top of its depth's own (subBossEnemy). A drop comes from the beaten enemy's kit
    // (Game::rollEnemyMoveDrop), so a move no row names cannot be earned anywhere.
    const char* teaches[kMaxBossTeaches] = {};
    SubBossRound rounds[kMaxSubBossRounds] = {};

    // An empty list is one round, named by the banner.
    int roundCount() const {
        int n = 0;
        while (n < kMaxSubBossRounds && rounds[n].name) ++n;
        return n > 0 ? n : 1;
    }
    SubBossRound round(int i) const {
        if (!isIndex(i, kMaxSubBossRounds) || !rounds[i].name) return {name, 0, nullptr};
        return rounds[i];
    }
};

constexpr int kGuardianLines = 3;

// One moment, said twice: `cant` is what it SAYS, enciphered as the riddle is, and `seen` what the
// pet OBSERVES, always in plain words. At zero sigils the gesture is all a player has, and as the
// Cant comes in the words arrive under one they already understood.
// `seen` is ONE panel line (kRiddleBodyCols) and `cant` at most two, or they compete with the
// riddle.
struct GuardianLine {
    const char* cant;
    const char* seen;
};

// How a meeting ENDS, indexing GuardianDef::outcomes. Pleased and Displeased are how a riddle
// lands; Affront and Boon are the fluency bands that never ask one (Game::startShiboleet).
enum class GuardianOutcome : uint8_t { Pleased, Displeased, Affront, Boon };
constexpr int kGuardianOutcomes = 4;

// One area's GUARDIAN: the one creature that would rather TALK than fight (game_shiboleet.cpp). It
// is met on the walk and not on the ladder. How far it out-classes the area is the same step
// everywhere (kGuardian*, tunables.h).
struct GuardianDef {
    const char* name;
    const char* teaches[kMaxBossTeaches] = {};
    // One is drawn per meeting.
    GuardianLine lines[kGuardianLines] = {};
    // How it TAKES the answer, by GuardianOutcome. Without `displeased` the fight after a wrong
    // reply would arrive with no stated cause.
    GuardianLine outcomes[kGuardianOutcomes] = {};
};

struct AreaDef {
    const char* id;    // stable id, e.g. "citrus_circuit" (matches the folder name)
    const char* name;  // display name, e.g. "CITRUS CIRCUIT"
    // Its name on the walk's badge (Game::exploreBadgeLabel). SEVEN characters is what the line can
    // spare, and a gate measures it. Authored, since no rule cuts every name well. nullptr is the
    // first word of `name`.
    const char* badge;
    const char* title; // zone-completion Title granted on clearing this area's gauntlet
    // Its backdrop. SceneId::None is a plain `paper` field.
    SceneId scene;
    const char* subAreas[kSubAreasPerArea];      // 5 named stretches
    SubBossDef subBosses[kSubAreasPerArea];      // 5 sub-area bosses (sub 4 = signature)
    const char* areaBossName;                    // the area gauntlet's overall banner
    // On a Daemon-wide cell, so the boss stands bigger than its gang. Worn by the gauntlet's last
    // round; nullptr borrows kUndrawnBossSprite.
    const char* areaBossSprite;
    // Carried by the last round of its gauntlet and nowhere else. nullptr teaches nothing of its
    // own.
    const char* areaBossMoveId;
    // The signature (sub 4) boss's rider: the THREAT this area's own loot answers, as the Bayou's
    // stun is answered by its Watchdog Timer. nullptr = none.
    const char* apexThreatMoveId;
    // The Attack and the Defend its ordinary malbeasts field (applyWildSubAreaRamp,
    // enemy_scaling.h), and so what walking here can teach. nullptr adds nothing to the ramp's own
    // kit.
    const char* wildAttackMoveId;
    const char* wildDefendMoveId;
    // By roster id (wild_roster.cpp), rolled between. Both nullptr fields its TIER's pair.
    const char* wilds[2];
    GuardianDef guardian;
    AreaStorefrontDef shop;     // item storefront: listings resolve via ContentRegistry::item
    AreaStorefrontDef modShop;  // mod storefront: listings resolve via ContentRegistry::mod
    const char* const* modPoolIds;  // this area's mod-loot table (drop weighted by rarity)
    int modPoolCount;
    // What a won wild encounter can hand over, each row at its item's own dropWeight unless it
    // names one (items/pools.h). Written out in full, and led by the four staples every area
    // shares: two snacks, the combat shield, and the cleaner, since fighting is what fragments a
    // pet.
    const LootEntry* wildLootPool;
    int wildLootPoolCount;
    // Its chapters (content/story.h). Zeroed is an area not written yet, and fires nothing.
    AreaStoryDef story;
};

extern const AreaDef kAreaCitrusCircuit;
extern const AreaDef kAreaPirateBayou;
extern const AreaDef kAreaNetSeaCrossing;
extern const AreaDef kAreaNapstorrentMoors;
extern const AreaDef kAreaCastleRapidscare;
extern const AreaDef kAreaSilkLode;

// The ladder, in unlock order, and the only place its shape is stated: everything sized by it
// follows. An entry anywhere but the END also needs, in the same commit, a SAVE MIGRATION (save.h's
// ladderInserts: persisted flags are positional) and a look at each mod's `powerTier` past the
// seam.
inline constexpr const AreaDef* const kAreaList[] = {
    &kAreaCitrusCircuit, &kAreaPirateBayou,        &kAreaNetSeaCrossing,
    &kAreaNapstorrentMoors, &kAreaCastleRapidscare, &kAreaSilkLode,
};
constexpr int kAreaCount = sizeof(kAreaList) / sizeof(kAreaList[0]);

// A mod's rank (ModDef::powerTier) IS a ladder depth: rank N is what area N-1 hands out.
constexpr int kModPowerTiers = kAreaCount;

// Out of range reads area 0.
inline const AreaDef& area(int idx) {
    if (!isIndex(idx, kAreaCount)) idx = 0;
    return *kAreaList[idx];
}

// An index off either end of the ladder reads its nearest rung.
constexpr int clampArea(int areaIdx) {
    return areaIdx < 0 ? 0 : areaIdx < kAreaCount ? areaIdx : kAreaCount - 1;
}
constexpr int clampSub(int sub) {
    return sub < 0 ? 0 : sub < kSubAreasPerArea ? sub : kSubAreasPerArea - 1;
}

// What bosses, Bits and mods scale by: a 1-based DEPTH, from ladder position.
inline int areaTier(int idx) { return clampArea(idx) + 1; }

// A drop pool, from a ladder area or an endless zone's sector: empty where the index is neither.
struct AreaLootTable { const LootEntry* rows; int count; };

// -1 if no area answers to it. For anything that means a PLACE: a rung is renumbered by a splice,
// and an id is not.
inline int areaIndexById(const char* id) {
    if (!id) return -1;
    for (int i = 0; i < kAreaCount; ++i)
        if (std::strcmp(kAreaList[i]->id, id) == 0) return i;
    return -1;
}

// The ladder is climbed in order: area 0 is always open, and each one after it once the area
// before has been cleared. `cleared` is one flag per area; null reads as none.
inline bool ladderAreaOpen(int idx, const bool* cleared) {
    if (idx <= 0 || idx >= kAreaCount) return idx == 0;
    return cleared && cleared[idx - 1];
}
// An endless zone opens by reaching the area its row names, or by clearing it. An id that
// names no area leaves the zone locked.
inline bool ladderZoneOpen(const EndlessZoneDef& z, const bool* cleared) {
    const int gate = areaIndexById(z.unlockAreaId);
    if (gate < 0) return false;
    return z.opensOnClear ? cleared && cleared[gate] : ladderAreaOpen(gate, cleared);
}

// One past the last real area each, so a test for `0 <= idx < kAreaCount` excludes them.
constexpr int kDeepWebSector = kAreaCount + kDeepWebZone;
constexpr int kDarkWebSector = kAreaCount + kDarkWebZone;

// The endless zone at `sector`, or nullptr for a ladder area and anything out of range.
inline const EndlessZoneDef* endlessZone(int sector) {
    const int i = sector - kAreaCount;
    return isIndex(i, kEndlessZoneCount) ? kEndlessZones[i] : nullptr;
}

// The pet level both endless zones are FRAMED at: where the tier-3 body they roll is a fair fight
// with no stat points spent on it. Budgets answer only the surplus over it, so the curve is the
// same at any level and the streak is the score.
// Measured: a level 18 Script, as the Dive's unlock finds it, wins its first fight about nine times
// in ten. Spending a full level's points on top shut that pet out; spending none past this level
// would make it trivial for a Daemon.
constexpr int kEndlessParLevel = 18;

inline AreaLootTable areaWildLootTable(int areaIdx) {
    if (const EndlessZoneDef* z = endlessZone(areaIdx))
        return {z->wildLootPool, z->wildLootPoolCount};
    // Not area()'s clamp: area 0's drops for a bad sector would be a silent wrong answer.
    if (!isIndex(areaIdx, kAreaCount)) return {nullptr, 0};
    const AreaDef& a = area(areaIdx);
    return {a.wildLootPool, a.wildLootPoolCount};
}

}  // namespace mal
