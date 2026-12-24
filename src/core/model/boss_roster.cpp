#include "core/model/boss_roster.h"

#include <utility>

#include "tunables.h"
#include "core/content/areas/area_defs.h"
#include "core/model/enemy_scaling.h"   // ladderBandCentre: the level a boss stands at

namespace mal {

namespace {
// One boss malbeast at a given DEPTH. Health climbs with the area's ladder depth
// (areaTier) + the sub index, so sub 1 opens easy and the signature sub 5 is the wall;
// moves thicken as the sub climbs.
//
// `sub` is the depth to build AT, which is not always the sub-area being fought: an escort
// round (SubBossRound::rung) is the same fight drawn a rung shallower, and expressing that
// as "run the whole formula at sub-1" is what keeps an escort automatically consistent with
// the boss it guards. There is no second stat curve to keep in step with this one.
// The depth spine every authored boss is drawn on: Health and speed as a function of the
// area's tier and the rung within it. Named rather than inlined because the GUARDIAN
// (guardianEnemy, below) stands off the ladder but is still this area's, and has to read
// off exactly this curve: a copy of the formula there would be the second stat block
// AREA_CONTENT_STANDARD.md keeps warning about.
struct BossSpine { int health; int speed; };

BossSpine bossSpine(int tier, int sub) {
    return {kSubBossHealthBase + tier * 8 + sub * kSubBossHealthStep,
            kSubBossSpeedBase + tier + (sub >= kSubAreasPerArea - 1 ? 2 : 0)};
}

// What a boss wears while its own sheet is not drawn yet (SubBossDef::sprite,
// AreaDef::areaBossSprite left nullptr).
constexpr const char* kUndrawnBossSprite = "SPR_PET_CACHEMUTT";

struct BossFace {
    const char* name;
    const char* sprite;
};

CombatEnemy subBossEnemy(const AreaDef& a, int tier, int sub, BossFace face,
                         const SubBossDef& teacher) {
    const BossSpine spine = bossSpine(tier, sub);
    const int health = spine.health;
    const int speed = spine.speed;
    std::vector<const char*> moves = {"quick_jab"};
    if (sub >= 2) moves.push_back("packet_storm");
    if (sub >= kSubAreasPerArea - 1) {
        moves.push_back("fork_bomb");
        // The signature (sub 4) boss introduces its area's THREAT rider, where the
        // player brings the matching counter-mod earned in that same area's own loot
        // table (AreaDef::modPoolIds). An escort drops to a shallower `sub` and so never
        // carries it: the rider is the wall's tell, not the doorway's.
        if (a.apexThreatMoveId) moves.push_back(a.apexThreatMoveId);
    }
    // ...and what this boss TEACHES, on top of the depth spine. This is the only reason
    // most of the move roster is reachable at all: a drop is drawn from the defeated
    // enemy's kit, so a move reaches a player exactly when some boss row names it. An
    // escort carries its boss's list too: it is that boss a rung shallower, and the
    // not-yet-owned drop filter stops the extra rounds from paying twice.
    for (const char* id : teacher.teaches)
        if (id) moves.push_back(id);
    CombatEnemy e{face.name, face.sprite ? face.sprite : kUndrawnBossSprite, tier + 1, health,
                  speed,
                  std::move(moves)};
    e.lockResist = kBossLockResist;
    e.level = ladderBandCentre(tier - 1, sub + 1);
    e.hasLevel = true;
    return e;
}
}  // namespace

BossGauntlet subAreaBoss(int areaIdx, int sub) {
    // The sub-area's boss, fought as the rounds its own row spells out, usually one, but
    // a row may author escorts (Castle Rapidscare's pawn ranks) and they run back-to-back
    // on the same carried-Health plumbing (startBossRound/finishBossRound) the area boss
    // already uses. Boss names are a content pool disjoint from the roster + the wild
    // malbeasts (namespace guard, tested), owned by each area's own AreaDef.
    areaIdx = clampArea(areaIdx);
    sub = clampSub(sub);
    const AreaDef& a = area(areaIdx);
    const SubBossDef& b = a.subBosses[sub];
    const int tier = areaTier(areaIdx);
    BossGauntlet g{b.name, tier + 1, {}};
    for (int r = 0; r < b.roundCount(); ++r) {
        const SubBossRound rd = b.round(r);
        // An escort's rung is a DELTA, so the depth it lands on may sit BELOW the area's
        // first sub-area, on purpose: a doorway boss (sub 0) has nowhere shallower to draw
        // from, and flooring at 0 would silently hand it an escort identical to itself. The
        // formula stays sound below zero (Health is base + tier*8 + depth*step, and the
        // move rungs are all `depth >= n` tests), so the floor only has to keep Health
        // positive: a full ladder-span below is as far as any escort can reach.
        int depth = sub + rd.rung;
        if (depth < -(kSubAreasPerArea - 1)) depth = -(kSubAreasPerArea - 1);
        if (depth >= kSubAreasPerArea) depth = kSubAreasPerArea - 1;
        g.rounds.push_back(
            subBossEnemy(a, tier, depth, {rd.name, rd.sprite ? rd.sprite : b.sprite}, b));
    }
    return g;
}

BossGauntlet areaBoss(int areaIdx) {
    // Five rounds back-to-back. Health carries across them (no heal), so this is the real
    // finale. The first four are the area's sub-area bosses; the fifth is the AREA BOSS
    // itself, on the signature rung's stats and kit plus its own move, drawn on its own
    // Daemon-wide sheet.
    //
    // Each sub-area contributes its boss (that banner, at its own rung) without the
    // escorts. So the finale stays exactly five rounds however many escorts a sub-area
    // grows: composing whole sub-gauntlets would balloon the area boss every time one rung
    // gained a round, a cost nobody authoring that rung intends. It is also why this
    // builds the enemy directly instead of picking a round out of subAreaBoss: a round is
    // named for the shape it takes IN ITS OWN fight (THE BACK RANK), and the finale is
    // announcing the boss (THE EIGHT PWNS).
    areaIdx = clampArea(areaIdx);
    const AreaDef& a = area(areaIdx);
    const int tier = areaTier(areaIdx);
    BossGauntlet g{a.areaBossName, tier + 1, {}};
    for (int s = 0; s < kSubAreasPerArea; ++s) {
        const bool finale = (s == kSubAreasPerArea - 1);
        const SubBossDef& b = a.subBosses[s];
        g.rounds.push_back(subBossEnemy(a, tier, s,
                                        finale ? BossFace{a.areaBossName, a.areaBossSprite}
                                               : BossFace{b.name, b.sprite},
                                        b));
    }
    // The area boss's own move rides only on the last round, so it rewards clearing all five
    // stages: that sub-boss's own fight never carries it (a drop is rolled per round, off the
    // round's own kit, so where the move sits IS what it costs to learn).
    if (a.areaBossMoveId) g.rounds.back().moveIds.push_back(a.areaBossMoveId);
    return g;
}

CombatEnemy guardianEnemy(int areaIdx, int sub) {
    // The area's guardian, as a fight. It is drawn on the same spine as every boss, at
    // the rung the pet is on, and then stepped up by the shared kGuardian* margin, so
    // it is always a step above the stretch it was met in.
    //
    // `sub`, and not the area's deepest rung: a guardian is met on the WALK and the
    // walk can be armed anywhere, so pinning it to the gauntlet's last stage would put
    // a wall in front of a pet on its first sub-area that it cannot have built for yet,
    // and losing here ends the run, the same as any wild. Meeting the pet where it
    // stands is also the truer reading of what the thing is: it watches this stretch,
    // and it is above whatever the stretch is fielding.
    //
    // Two deliberate omissions. It does NOT carry the area's apexThreatMoveId: that
    // rider is the signature boss's tell and the only way to earn it, and a second
    // carrier would quietly hand it out on the walk. It does not set isWild, so the
    // wild challenge buff never applies.
    //
    // Its "stronger mods" are the stat leans, because an enemy fields leans rather than a
    // mod rack (CombatEnemy has no loadout): powerMultPct and defense are the same
    // two numbers a mod would have moved, applied directly.
    areaIdx = clampArea(areaIdx);
    sub = clampSub(sub);
    const AreaDef& a = area(areaIdx);
    const int tier = areaTier(areaIdx);
    const BossSpine spine = bossSpine(tier, sub);

    // NO FRAME: a guardian is drawn as the flock it is (FX_SWARM, core/render/swarm.h),
    // which costs no art. isSwarm is what tells the stage that
    // this empty seat is a creature and not a fighter whose art is missing.
    CombatEnemy e{a.guardian.name,
                  nullptr,
                  tier + 1,
                  spine.health * (100 + kGuardianHealthBonusPct) / 100,
                  spine.speed + kGuardianSpeedBonus,
                  {"quick_jab", "packet_storm", "fork_bomb"}};
    // ...and what beating it TEACHES, which is the only place these moves are carried
    // (content_moves.cpp's guardian pool).
    for (const char* id : a.guardian.teaches)
        if (id) e.moveIds.push_back(id);
    e.powerMultPct = kGuardianPowerMultPct;
    e.defense = kGuardianDefense;
    e.isSwarm = true;
    e.level = ladderBandCentre(areaIdx, sub + 1);
    e.hasLevel = true;
    return e;
}

} // namespace mal
