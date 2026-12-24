#include "core/model/enemy_scaling.h"

#include <algorithm>
#include <cstring>

#include "tunables.h"
#include "core/content/areas/area_defs.h"
#include "core/content/areas/deepweb_dive/area.h"
#include "core/model/lcg.h"
#include "core/model/level_curves.h"

namespace mal {

namespace {
// Spend a budget of stat points across the same four stats a pet levels, in the same
// order and at the same per-point rates. Shared by the ladder's bands and
// both endless zones: they differ in how big the budget is and in nothing else, and two
// copies of this arithmetic would be two places for an enemy to stop answering to the
// player's own curves.
//
// A negative count takes points away (a band below its centre), never past the floor a
// stat needs to still be the same kind of fighter.
void spendStatBudget(CombatEnemy& e, const int (&points)[kLevelStatCount]) {
    e.powerMultPct += points[0] * kLevelPowerPctPerPoint;
    // Same rating per point as the pet's Defence, so an enemy never gets a wall the
    // player could not build.
    e.defense += points[1] >= 0 ? levelDefenseRating(points[1])
                                : -levelDefenseRating(-points[1]);
    e.speed += points[2] * kLevelSpeedPerPoint;
    e.maxHealth += points[3] * kDeepWebHealthPerLevel;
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
    const int sign = delta < 0 ? -1 : 1;
    const int n = delta * sign;
    int points[kLevelStatCount] = {0, 0, 0, 0};
    uint32_t r = roll ? *roll : 0;
    for (int i = 0; i < n; ++i) {
        int stat = i % kLevelStatCount;
        if (roll) {
            lcgAdvance(r);
            stat = static_cast<int>((r >> 16) % kLevelStatCount);
        }
        points[stat] += sign;
    }
    spendStatBudget(e, points);
}

void wildBodyPoints(const CombatEnemy& e, int (&out)[kLevelStatCount]) {
    out[statIndex(LevelStat::Power)] = (e.powerMultPct - 100) / kLevelPowerPctPerPoint;
    out[statIndex(LevelStat::Defense)] = e.defense / kLevelDefensePerPoint;
    out[statIndex(LevelStat::Speed)] = (e.speed - kWildBodyFrameSpeed) / kLevelSpeedPerPoint;
    out[statIndex(LevelStat::Health)] =
        (e.maxHealth - kWildBodyFrameHealth) / kWildBodyHealthPerPoint;
}

int wildBodySpreadPct(int sub) {
    sub = clampSub(sub);
    return kWildSpreadFirstPct - sub * kWildSpreadStepPct;
}

int wildBodyClimbPct(int sub) {
    sub = clampSub(sub);
    return kWildClimbLastPct * sub / (kSubAreasPerArea - 1);
}

namespace {
// The four stats a body is distributed across, in spendStatBudget's order. Each is a
// pointer into the enemy so one loop scales them all.
struct BodyStats {
    int* stat[kLevelStatCount];
    explicit BodyStats(CombatEnemy& e)
        : stat{&e.powerMultPct, &e.defense, &e.speed, &e.maxHealth} {}
};

// Never below 1: a stat the roll shrinks to nothing would turn a body into a different
// kind of fighter (no turns, no Health) rather than a different build of the same one.
int scaledStat(int base, int64_t num, int64_t den) {
    const int v = static_cast<int>((base * num + den / 2) / den);
    return v > 1 ? v : 1;
}
}  // namespace

void rollWildBody(CombatEnemy& e, int sub, uint32_t roll) {
    const int spread = wildBodySpreadPct(sub);
    BodyStats body(e);
    // Each stat's weight is rolled within the spread around 100, then the weights are
    // scaled back to an average of 100, so the roll changes how the body is distributed
    // and never how much of it there is. A stat at 0 (no authored DEF) has no share to
    // move and sits out, so the others average among themselves.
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
    if (total == 0) return;
    for (int i = 0; i < kLevelStatCount; ++i)
        if (weight[i] > 0) *body.stat[i] = scaledStat(*body.stat[i], weight[i] * shares, total);
}

void applyWildSubAreaRamp(CombatEnemy& e, int areaIdx, int sub) {
    if (areaIdx < 0) areaIdx = 0;
    sub = clampSub(sub);

    // the LEVEL + its stat half. Level is the rung's band centre (ladderBandCentre),
    // which applyLevelBand later moves toward the pet's. The STAT half: between areas it
    // rides the roster (tier-2 wilds carry far more Health); within one, every stat the
    // body has grows by wildBodyClimbPct, so the body keeps its shape and gets bigger.
    e.level = ladderBandCentre(areaIdx, sub);
    e.hasLevel = true;
    BodyStats body(e);
    const int climb = 100 + wildBodyClimbPct(sub);
    for (int* stat : body.stat)
        if (*stat > 0) *stat = scaledStat(*stat, climb, 100);

    // The moveset ladder: the first (moves-only) lever of the ramp, keyed by the
    // SUB-AREA index (the within-sector climb). The BETWEEN-sector step is already
    // carried by the tier roster in wildMalbeast() (tier-2 wilds have far more Health
    // + speed, so they soak longer and swing more often), so moves only need to make
    // each sub-area meaner than the last. Rungs are ordered by EFFECTIVE per-turn
    // damage, since the enemy rotates its kit and gets only a few turns before it
    // dies: so the average swing matters more than the strongest move. That last point
    // matters: fork_bomb's 26 is spread over a 2-turn windup (~13 eff/turn), so adding
    // it to a set of single-turn hitters LOWERS the average and makes the fight
    // EASIER. So the apex is the two hardest single-turn hitters (buffer_overflow 20 +
    // rootkit_strike 24); fork_bomb stays a boss/late-tier flavor move, not the wild
    // ceiling. quick_jab(6) < packet_storm(12) < buffer_overflow(20) < rootkit_strike
    // (24). Sub 0 keeps the roster baseline; each rung raises the average from there.
    static const std::vector<const char*> kLadder[kSubAreasPerArea] = {
        {},                                                          // sub 0: baseline
        {"quick_jab", "packet_storm"},                              // sub 1  avg  9
        {"quick_jab", "packet_storm", "buffer_overflow"},           // sub 2  avg 13
        {"packet_storm", "buffer_overflow"},                        // sub 3  avg 16
        {"buffer_overflow", "rootkit_strike"},                      // sub 4  avg 22 (apex)
    };
    if (sub > 0) e.moveIds = kLadder[sub];             // sub 0: keep the roster baseline

    // ...and this AREA's own pair, on top of whatever rung the ladder just set. The two
    // levers answer different questions and so compose rather than replace: the ladder is
    // HOW HARD this rung swings, the pair is WHERE the player is. Without it a wild has
    // only its tier's three moves, so a fight in the Bayou looks the same as one in the
    // Moors.
    //
    // Depth picks how much of the pair rides. The Attack comes from the first rung, so a
    // zone announces itself immediately; the Defend joins deeper, because a braced wild
    // makes a longer fight without making it harder, and the rung that has already
    // earned more Health and speed is the one that can afford to spend a turn holding.
    // One brace, never two: chooseMove is uniform, and the same reason kMaxBossTeaches
    // caps a boss at one applies to anything that takes turns.
    const AreaDef& a = area(areaIdx);
    if (a.wildAttackMoveId) e.moveIds.push_back(a.wildAttackMoveId);
    if (a.wildDefendMoveId && sub >= kWildAreaDefendSub)
        e.moveIds.push_back(a.wildDefendMoveId);

    // ...and the CREATURE's own, the third lever, riding every rung at every depth. The
    // ladder says how hard this rung swings and the area pair says where the player is;
    // without this the body itself says nothing, and two malbeasts sharing a tier are one
    // fight wearing two sprites. Appended for the same reason the pair is: it composes
    // with the rung rather than replacing it, so the depth ramp the ladder builds is
    // still there underneath.
    //
    // Signatures are authored small (content_moves.cpp) so adding one cannot reorder the
    // rungs: the ladder is sorted by EFFECTIVE per-turn damage, and a constant appended
    // to every rung alike moves them all the same way.
    if (e.signatureMoveId) e.moveIds.push_back(e.signatureMoveId);
}

std::vector<const char*> deepWebMoveIds(int depth, uint32_t roll) {
    if (depth < 0) depth = 0;
    // Past the gate the deep pool replaces the rung, so deep fights reliably field
    // boss moves.
    const bool deep = depth >= kDeepWebBossMoveDepth;
    int rung = 0;                                // the deepest rung this depth has opened
    while (rung + 1 < kDeepWebMoveRungTotal && depth >= kDeepWebMoveRungDepths[rung + 1])
        ++rung;
    const char* const* pool = deep ? kDeepWebMovesBoss : kDeepWebMoveRungs[rung];
    const int poolN = deep ? kDeepWebMovesBossCount : kDeepWebMoveRungCounts[rung];
    // Two distinct picks: enough that a dive enemy is not one move on repeat, few enough
    // that Combat::chooseMove's uniform pick still lets each one read. Drawn without
    // replacement so a "pair" is never the same move twice wearing two hats.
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
// How far past the foothold a run is. Inside it a zone is a flat parity fight, long enough
// to be worth entering. Subtracted before the curve, so past the foothold the curve starts
// at its beginning.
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
    if (depth < 0) depth = 0;
    // Depth is a logarithmic bonus "effective level" on top of the pet's own, so a fresh
    // run is a parity fight and pushing deeper gradually punches the pet up (wildWinXp pays
    // the difference) without the zone running away.
    //
    // The isWild challenge buff still applies in makeEnemyCombatant. The Bits payout is
    // keyed on diffPips and ignores this scale; see endlessBitsPct.
    e.level = endlessEnemyLevel(z, petLevel, depth);
    e.hasLevel = true;
    const int effLevel = e.level - z.curve.levelOffset;

    // A budget of points, spent at random: the same shape a pet's own growth takes (one
    // point per level into one of four stats, game_combat.cpp's addCombatXp), so a zone's
    // enemy is built the way the player was, instead of a second curve to reason about.
    // Rolled per point, so a shallow run throws real variety (a glass cannon, a wall, a
    // blur), and a deep one evens out as the count grows.
    //
    // The LEVEL half answers only the pet's surplus over the level the zones are framed at:
    // a peer is whatever the pet has that the frame does not. Spent against the whole
    // level, it is an endgame body with a full level of points on top for an arriving pet,
    // and a budget a maxed pet's stage growth has long outrun.
    const int surplus = effLevel > kEndlessParLevel ? effLevel - kEndlessParLevel : 0;
    // The DEPTH half is what makes the zone endless in the honest sense: effLevel's own
    // depth term flattens into a fair fight a good build wins forever, and this one does
    // not. It waits out the foothold too, inside which every fight is the same.
    const int budget = surplus * z.curve.budgetPct / 100 +
                       rampDepth(z, depth) / z.curve.depthsPerPoint;
    int points[kLevelStatCount] = {0, 0, 0, 0};
    for (int i = 0; i < budget; ++i) {
        lcgAdvance(roll);
        ++points[(roll >> 16) % kLevelStatCount];
    }
    // ...and what it fights WITH: the rung its kits are drawn at, plus the dive's own pair,
    // weighted by depth as an area weights its own (deepweb_dive/area.h): the Attack from
    // the first fight, the Defend once there is a rung's worth of depth. Appended rather
    // than folded into the rungs so the two survive kDeepWebBossMoveDepth, past which the
    // boss pool replaces the rung.
    const int kitDepth = std::max(depth, z.curve.kitDepth);
    e.moveIds = deepWebMoveIds(kitDepth, roll);
    e.moveIds.push_back(kDeepWebWildAttackMoveId);
    if (kitDepth >= kDeepWebWildDefendDepth) e.moveIds.push_back(kDeepWebWildDefendMoveId);
    // ...and the creature's signature, as on the ladder (applyWildSubAreaRamp): a wild met
    // only here is the only enemy that carries it, so this is where it can be learned.
    if (e.signatureMoveId) e.moveIds.push_back(e.signatureMoveId);

    spendStatBudget(e, points);
}

} // namespace mal
