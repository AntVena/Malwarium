// wild_roster.h: every wild malbeast, and which pair a place fields. Authored bodies only:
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

// The fixed wild-malbeast roster: index = bit position in Game's
// malbeastSeen/malbeastDefeated masks, so rows are only appended. Ids are the slugged
// (lowercase, non-alnum -> '_') form of each CombatEnemy::name, matching the 'Pedia catalog
// (tools/dump_content.cpp). The masks are uint16 (save.h), which is the ceiling: a 17th
// wild needs the save format widened first.
constexpr int kWildMalbeastCount = 16;
static_assert(kWildMalbeastCount <= 16, "the seen/defeated masks are uint16");
extern const char* const kWildMalbeastIds[kWildMalbeastCount];  // "glitchhog" .. "vulnture"

// Roster row `rosterIdx` (clamped): for a walk over every wild, as opposed to the
// pairs an area or tier fields.
CombatEnemy wildMalbeastAt(int rosterIdx);

// The roster's deepest tier: an area deeper than it fields a tier-3 body.
constexpr int kWildTopTier = 3;

// A TIER's pair (1..kWildTopTier, deeper clamps), rolled among kWildMalbeastVariants.
// `variantRoll` is caller-owned (the shared Game LCG) so the pick is deterministic under a
// fixed seed; 0 picks the first variant. What the Deepweb Dive fields, and what a named
// pair falls back to when it names none.
CombatEnemy wildMalbeast(int sectorTier, uint32_t variantRoll = 0);

// An AREA's pair: the two wilds its row names (AreaDef::wilds), or its tier's pair when it
// names none. This is what a walk in ladder area `areaIdx` meets.
CombatEnemy wildMalbeastIn(int areaIdx, uint32_t variantRoll = 0);

// A named PAIR's wild: `pair` holds roster ids (AreaDef::wilds or
// EndlessZoneDef::wilds), with `fallbackTier`'s pair standing in when it names none.
CombatEnemy wildMalbeastOf(const char* const (&pair)[kWildMalbeastVariants], int fallbackTier,
                           uint32_t variantRoll = 0);

// Resolve a CombatEnemy::name (e.g. "GlitchHog", "Segfault Pup") to its roster index
// by slugging (lowercase, non-alnum -> '_') and matching against kWildMalbeastIds.
// Returns -1 for anything not on the roster (sub-area/area bosses, Sim dummies, the debug
// "Lethal" enemy), so only the WILD malbeast path ever sets a seen/defeated bit.
int wildMalbeastIndex(const char* enemyName);

// One of the zone's wild pair, unscaled: the row's own, or the top tier's.
CombatEnemy endlessWild(const EndlessZoneDef& z, uint32_t variantRoll = 0);

} // namespace mal
