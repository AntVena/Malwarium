// enemy_scaling.h: what a depth does to an authored enemy body. The ladder's ramp and
// level bands, the spread one meeting rolls, and the endless zones' climb.
#pragma once

#include <cstdint>
#include <vector>

#include "core/content/areas/endless_zone.h"
#include "core/content/defs.h"             // kLevelStatCount
#include "core/model/combat_enemy.h"

namespace mal {

// Stands wildMalbeast()'s baseline up at a rung: stamps the rung's band centre as `level`
// (applyLevelBand moves it to the pet), pays it that rung's stats, its levels and its area's size
// (payAuthoredLevels, kWildAreaBodyPct), and gives it the AREA's own
// moves (AreaDef::wildAttackMoveId, and wildDefendMoveId from kWildAreaDefendSub). wildMalbeast()
// is keyed by tier, which areas share, so this is where an area is itself.
void applyWildSubAreaRamp(CombatEnemy& e, int areaIdx, int sub);

// How far one meeting may move each stat's share of the body, in percent either way:
// kWildSpreadFirstPct at an area's first sub-area and kWildSpreadStepPct less at each after, so a
// body homes in on its authored shape as the player goes deeper.
int wildBodySpreadPct(int sub);

// In percent: 0 at an area's first sub-area to kWildClimbLastPct at its last, in even steps.
int wildBodyClimbPct(int sub);

// One meeting's body for a ladder wild, after applyWildSubAreaRamp: the same size, distributed
// differently (wildBodySpreadPct). The endless zones' bodies are a random spend already.
void rollWildBody(CombatEnemy& e, int sub, uint32_t roll);

// A wild sits on its sub-area's rung and a boss on the one past it, so `rung` may reach
// kSubAreasPerArea, or go negative for an escort drawn below an area's first.
int ladderBandCentre(int areaIdx, int rung);

// The effective level inside the band around `centre` for a pet at `petLevel`.
int bandedLevel(int centre, int petLevel);

// From its band centre to its banded level, a stat point per level moved: drawn from `roll`, or
// even across the four when null, so an authored boss is the same wall every time.
void applyLevelBand(CombatEnemy& e, int petLevel, const uint32_t* roll);

// An authored fighter's own stat points: one for each level past the first area's, even across the
// four, so a fighter is worth the level it shows.
void payAuthoredLevels(CombatEnemy& e);

// --- The endless zones (content/areas/endless_zone.h) ---
// `depth` is the run's win streak.
//
// The pet's own level plus a logarithmic bonus. The walk's XP readout prices a win by it.
int endlessEnemyLevel(const EndlessZoneDef& z, int petLevel, int depth);

// Scales a top-tier wild to the pet and the depth: its level, its kit, and a random spread of the
// pet's SURPLUS over kEndlessParLevel plus a linear depth term. So a body is fair at the level the
// zones are framed at and a peer past it.
void applyEndlessScale(CombatEnemy& e, const EndlessZoneDef& z, int petLevel, int depth = 0,
                       uint32_t roll = 0);

// What a DIVE enemy knows at `depth`: two distinct ids off that depth's rung
// (deepweb_dive/area.h).
std::vector<const char*> deepWebMoveIds(int depth, uint32_t roll);

} // namespace mal
