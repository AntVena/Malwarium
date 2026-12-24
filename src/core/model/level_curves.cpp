#include "core/model/level_curves.h"

#include <cstdint>

#include "tunables.h"

namespace mal {

// The accelerating pair. Counted in whole points, one multiply per band, so neither
// rounds a band away.
int levelPowerPct(int points) {
    if (points <= 0) return 0;
    const int base = points < kLevelPowerSpecPoints ? points : kLevelPowerSpecPoints;
    const int spec = points - base;
    return base * kLevelPowerPctPerPoint + spec * kLevelPowerPctPerSpecPoint;
}

int levelHealthPct(int points) {
    if (points <= 0) return 0;
    const int base = points < kLevelHealthSpecPoints ? points : kLevelHealthSpecPoints;
    const int spec = points - base;
    return base * kLevelHealthPctPerPoint + spec * kLevelHealthPctPerSpecPoint;
}

int levelDefensePierceResistPct(int points) {
    return points >= kLevelDefensePierceResistPoints ? kLevelDefensePierceResistPct : 0;
}

int levelDefenseBraceRetainPct(int points) {
    return points >= kLevelDefenseBraceRetainPoints ? kLevelDefenseBraceRetainPct : 0;
}

int levelDefenseBackscatterPct(int points) {
    return points >= kLevelDefenseBackscatterPoints ? kLevelDefenseBackscatterPct : 0;
}

// The rest of the ladder, all cut to the same pattern: one threshold, one magnitude, a
// total function of the point count and 0 below the rung. Written out one per tier rather
// than folded into a table lookup because each names the tunable it pays in, and a table
// of (threshold, magnitude) pairs would hide exactly the thing a reader came here for.
int levelPowerPiercePct(int points) {
    return points >= kStatTier2Points ? kLevelPowerPiercePct : 0;
}

int levelPowerGuardSmashPct(int points) {
    return points >= kStatTier3Points ? kLevelPowerGuardSmashPct : 0;
}

int levelHealthScrubPct(int points) {
    return points >= kStatTier3Points ? kLevelHealthScrubPct : 0;
}

int levelHealthOwnDamagePct(int points) {
    return points >= kStatTier2Points ? kLevelHealthOwnDamagePct : 0;
}

int levelSpeedFirstStrikeMult(int points) {
    return points >= kStatTier1Points ? kLevelSpeedFirstStrikeMult : 1;
}

int levelSpeedAdrenalinePerStep(int points) {
    return points >= kStatTier3Points ? kLevelSpeedAdrenalinePerStep : 0;
}

// Speed T2, as the extra initiative it actually hands over. The rung is earned at
// kStatTier2Points but only PAYS while this fighter's Speed points trail the opponent's:
// strictly, so two pets with identical investment get no catch-up.
//
// CLAMPED AT PARITY, which is the whole difference between a catch-up rung and a broken
// stat. At the raw doubled rate a pet with 16 points out-runs one with 20, and investing
// more in Speed would make a pet slower against that rival. So the bonus stops the moment
// the two are level: the rung is worth up to double, and never worth passing them.
// Against an opponent far ahead it still falls short (16 points close to 32, not to 100),
// so committing to Speed is not made pointless by the rung that exists to forgive not
// committing to it.
int levelSpeedUnderdogBonus(int points, int enemyPoints) {
    if (points < kStatTier2Points || points >= enemyPoints) return 0;
    const int doubled = points * (kLevelSpeedUnderdogPerPoint - kLevelSpeedPerPoint);
    const int toParity = (enemyPoints - points) * kLevelSpeedPerPoint;
    return doubled < toParity ? doubled : toParity;
}

int levelDefenseRating(int points) {
    return points > 0 ? points * kLevelDefensePerPoint : 0;
}

// The curve and why it is this one are on the declaration (level_curves.h). Rounded to the
// nearest point rather than truncated: the hits here are small, and truncating a curve
// whose ratings are rarely exact percentages would quietly add a point of cut to most of
// them. 64-bit in the middle because neither side is bounded: a deep wall and a big hit
// multiply.
int defendedDamage(int dmg, int defense) {
    if (dmg <= 0) return dmg;
    const int64_t d = dmg;
    const int64_t neg = defense < 0 ? -int64_t{defense} : 0;
    const int64_t num = defense >= 0 ? d * 100 : d * (100 + 2 * neg);
    const int64_t den = defense >= 0 ? 100 + int64_t{defense} : 100 + neg;
    return static_cast<int>((2 * num + den) / (2 * den));
}

// Rounded to the nearest whole percent, away from zero on a half, so a rating that is
// visibly there never reads as a 0% cut.
int defenseCutPct(int defense) {
    const int64_t d = defense;
    const int64_t den = defense >= 0 ? 100 + d : 100 - d;
    const int64_t num = 100 * d;
    return static_cast<int>(num >= 0 ? (2 * num + den) / (2 * den)
                                     : -((-2 * num + den) / (2 * den)));
}

// The exchange and why it is this one are on the declaration (level_curves.h).
int capOverflowHealth(int overflowPct, int perPointPct, int body) {
    if (overflowPct <= 0 || perPointPct <= 0 || body <= 0) return 0;
    return overflowPct * body * kLevelHealthPctPerPoint / (100 * perPointPct);
}

} // namespace mal
