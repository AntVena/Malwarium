// wild_roster.h: every wild malbeast, and which of them a place fields. Authored bodies only:
// enemy_scaling.h is what a depth does to one.
#pragma once

#include <cstdint>

#include "core/content/areas/endless_zone.h"
#include "core/model/combat_enemy.h"

namespace mal {

// How many variants each tier of the wild roster rolls among. Named because code that
// asks what a rung can field walks them all (subAreaMovePool), and a bare 2 there would
// be unexplained.
constexpr uint32_t kWildMalbeastVariants = 2;

// The fixed wild-malbeast roster: index = its number in the
// Operator's malbeastsSeen/malbeastsDefeated sets, so rows are only appended. Ids are the slugged
// (lowercase, non-alnum -> '_') form of each CombatEnemy::name, matching the 'Pedia catalog
// (tools/dump_content.cpp).
constexpr int kWildMalbeastCount = 16;
// How many the sets hold. The save writes them as a list of bytes, so raising this is the
// whole of making room for more.
constexpr int kWildMalbeastCap = 128;
static_assert(kWildMalbeastCount <= kWildMalbeastCap, "raise kWildMalbeastCap");
extern const char* const kWildMalbeastIds[kWildMalbeastCount];  // "glitchhog" .. "vulnture"

// Roster row `rosterIdx` (clamped): for a walk over every wild, as opposed to the
// pairs an area or tier fields.
CombatEnemy wildMalbeastAt(int rosterIdx);

// The roster's deepest tier: an area deeper than it fields a tier-3 body.
constexpr int kWildTopTier = 3;

// A TIER's pair (1..kWildTopTier, deeper clamps), rolled among kWildMalbeastVariants.
// `variantRoll` is caller-owned (the shared Game LCG) so the pick is deterministic under a
// fixed seed; 0 picks the first variant. What an area that names no pair fields.
CombatEnemy wildMalbeast(int sectorTier, uint32_t variantRoll = 0);

// An AREA's pair: the two wilds its row names (AreaDef::wilds), or its tier's pair when it
// names none. This is what a walk in ladder area `areaIdx` meets.
CombatEnemy wildMalbeastIn(int areaIdx, uint32_t variantRoll = 0);

// Resolve a CombatEnemy::name (e.g. "GlitchHog", "Segfault Pup") to its roster index
// by slugging (lowercase, non-alnum -> '_') and matching against kWildMalbeastIds.
// Returns -1 for anything not on the roster (sub-area/area bosses, Sim dummies, the debug
// "Lethal" enemy), so only the WILD malbeast path ever sets a seen/defeated bit.
int wildMalbeastIndex(const char* enemyName);

// How many different things a run at `depth` can meet: the zone's roster wilds, and its
// nameless bodies that far down or shallower.
int endlessWildsAt(const EndlessZoneDef& z, int depth);

// One of those, evenly rolled and unscaled. A nameless one gets its word and its move from
// the same roll.
CombatEnemy endlessWild(const EndlessZoneDef& z, int depth, uint32_t roll = 0);

// One nameless wild by its place in each of the zone's lists. Its name is on no roster, so
// wildMalbeastIndex answers -1 and it leaves no 'Pedia mark.
CombatEnemy endlessNameless(const EndlessZoneDef& z, int body, int word, int stray);

} // namespace mal
