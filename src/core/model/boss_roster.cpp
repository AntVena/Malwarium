#include "core/model/boss_roster.h"

#include <cstddef>

#include "tunables.h"
#include "core/content/areas/area_defs.h"
#include "core/model/enemy_scaling.h"   // ladderBandCentre, payAuthoredLevels

namespace mal {

namespace {

// Health and speed at a depth, before its level is paid: the one curve every authored fight is drawn
// on, the guardian's included.
struct BossSpine {
    int health;
    int speed;
};

BossSpine bossSpine(int tier, int sub) {
    return {kSubBossHealthBase + tier * 8 + sub * kSubBossHealthStep,
            kSubBossSpeedBase + tier + (sub >= kSubAreasPerArea - 1 ? 2 : 0)};
}

// What a boss wears while its own sheet is not drawn yet.
constexpr const char* kUndrawnBossSprite = "SPR_PET_CACHEMUTT";

struct BossFace {
    const char* name;
    const char* sprite;
};

using MoveIds = std::vector<const char*>;

template <size_t N>
void addTeaches(MoveIds& kit, const char* const (&teaches)[N]) {
    for (const char* id : teaches)
        if (id) kit.push_back(id);
}

// A drop comes from the kit of what was beaten, so what a boss carries is what it can teach.
MoveIds bossKit(const AreaDef& a, int sub, const SubBossDef& boss) {
    MoveIds kit = {"quick_jab"};
    if (sub >= 2) kit.push_back("packet_storm");
    if (sub >= kSubAreasPerArea - 1) {
        kit.push_back("fork_bomb");
        if (a.apexThreatMoveId) kit.push_back(a.apexThreatMoveId);
    }
    addTeaches(kit, boss.teaches);
    return kit;
}

// One boss at a depth. `sub` is the depth to build at: an escort's is a rung shallower than the
// sub-area it is met in, and may be below zero.
CombatEnemy bossAt(const AreaDef& a, int tier, int sub, BossFace face, const SubBossDef& boss) {
    const BossSpine spine = bossSpine(tier, sub);
    CombatEnemy e{face.name, face.sprite ? face.sprite : kUndrawnBossSprite, tier + 1,
                  spine.health, spine.speed, bossKit(a, sub, boss)};
    e.lockResist = kBossLockResist;
    e.level = ladderBandCentre(tier - 1, sub + 1);
    payAuthoredLevels(e);
    return e;
}

}  // namespace

BossGauntlet subAreaBoss(int areaIdx, int sub) {
    areaIdx = clampArea(areaIdx);
    sub = clampSub(sub);
    const AreaDef& a = area(areaIdx);
    const SubBossDef& b = a.subBosses[sub];
    const int tier = areaTier(areaIdx);
    BossGauntlet g{b.name, tier + 1, {}};
    for (int r = 0; r < b.roundCount(); ++r) {
        const SubBossRound round = b.round(r);
        const BossFace face{round.name, round.sprite ? round.sprite : b.sprite};
        g.rounds.push_back(bossAt(a, tier, sub + round.rung, face, b));
    }
    return g;
}

BossGauntlet areaBoss(int areaIdx) {
    areaIdx = clampArea(areaIdx);
    const AreaDef& a = area(areaIdx);
    const int tier = areaTier(areaIdx);
    BossGauntlet g{a.areaBossName, tier + 1, {}};
    for (int s = 0; s < kSubAreasPerArea; ++s) {
        const bool finale = s == kSubAreasPerArea - 1;
        const SubBossDef& b = a.subBosses[s];
        const BossFace face = finale ? BossFace{a.areaBossName, a.areaBossSprite}
                                     : BossFace{b.name, b.sprite};
        g.rounds.push_back(bossAt(a, tier, s, face, b));
    }
    if (a.areaBossMoveId) g.rounds.back().moveIds.push_back(a.areaBossMoveId);
    return g;
}

CombatEnemy guardianEnemy(int areaIdx, int sub) {
    areaIdx = clampArea(areaIdx);
    sub = clampSub(sub);
    const AreaDef& a = area(areaIdx);
    const int tier = areaTier(areaIdx);
    const BossSpine spine = bossSpine(tier, sub);

    CombatEnemy e{a.guardian.name,
                  nullptr,   // drawn as a flock (isSwarm), so it has no sheet
                  tier + 1,
                  spine.health * (100 + kGuardianHealthBonusPct) / 100,
                  spine.speed + kGuardianSpeedBonus,
                  {"quick_jab", "packet_storm", "fork_bomb"}};
    addTeaches(e.moveIds, a.guardian.teaches);
    e.powerMultPct = kGuardianPowerMultPct;
    e.defense = kGuardianDefense;
    e.isSwarm = true;
    e.level = ladderBandCentre(areaIdx, sub + 1);
    payAuthoredLevels(e);
    return e;
}

} // namespace mal
