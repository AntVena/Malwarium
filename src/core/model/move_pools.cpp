#include "core/model/move_pools.h"

#include <cstring>

#include "core/content/areas/area_defs.h"
#include "core/content/areas/deepweb_dive/area.h"
#include "core/content/areas/endless_zone.h"
#include "core/model/boss_roster.h"
#include "core/model/enemy_scaling.h"
#include "core/model/wild_roster.h"
#include "core/model/combat_enemy.h"

namespace mal {

// Built from the enemy builders, so a kit that changes shape (a rung of the wild ladder, an
// escort round, a guardian's list) changes what its zone is advertised as teaching in the
// same edit. A parallel table would be the one thing this must never be: a promise the drop
// roll does not keep.

namespace {
void poolAdd(std::vector<const char*>& out, const char* id) {
    if (!id) return;
    for (const char* c : out)
        if (std::strcmp(c, id) == 0) return;
    out.push_back(id);
}
void poolAdd(std::vector<const char*>& out, const std::vector<const char*>& ids) {
    for (const char* id : ids) poolAdd(out, id);
}
void poolAdd(std::vector<const char*>& out, const char* const* ids, int n) {
    for (int i = 0; i < n; ++i) poolAdd(out, ids[i]);
}
void poolAdd(std::vector<const char*>& out, const BossGauntlet& g) {
    for (const CombatEnemy& e : g.rounds) poolAdd(out, e.moveIds);
}

std::vector<const char*> buildSubAreaMovePool(int areaIdx, int sub) {
    std::vector<const char*> out;
    // The WILDS, both of the area's pair: which of the two a walk rolls is a coin the
    // player does not call, so a rung teaches the union of them.
    for (uint32_t variant = 0; variant < kWildMalbeastVariants; ++variant) {
        CombatEnemy e = wildMalbeastIn(areaIdx, variant);
        applyWildSubAreaRamp(e, areaIdx, sub);        // the rung, the area pair, the signature
        poolAdd(out, e.moveIds);
    }
    poolAdd(out, subAreaBoss(areaIdx, sub));          // ...the boss and any escorts with it
    poolAdd(out, guardianEnemy(areaIdx, sub).moveIds);  // ...and what watches the walk
    return out;
}

std::vector<const char*> buildAreaGauntletMovePool(int areaIdx) {
    std::vector<const char*> out;
    poolAdd(out, areaBoss(areaIdx));
    return out;
}

std::vector<const char*> buildAreaMovePool(int areaIdx) {
    std::vector<const char*> out;
    for (int sub = 0; sub < kSubAreasPerArea; ++sub)
        poolAdd(out, subAreaMovePool(areaIdx, sub));
    poolAdd(out, areaGauntletMovePool(areaIdx));
    return out;
}

std::vector<const char*> buildEndlessMovePool(const EndlessZoneDef& z) {
    // Every rung a run can still climb through from where the zone's kits start, the deep
    // pool, and the dive's own pair, which every endless zone's enemies carry.
    std::vector<const char*> out;
    if (z.curve.kitDepth < kDeepWebBossMoveDepth)
        for (int rung = 0; rung < kDeepWebMoveRungTotal; ++rung)
            poolAdd(out, kDeepWebMoveRungs[rung], kDeepWebMoveRungCounts[rung]);
    poolAdd(out, kDeepWebMovesBoss, kDeepWebMovesBossCount);
    poolAdd(out, kDeepWebWildAttackMoveId);
    poolAdd(out, kDeepWebWildDefendMoveId);
    // ...and the signatures: its roster wilds' own, and the strays its nameless ones carry.
    for (int i = 0; i < z.wildCount; ++i)
        poolAdd(out, endlessWild(z, 0, static_cast<uint32_t>(i)).signatureMoveId);
    poolAdd(out, z.strayIds, z.strayCount);
    return out;
}

// One table per zone shape, filled on first ask and kept. `built` rather than an empty
// test because a pool may legitimately BE empty (an area whose every kit is the shared
// spine), and rebuilding that one every repaint is the case this cache exists for.
struct MovePoolCache {
    std::vector<const char*> ids;
    bool built = false;
};
MovePoolCache kSubPools[kAreaCount][kSubAreasPerArea];
MovePoolCache kGauntletPools[kAreaCount];
MovePoolCache kAreaPools[kAreaCount];
MovePoolCache kEndlessPools[kEndlessZoneCount];

template <typename Build>
const std::vector<const char*>& poolOf(MovePoolCache& c, Build build) {
    if (!c.built) {
        c.ids = build();
        c.built = true;
    }
    return c.ids;
}
}  // namespace

const std::vector<const char*>& subAreaMovePool(int areaIdx, int sub) {
    areaIdx = clampArea(areaIdx);
    sub = clampSub(sub);
    return poolOf(kSubPools[areaIdx][sub],
                  [&] { return buildSubAreaMovePool(areaIdx, sub); });
}

const std::vector<const char*>& areaGauntletMovePool(int areaIdx) {
    areaIdx = clampArea(areaIdx);
    return poolOf(kGauntletPools[areaIdx],
                  [&] { return buildAreaGauntletMovePool(areaIdx); });
}

const std::vector<const char*>& areaMovePool(int areaIdx) {
    areaIdx = clampArea(areaIdx);
    return poolOf(kAreaPools[areaIdx], [&] { return buildAreaMovePool(areaIdx); });
}

const std::vector<const char*>& endlessMovePool(int zone) {
    if (zone < 0 || zone >= kEndlessZoneCount) zone = 0;
    return poolOf(kEndlessPools[zone],
                  [&] { return buildEndlessMovePool(*kEndlessZones[zone]); });
}

} // namespace mal
