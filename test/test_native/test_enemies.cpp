// test_enemies.cpp: how an enemy is stood up: the level it shows, the kit it carries at each
// depth, and the list EXPL counts its moves from (enemy_scaling.h, boss_roster.h,
// combat_factory.h, move_pools.h). What the bodies weigh is test_combat.cpp's.
#include "test_gates.h"

#include "core/content/areas/deepweb_dive/area.h"
#include "core/model/boss_roster.h"
#include "core/model/combat_factory.h"
#include "core/model/enemy_scaling.h"
#include "core/model/move_pools.h"
#include "core/model/wild_roster.h"

namespace {

using Ids = std::vector<const char*>;

bool carries(const Ids& ids, const char* id) {
    for (const char* got : ids)
        if (std::strcmp(got, id) == 0) return true;
    return false;
}
bool carriesAll(const Ids& ids, const Ids& wanted) {
    for (const char* id : wanted)
        if (!carries(ids, id)) return false;
    return true;
}

}  // namespace

// Everything the spec states reaches the fighter, at full Health.
void test_an_enemy_fights_as_its_spec_says() {
    const ContentRegistry reg = ContentRegistry::embedded();
    const MoveDef* chained = nullptr;
    for (const MoveDef* m : reg.allMoves())
        if (!chained && m->chainNextId) chained = m;
    CHECK(chained != nullptr);
    CombatEnemy spec{"E", "SPR_MALBEAST_VIPER", 2, 90, 13, {chained->id}};
    spec.powerMultPct = 120;
    spec.defense = 17;
    spec.level = 9;
    spec.hasLevel = true;
    const Combatant c = makeEnemyCombatant(reg, spec);
    CHECK(c.maxHealth == 90 && c.health == 90 && c.speed == 13);
    CHECK(c.powerMultPct == 120 && c.defense == 17);
    CHECK(c.hasLevel && c.level == 9 && c.diffPips == 2);
    CHECK(c.moves.size() == 1 && c.moves[0] == chained);
    CHECK(c.chainFollow.size() == 1 &&
          c.chainFollow[0] == reg.chainStep(chained->chainNextId) && c.chainFollow[0]);

    spec.isWild = true;
    const Combatant wild = makeEnemyCombatant(reg, spec);
    CHECK(wild.maxHealth == 90 * kWildEnemyHealthPct / 100 && wild.health == wild.maxHealth);
}

// A pet's own chained move carries its second half into the fight, and a mod that adds
// Health does not leave it opening wounded.
void test_a_pet_is_stood_up_whole() {
    const ContentRegistry reg = ContentRegistry::embedded();
    const CreatureDef* pet = reg.creature("malbear");
    CHECK(pet != nullptr);
    MoveLoadout moves = MoveLoadout::startingForLine(reg, pet->line);
    const MoveDef* chained = nullptr;
    for (const MoveDef* m : reg.allMoves())
        if (!chained && m->chainNextId && moveUnlockedAtStage(*m, pet->stage)) chained = m;
    CHECK(chained != nullptr);
    moves.grant(chained->id);
    moves.equip(0, chained->id);
    const ModDef* bulk = nullptr;
    for (const ModDef* m : reg.allMods())
        if (!bulk && m->effectKind == ModEffect::MaxHealth) bulk = m;
    CHECK(bulk != nullptr);
    ModSlots mods;
    const int plain = makePlayerCombatant(reg, *pet, moves, mods).maxHealth;
    mods.setEquipped(0, bulk->id);
    const Combatant c = makePlayerCombatant(reg, *pet, moves, mods);
    CHECK(c.maxHealth > plain && c.health == c.maxHealth);
    CHECK(c.moves[0] == chained);
    CHECK(c.chainFollow[0] && c.chainFollow[0] == reg.chainStep(chained->chainNextId));
}

// A boss and a guardian stand one rung past the sub-area they are met in, and every enemy a
// player meets shows its level rather than "???".
void test_an_enemy_shows_the_level_it_stands_at() {
    for (int a = 0; a < kAreaCount; ++a)
        for (int s = 0; s < kSubAreasPerArea; ++s) {
            CHECK(subAreaBoss(a, s).rounds.back().level <= ladderBandCentre(a, s + 1));
            CHECK(areaBoss(a).rounds[s].level == ladderBandCentre(a, s + 1));
            CHECK(guardianEnemy(a, s).level == ladderBandCentre(a, s + 1));
        }
    for (const EndlessZoneDef* z : kEndlessZones) {
        CombatEnemy e = endlessWild(*z, 0);
        applyEndlessScale(e, *z, 20);
        CHECK(e.hasLevel && e.level == endlessEnemyLevel(*z, 20, 0));
    }
}

// An area or sub-area past either end of the ladder is its first or its last.
void test_off_the_ladder_reads_its_nearest_rung() {
    const int top = kAreaCount - 1, last = kSubAreasPerArea - 1;
    for (const auto& [area, sub, a, s] :
         {std::tuple{-1, -1, 0, 0}, {kAreaCount + 3, kSubAreasPerArea + 3, top, last}}) {
        CHECK(std::strcmp(subAreaBoss(area, sub).name, subAreaBoss(a, s).name) == 0);
        CHECK(std::strcmp(areaBoss(area).name, areaBoss(a).name) == 0);
        CHECK(std::strcmp(guardianEnemy(area, sub).name, guardianEnemy(a, s).name) == 0);
        CHECK(guardianEnemy(area, sub).maxHealth == guardianEnemy(a, s).maxHealth);
        CHECK(std::strcmp(wildMalbeastIn(area).name, wildMalbeastIn(a).name) == 0);
        CHECK(&subAreaMovePool(area, sub) == &subAreaMovePool(a, s));
        CHECK(&areaGauntletMovePool(area) == &areaGauntletMovePool(a));
        CHECK(&areaMovePool(area) == &areaMovePool(a));
    }
}

// A wild's points are rolled, so two meetings at one level are not one fight twice. An
// authored boss is handed no roll and is the same wall every time.
void test_a_wilds_level_points_are_rolled() {
    CombatEnemy base{"E", "", 1, 100, 10, {}};
    base.level = ladderBandCentre(2, 0);
    std::set<std::vector<int>> builds;
    for (uint32_t roll = 1; roll <= 40; ++roll) {
        CombatEnemy e = base;
        applyLevelBand(e, base.level + 40, &roll);
        builds.insert({e.powerMultPct, e.defense, e.speed, e.maxHealth});
    }
    CHECK(builds.size() > 5);
}

// A boss deeper in the game is a stronger fighter in every stat, and not only a longer name. The
// first area's are left as they were written, for a pet with nothing trained.
void test_a_boss_is_worth_its_level() {
    for (const CombatEnemy& e : areaBoss(0).rounds)
        CHECK(e.powerMultPct == 100 && e.defense == 0);
    for (int a = 1; a < kAreaCount; ++a) {
        const CombatEnemy near = areaBoss(a - 1).rounds.back(), far = areaBoss(a).rounds.back();
        CHECK(far.level > near.level);
        CHECK(far.powerMultPct > near.powerMultPct && far.defense > near.defense);
        CHECK(far.speed > near.speed && far.maxHealth > near.maxHealth);
    }
}

// The spine thickens with the rung: a plain jab at the door, Packet Storm from the third,
// Fork Bomb and the area's own rider on the last alone.
void test_a_boss_kit_thickens_with_its_rung() {
    for (int a = 0; a < kAreaCount; ++a) {
        const BossGauntlet g = areaBoss(a);
        CHECK(g.rounds[kSubAreasPerArea - 1].speed > g.rounds[0].speed);
        for (int s = 0; s < kSubAreasPerArea; ++s) {
            const Ids& kit = g.rounds[s].moveIds;
            CHECK(std::strcmp(kit[0], "quick_jab") == 0);
            CHECK((std::strcmp(kit[1], "packet_storm") == 0) == (s >= 2));
            if (s == kSubAreasPerArea - 1) CHECK(carries(kit, "fork_bomb"));
        }
    }
}

// A dive's kit is drawn from the rung its depth has reached: nothing of a rung before the
// depth it opens at, and all of it from there on.
void test_a_dive_kit_comes_from_its_rung() {
    const auto drawnAt = [](int depth) {
        Ids seen;
        for (uint32_t roll = 1; roll <= 200; ++roll)
            for (const char* id : deepWebMoveIds(depth, roll))
                if (!carries(seen, id)) seen.push_back(id);
        return seen;
    };
    const auto isRung = [&](const Ids& seen, const char* const* pool, int count) {
        return static_cast<int>(seen.size()) == count && carriesAll(seen, Ids(pool, pool + count));
    };
    for (int r = 0; r < kDeepWebMoveRungTotal; ++r) {
        const int opens = kDeepWebMoveRungDepths[r];
        CHECK(isRung(drawnAt(opens), kDeepWebMoveRungs[r], kDeepWebMoveRungCounts[r]));
        if (r > 0)
            CHECK(isRung(drawnAt(opens - 1), kDeepWebMoveRungs[r - 1],
                         kDeepWebMoveRungCounts[r - 1]));
    }
    CHECK(isRung(drawnAt(kDeepWebBossMoveDepth), kDeepWebMovesBoss, kDeepWebMovesBossCount));
}

// EXPL counts the moves still to learn from a place's pool, so the pool is exactly what can
// be fought there: a move left out is never counted, and one nobody carries is never won.
void test_a_places_pool_is_what_its_enemies_carry() {
    const auto same = [](const Ids& pool, const Ids& met) {
        return carriesAll(pool, met) && carriesAll(met, pool);
    };
    const auto add = [](Ids& to, const Ids& from) {
        to.insert(to.end(), from.begin(), from.end());
    };
    for (int a = 0; a < kAreaCount; ++a) {
        Ids whole, finale;
        for (int s = 0; s < kSubAreasPerArea; ++s) {
            Ids met = guardianEnemy(a, s).moveIds;
            for (const CombatEnemy& e : subAreaBoss(a, s).rounds) add(met, e.moveIds);
            for (uint32_t v = 0; v < kWildMalbeastVariants; ++v) {
                CombatEnemy w = wildMalbeastIn(a, v);
                applyWildSubAreaRamp(w, a, s);
                add(met, w.moveIds);
            }
            CHECK(same(subAreaMovePool(a, s), met));
            add(whole, met);
        }
        for (const CombatEnemy& e : areaBoss(a).rounds) add(finale, e.moveIds);
        CHECK(same(areaGauntletMovePool(a), finale));
        add(whole, finale);
        CHECK(same(areaMovePool(a), whole));
    }
    for (int i = 0; i < kEndlessZoneCount; ++i) {
        const EndlessZoneDef& z = *kEndlessZones[i];
        Ids met;
        for (int depth : {0, 12, 40, 100, 180, kDeepWebBossMoveDepth})
            for (uint32_t v = 0; v < 3000; ++v) {
                CombatEnemy e = endlessWild(z, depth, v);
                applyEndlessScale(e, z, 10, depth, v * 7919u + 1u);
                for (const char* id : e.moveIds)
                    if (!carries(met, id)) met.push_back(id);
            }
        CHECK(same(endlessMovePool(i), met));
    }
}
