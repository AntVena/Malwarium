// weighted_pick.h: the one weighted draw. Every pool that hands something out by weight
// (a cache's payout, a walk's find, an area's mods) names its rows and their weights, and
// this walks them.
#pragma once

#include <cstdint>

#include "core/model/lcg.h"

namespace mal {

// The index drawn out of `count` rows, each as likely as `weightOf(i)` against the total,
// or -1 when no row weighs anything. A row weighing 0 or less is never drawn. Advances
// `rng` once for a draw and leaves it alone when there is nothing to draw.
template <typename WeightOf>
int weightedPick(uint32_t& rng, int count, WeightOf weightOf) {
    int total = 0;
    for (int i = 0; i < count; ++i) {
        const int w = weightOf(i);
        if (w > 0) total += w;
    }
    if (total <= 0) return -1;
    lcgAdvance(rng);
    int roll = static_cast<int>((rng >> 16) % static_cast<uint32_t>(total));
    for (int i = 0; i < count; ++i) {
        const int w = weightOf(i);
        if (w <= 0) continue;
        if (roll < w) return i;
        roll -= w;
    }
    return -1;
}

}  // namespace mal
