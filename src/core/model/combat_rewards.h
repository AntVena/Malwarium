// combat_rewards.h: what a won fight pays, in XP and Bits.
#pragma once

#include <cstdint>

#include "core/content/areas/endless_zone.h"

namespace mal {

// Level-difference XP scaling: a wild win's flat base scaled by how the ENEMY's level
// compares to the PET's; kWildXpOverLevelPct% per level above it and the gentler
// kWildXpUnderLevelPct% per level below, clamped to [kWildXpDiffMinPct,
// kWildXpDiffMaxPct]. Rewards punching up more than it taxes farming a shallow sub-area,
// and never pays zero. Result is at least 1.
int wildWinXp(int baseXp, int enemyLevel, int petLevel);

// The depth ramp's Bits half. normalBitsReward is keyed to diffPips/stage-rank and cannot
// see the level bonus applyEndlessScale grants XP through, so a deep run would otherwise
// pay flat Bits forever. The same logarithmic curve as a percentage (100 = unchanged) the
// caller multiplies the rolled Bits by, clamped to the row's ceiling. `depth` clamps at 0.
int endlessBitsPct(const EndlessZoneDef& z, int depth);

// Combat Bits payout, keyed to the opponent's stage-rank R. A NORMAL opponent pays a random
// integer in [R, R²]; a BOSS rolls that range R times and sums, a gauntlet accruing one
// roll per round and paying the lump at the end. `rng` is caller-owned and advanced in place.
int normalBitsReward(int stageRank, uint32_t& rng);
int bossBitsReward(int stageRank, uint32_t& rng);

// What stands between a pet and the fragmentation a live fight costs it: the two Rig Shop
// tiers (how often, how much) and its Heat Sink mods, in percent.
struct FatigueGuard {
    int triggerTier = 0;
    int amountTier = 0;
    int cutPct = 0;
};
// The Fragmentation one fight adds, 0 when the roll misses or the guard takes all of it.
int battleFatigueFrag(const FatigueGuard& guard, uint32_t& rng);

} // namespace mal
