#include "core/model/combat_rewards.h"

#include <algorithm>

#include "tunables.h"
#include "core/model/lcg.h"
#include "core/model/price_curve.h"

namespace mal {

int wildWinXp(int baseXp, int enemyLevel, int petLevel) {
    const int diff = enemyLevel - petLevel;              // >0 = punching up
    // The two directions carry their own rate (tunables.h): a level of punching up is
    // worth more than a level of farming shallow costs, so the same pet reads the ladder
    // as "go deeper" rather than "the rung you cleared is worthless now".
    const int rate = diff >= 0 ? kWildXpOverLevelPct : kWildXpUnderLevelPct;
    int pct = 100 + diff * rate;
    if (pct < kWildXpDiffMinPct) pct = kWildXpDiffMinPct; // floor (never zero)
    if (pct > kWildXpDiffMaxPct) pct = kWildXpDiffMaxPct; // ceiling (cap the bonus)
    int xp = baseXp * pct / 100;
    return xp < 1 ? 1 : xp;                              // always at least a trickle
}

int endlessBitsPct(const EndlessZoneDef& z, int depth) {
    if (depth < 0) depth = 0;
    const int pct = 100 + floorLog2(depth + 1) * z.pay.bitsPctPerLog2;
    return pct > z.pay.bitsMaxPct ? z.pay.bitsMaxPct : pct;
}

// Bits payout. randInt(R, R²): one uniform draw in the inclusive range.
int normalBitsReward(int stageRank, uint32_t& rng) {
    const int R = stageRank < 1 ? 1 : stageRank;
    const int lo = R, hi = R * R;                 // Process 2..4, Script 3..9, ...
    const int span = hi - lo + 1;                 // ≥1 (hi≥lo since R≥1)
    lcgAdvance(rng);
    return lo + static_cast<int>((rng >> 16) % static_cast<uint32_t>(span));
}

// A boss rolls the normal range R times and sums (Process boss 4..8, Script boss
// 9..27, Daemon boss 16..64). A gauntlet calls this once per round and banks the
// lump for the end (game orchestration).
int bossBitsReward(int stageRank, uint32_t& rng) {
    const int R = stageRank < 1 ? 1 : stageRank;
    int total = 0;
    for (int i = 0; i < R; ++i) total += normalBitsReward(R, rng);
    return total;
}

int battleFatigueFrag(const FatigueGuard& guard, uint32_t& rng) {
    const int chance = guard.triggerTier == 0 ? kBattleFatigueChancePct
                                              : kFragTriggerReducedPct[guard.triggerTier - 1];
    if (!rollsPct(rng, chance)) return 0;
    // The tier shaves the top of the range, never below the minimum.
    const int most = std::max(kBattleFatigueFragMax - guard.amountTier, kBattleFatigueFragMin);
    const uint32_t span = static_cast<uint32_t>(most - kBattleFatigueFragMin + 1);
    const int frag = kBattleFatigueFragMin + static_cast<int>((lcgAdvance(rng) >> 16) % span);
    return frag * (100 - std::min(guard.cutPct, 100)) / 100;
}

} // namespace mal
