#include "core/model/enemy_scaling.h"

#include <algorithm>
#include <cstdlib>
#include <cstring>

#include "tunables.h"
#include "core/content/areas/area_defs.h"
#include "core/content/areas/deepweb_dive/area.h"
#include "core/model/lcg.h"
#include "core/model/level_curves.h"
#include "core/model/price_curve.h"

namespace mal {

namespace {

// Hands out `n` points of `step` each across the four stats: drawn from `roll`, or evenly when
// it is null.
void dealPoints(int (&points)[kLevelStatCount], int n, int step, uint32_t* roll) {
    for (int i = 0; i < n; ++i) {
        int stat = i % kLevelStatCount;
        if (roll) {
            lcgAdvance(*roll);
            stat = static_cast<int>((*roll >> 16) % kLevelStatCount);
        }
        points[stat] += step;
    }
}

// Spends `points` (by statIndex) at the pet's own rate per point, but for Health, which is
// priced for an enemy (kDeepWebHealthPerLevel). A negative count takes points away.
void spendStatBudget(CombatEnemy& e, const int (&points)[kLevelStatCount]) {
    e.powerMultPct += points[statIndex(LevelStat::Power)] * kLevelPowerPctPerPoint;
    const int defense = points[statIndex(LevelStat::Defense)];
    e.defense += defense >= 0 ? levelDefenseRating(defense) : -levelDefenseRating(-defense);
    e.speed += points[statIndex(LevelStat::Speed)] * kLevelSpeedPerPoint;
    e.maxHealth += points[statIndex(LevelStat::Health)] * kDeepWebHealthPerLevel;
    if (e.powerMultPct < 1) e.powerMultPct = 1;
    if (e.defense < 0) e.defense = 0;
    if (e.speed < 1) e.speed = 1;
    if (e.maxHealth < 1) e.maxHealth = 1;
}
}  // namespace

int ladderBandCentre(int areaIdx, int rung) {
    const int c = areaIdx * kBandLevelsPerArea + rung * kBandLevelsPerArea / kSubAreasPerArea;
    return c > 0 ? c : 0;
}

int bandedLevel(int centre, int petLevel) {
    int shift = (petLevel - centre) * kBandTrackPct / 100;
    if (shift > kBandHalfWidth) shift = kBandHalfWidth;
    if (shift < -kBandHalfWidth) shift = -kBandHalfWidth;
    const int level = centre + shift;
    return level > 0 ? level : 0;
}

void applyLevelBand(CombatEnemy& e, int petLevel, const uint32_t* roll) {
    const int level = bandedLevel(e.level, petLevel);
    const int delta = level - e.level;
    e.level = level;
    e.hasLevel = true;
    int points[kLevelStatCount] = {0, 0, 0, 0};
    uint32_t draw = roll ? *roll : 0;
    dealPoints(points, std::abs(delta), delta < 0 ? -1 : 1, roll ? &draw : nullptr);
    spendStatBudget(e, points);
}

void payAuthoredLevels(CombatEnemy& e) {
    int points[kLevelStatCount] = {0, 0, 0, 0};
    dealPoints(points, std::max(0, e.level - kBandLevelsPerArea), 1, nullptr);
    spendStatBudget(e, points);
}

int wildBodySpreadPct(int sub) {
    return kWildSpreadFirstPct - sub * kWildSpreadStepPct;
}

int wildBodyClimbPct(int sub) {
    return kWildClimbLastPct * sub / (kSubAreasPerArea - 1);
}

namespace {
// The four stats a body is distributed across.
struct BodyStats {
    int* stat[kLevelStatCount];
    explicit BodyStats(CombatEnemy& e)
        : stat{&e.powerMultPct, &e.defense, &e.speed, &e.maxHealth} {}
};

// Never below 1: a body with no turns or no Health is a different kind of fighter.
int scaledStat(int base, int64_t num, int64_t den) {
    const int v = static_cast<int>((base * num + den / 2) / den);
    return v > 1 ? v : 1;
}
}  // namespace

void rollWildBody(CombatEnemy& e, int sub, uint32_t roll) {
    const int spread = wildBodySpreadPct(sub);
    BodyStats body(e);
    // Weights around 100, scaled back to average 100, so the body is reshaped and never
    // resized. A stat at 0 has no share to move and sits out.
    int64_t weight[kLevelStatCount] = {};
    int64_t total = 0;
    int shares = 0;
    for (int i = 0; i < kLevelStatCount; ++i) {
        if (*body.stat[i] <= 0) continue;
        lcgAdvance(roll);
        weight[i] = 100 - spread +
                    static_cast<int64_t>((roll >> 16) % static_cast<uint32_t>(2 * spread + 1));
        total += weight[i];
        ++shares;
    }
    for (int i = 0; i < kLevelStatCount; ++i)
        if (weight[i] > 0) *body.stat[i] = scaledStat(*body.stat[i], weight[i] * shares, total);
}

void applyWildSubAreaRamp(CombatEnemy& e, int areaIdx, int sub) {
    e.level = ladderBandCentre(areaIdx, sub);
    BodyStats body(e);
    const int climb = 100 + wildBodyClimbPct(sub);
    for (int* stat : body.stat)
        if (*stat > 0) *stat = scaledStat(*stat, climb, 100);
    payAuthoredLevels(e);
    constexpr int kLastArea = sizeof(kWildAreaBodyPct) / sizeof(kWildAreaBodyPct[0]) - 1;
    const int size = kWildAreaBodyPct[std::clamp(areaIdx, 0, kLastArea)];
    e.maxHealth = scaledStat(e.maxHealth, size, 100);
    e.powerMultPct = scaledStat(e.powerMultPct, size, 100);

    // How hard each rung swings, by the average move: an enemy rotates its kit. A move that
    // winds up lowers that average, so fork_bomb is a boss's and not on the ladder.
    static const std::vector<const char*> kLadder[kSubAreasPerArea] = {
        {},   // the roster's own kit
        {"quick_jab", "packet_storm"},
        {"quick_jab", "packet_storm", "buffer_overflow"},
        {"packet_storm", "buffer_overflow"},
        {"buffer_overflow", "rootkit_strike"},
    };
    if (sub > 0) e.moveIds = kLadder[sub];

    // Then the area's own pair, so a fight says where the player is. The Defend waits: a braced
    // wild makes a longer fight without making it harder.
    const AreaDef& a = area(areaIdx);
    if (a.wildAttackMoveId) e.moveIds.push_back(a.wildAttackMoveId);
    if (a.wildDefendMoveId && sub >= kWildAreaDefendSub)
        e.moveIds.push_back(a.wildDefendMoveId);

    // And the creature's own.
    if (e.signatureMoveId) e.moveIds.push_back(e.signatureMoveId);
}

std::vector<const char*> deepWebMoveIds(int depth, uint32_t roll) {
    const bool deep = depth >= kDeepWebBossMoveDepth;
    int rung = 0;                                // the deepest rung this depth has opened
    while (rung + 1 < kDeepWebMoveRungTotal && depth >= kDeepWebMoveRungDepths[rung + 1])
        ++rung;
    const char* const* pool = deep ? kDeepWebMovesBoss : kDeepWebMoveRungs[rung];
    const int poolN = deep ? kDeepWebMovesBossCount : kDeepWebMoveRungCounts[rung];
    std::vector<const char*> out;
    for (int i = 0; i < 2 && static_cast<int>(out.size()) < poolN; ++i) {
        for (int tries = 0; tries < poolN; ++tries) {
            lcgAdvance(roll);
            const char* pick = pool[(roll >> 16) % static_cast<uint32_t>(poolN)];
            bool dup = false;
            for (const char* got : out)
                if (std::strcmp(got, pick) == 0) { dup = true; break; }
            if (!dup) { out.push_back(pick); break; }
        }
    }
    return out;
}

namespace {
// How far past the foothold a run is. Inside it every fight is the same.
int rampDepth(const EndlessZoneDef& z, int depth) {
    return depth > z.curve.foothold ? depth - z.curve.foothold : 0;
}
}  // namespace

int endlessEnemyLevel(const EndlessZoneDef& z, int petLevel, int depth) {
    return petLevel + z.curve.levelOffset +
           z.curve.levelPerLog2 * floorLog2(rampDepth(z, depth) + 1);
}

void applyEndlessScale(CombatEnemy& e, const EndlessZoneDef& z, int petLevel, int depth,
                       uint32_t roll) {
    if (petLevel < 0) petLevel = 0;
    // The Bits payout ignores this scale (endlessBitsPct).
    e.level = endlessEnemyLevel(z, petLevel, depth);
    e.hasLevel = true;
    const int effLevel = e.level - z.curve.levelOffset;

    // The pet's surplus over the level the zones are framed at. Spent on its whole level, the
    // points would land on top of a body already built for the endgame.
    const int surplus = effLevel > kEndlessParLevel ? effLevel - kEndlessParLevel : 0;
    // Depth's own term never flattens, so no build wins here for ever.
    const int budget = surplus * z.curve.budgetPct / 100 +
                       rampDepth(z, depth) / z.curve.depthsPerPoint;
    int points[kLevelStatCount] = {0, 0, 0, 0};
    dealPoints(points, budget, 1, &roll);
    e.moveIds = deepWebMoveIds(std::max(depth, z.curve.kitDepth), roll);
    e.moveIds.push_back(z.wildAttackMoveId);
    if (depth >= z.wildDefendDepth) e.moveIds.push_back(z.wildDefendMoveId);
    // A wild met only here teaches its signature only here.
    if (e.signatureMoveId) e.moveIds.push_back(e.signatureMoveId);

    spendStatBudget(e, points);
}

} // namespace mal
