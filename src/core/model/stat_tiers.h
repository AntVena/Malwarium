// stat_tiers.h: the investment LADDER. Every combat stat unlocks three tiers at the same three
// point counts (kStatTier1Points and on). One table, so the fight (combat_factory.cpp) and STAT's
// TIERS page cannot disagree about what a rung is.
//
// Adding a tier: a row here, its magnitude in tunables.h, the Combatant field it sets, and the
// place in the fight that reads it. The page draws whatever is here.
#pragma once

#include "core/content/defs.h"          // LevelStat
#include "core/content/effect_text.h"   // EffectText: the rendered row prose
#include "tunables.h"

namespace mal {

// `effect` is a TEMPLATE over this row's two magnitudes, `{mag}` and `{mag2}` (effect_text.h).
struct StatTierDef {
    const char* name;    // the rung's own short name, as the STAT page lists it
    int points;          // the point count that unlocks it
    int mag;             // {mag}: 0 when the row's prose names no number
    int mag2;            // {mag2}
    const char* effect;  // what it does, in one sentence
};

const StatTierDef& statTier(LevelStat stat, int tier);

// The same on every stat.
int statTierPoints(int tier);

// 0..kStatTierCount. The one rule for whether a tier is live.
int statTiersReached(int points);

// 0 past the last rung.
int statTierPointsToNext(int points);

EffectText statTierText(LevelStat stat, int tier);

}  // namespace mal
