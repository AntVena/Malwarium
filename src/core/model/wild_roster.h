// wild_roster.h: every wild malbeast, and which of them a place fields. Authored bodies only:
// enemy_scaling.h is what a depth does to one.
#pragma once

#include <cstdint>

#include "core/content/areas/endless_zone.h"
#include "core/model/combat_enemy.h"

namespace mal {

// How many wilds a tier, or an area, rolls among.
constexpr uint32_t kWildMalbeastVariants = 2;

// The roster is append-only: a wild's place in it is its number in the Operator's malbeastsSeen and
// malbeastsDefeated sets.
constexpr int kWildMalbeastCount = 16;
// How many the sets hold. The save writes them as a list of bytes, so raising this is the
// whole of making room for more.
constexpr int kWildMalbeastCap = 128;
static_assert(kWildMalbeastCount <= kWildMalbeastCap, "raise kWildMalbeastCap");
const char* wildMalbeastId(int rosterIdx);   // "glitchhog", as the 'Pedia and the areas name it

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

// The roster number of the wild called `enemyName`, or -1 for a boss, a dummy or a nameless wild,
// none of which leaves a seen or defeated mark.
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
