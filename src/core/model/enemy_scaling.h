// enemy_scaling.h: what a depth does to an authored enemy body. The ladder's ramp and
// level bands, the spread one meeting rolls, and the endless zones' climb.
#pragma once

#include <cstdint>
#include <vector>

#include "core/content/areas/endless_zone.h"
#include "core/content/defs.h"             // kLevelStatCount
#include "core/model/combat_enemy.h"

namespace mal {

// Within-sub-area / between-area wild difficulty ramp. wildMalbeast() gives a sector's
// sub-0 baseline; this thickens it as the player pushes deeper, so early sub-areas stay
// winnable for a fresh pet while later ones gate on a stronger pet. `areaIdx` and `sub`
// fold into one depth rung. Stamps the rung's band centre as `level` (applyLevelBand moves
// it to the pet) and applies the stat half of a level-up, so deeper wilds are meaner.
//
// It is also the only per-AREA statement in an otherwise tier-keyed path: it reads the
// area's own wild pair off its row (AreaDef::wildAttackMoveId / wildDefendMoveId). The
// Attack at every rung, the Defend from kWildAreaDefendSub. wildMalbeast() is keyed by
// tier, and three tiers are shared across five areas, so this is where an area is itself.
void applyWildSubAreaRamp(CombatEnemy& e, int areaIdx, int sub);

// A wild body read back as stat points over the top tier's frame (kWildBodyFrame*), in
// spendStatBudget's order: power, defense, speed, Health. Exact for the rows authored on
// that frame (every area pair past tier 2, and the crawl's).
void wildBodyPoints(const CombatEnemy& e, int (&out)[kLevelStatCount]);

// How far one meeting at sub-area `sub` may move each stat's share of the body, in percent
// either way: kWildSpreadFirstPct at an area's first sub-area, kWildSpreadStepPct less
// at each one after, so the body homes in on its authored shape as the player goes deeper.
int wildBodySpreadPct(int sub);

// How much bigger every stat of a wild body is at sub-area `sub`, in percent: 0 at an
// area's first, kWildClimbLastPct at its last, in even steps (applyWildSubAreaRamp).
int wildBodyClimbPct(int sub);

// One meeting's body for a ladder wild, called after applyWildSubAreaRamp: each stat the
// body has is reweighted within wildBodySpreadPct(sub), then all are scaled back so the
// body is as big as before and only distributed differently. The endless zones skip it:
// their bodies are already a random spend on the pet's level. `roll` is caller-owned (the
// shared Game LCG).
void rollWildBody(CombatEnemy& e, int sub, uint32_t roll);

// A ladder band's centre at `rung` of area `areaIdx` (kBandLevelsPerArea). A wild sits on
// its sub-area's rung and a boss on the one past it, so `rung` may reach
// kSubAreasPerArea, or go negative for an escort drawn below the area's first sub-area.
int ladderBandCentre(int areaIdx, int rung);

// The effective level inside the band around `centre` for a pet at `petLevel`.
int bandedLevel(int centre, int petLevel);

// Moves `e` from its band centre (`e.level`) to its banded level for `petLevel`, and adds or
// removes one stat point per level moved: drawn from `roll`, or evenly across the four
// stats when `roll` is null so an authored boss is the same wall every time.
void applyLevelBand(CombatEnemy& e, int petLevel, const uint32_t* roll);

// The ENDLESS ZONES' fights (content/areas/endless_zone.h). `depth` is the run's win
// streak, and the zone's row says how fast it bites.
//
// The level a zone's wild fights at against a pet of `petLevel`, `depth` wins in: the pet's
// own plus a logarithmic bonus. applyEndlessScale stamps it on the enemy, and the walk's XP
// readout prices a win by it.
int endlessEnemyLevel(const EndlessZoneDef& z, int petLevel, int depth);

// Scale a top-tier wild to the PET's level and this depth: its level, a random spread of
// stat points (the pet's SURPLUS over kEndlessParLevel, so the same body is a fair fight at
// the level the zones are framed at and a peer past it, plus a linear depth term that never
// flattens), and its kit. Mutates `e`; `petLevel`/`depth` clamp at 0. `roll` is
// caller-owned (the shared Game LCG).
void applyEndlessScale(CombatEnemy& e, const EndlessZoneDef& z, int petLevel, int depth = 0,
                       uint32_t roll = 0);

// What a DIVE enemy knows at `depth`: two distinct ids drawn from that depth's rung
// (deepweb_dive/area.h documents the rungs and the boss-move gate). Split out from
// applyEndlessScale so the depth→kit rule can be tested without building an enemy.
std::vector<const char*> deepWebMoveIds(int depth, uint32_t roll);

} // namespace mal
