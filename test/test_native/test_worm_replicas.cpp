// test_worm_replicas.cpp: native gates for the Worm line's copies: what a copy
// is worth, how far a hit rolls through them, and which body a hit lands on.
#include "test_gates.h"

#include "core/model/worm_replicas.h"

// The pure functions the swarm's balance is written in (worm_replicas.h).
void test_worm_replica_arithmetic() {
    Combatant w;
    w.maxHealth = 100;
    w.powerMultPct = 100;
    CHECK(wormReplicaDamage(w) == 0);                     // an empty board adds nothing
    CHECK(wormAttackerDamage(w, /*movePower=*/10, /*pct=*/60) == 6);
    CHECK(wormReplicaHealth(w, 20) == 20);

    // Only attackers swing, and what is standing changes nothing about what the next one is worth.
    w.wormReplicas[w.wormReplicaCount++] = {/*defender=*/false, 6, 6, /*attack=*/5};
    w.wormReplicas[w.wormReplicaCount++] = {/*defender=*/true, 20, 20, 0};
    w.wormReplicas[w.wormReplicaCount++] = {/*defender=*/true, 20, 20, 0};
    CHECK(wormReplicaCount(w, ReplicaRole::Attacker) == 1);
    CHECK(wormReplicaCount(w, ReplicaRole::Defender) == 2);
    CHECK(wormReplicaDamage(w) == 5);
    CHECK(wormAttackerDamage(w, 10, 60) == 6 && wormReplicaHealth(w, 20) == 20);

    Combatant bus = w;
    bus.mods.arm(ModEffect::ReplicaWorthPct, 50);         // both kinds are worth more on it
    CHECK(wormReplicaHealth(bus, 20) == 30 && wormAttackerDamage(bus, 10, 60) == 9);
    Combatant tiny;                                       // and none is worth nothing
    tiny.maxHealth = 1;
    CHECK(wormReplicaHealth(tiny, 1) == 1 && wormAttackerDamage(tiny, 1, 1) == 1);

    // Targeting: index 0 is the parent, 1+ the replicas, weighted by kind.
    const std::vector<int> wt = wormTargetWeights(w);
    const int p = kWormTargetWeightParent, a = kWormTargetWeightAttacker,
              d = kWormTargetWeightDefender;
    CHECK((wt == std::vector<int>{p, a, d, d}));
    CHECK(d > a);                                         // hiding is what a defender is for
    // ...resolved by a pure roll, so a duel's two devices name the same victim.
    CHECK(wormTargetPick(w, 0) == -1 && wormTargetPick(w, p - 1) == -1);
    CHECK(wormTargetPick(w, p) == 0 && wormTargetPick(w, p + a - 1) == 0);
    CHECK(wormTargetPick(w, p + a) == 1 && wormTargetPick(w, p + a + d) == 2);
    CHECK(wormTargetPick(w, p + a + 2 * d) == -1);        // wraps
    // A worm with no copies out is always the target: nothing to hide behind.
    Combatant bare;
    CHECK(wormTargetPick(bare, 0) == -1 && wormTargetPick(bare, 999) == -1);
}

// A hit aimed at a copy goes on to the next with what the first did not use, and stops at the edge
// of the swarm.
void test_a_hit_rolls_on_through_the_swarm() {
    ContentRegistry r = ContentRegistry::embedded();
    const auto after = [&](int copies, int health, uint32_t seed) {
        Combatant w = mkCombatant(r, "W", 400, 1, {"checksum_guard"});
        for (int i = 0; i < copies; ++i)
            w.wormReplicas[w.wormReplicaCount++] = {false, health, health, 4};
        Combat f;
        f.begin(w, mkCombatant(r, "H", 400, 90, {"buffer_overflow"}),   // 20 power
                {Combat::Stakes::Safe, seed, Combat::Opener::Enemy});
        f.step();
        return f;
    };
    int swatted = 0;
    for (uint32_t seed = 1; seed <= 40; ++seed) {
        const Combat f = after(5, 8, seed);              // two fall and a third is hurt
        if (f.player().health < 400) {
            CHECK(f.player().wormReplicaCount == 5 && !f.lastWormKill().happened());
            continue;
        }
        ++swatted;
        CHECK(f.lastWormKill().attackers == 2 && f.lastWormKill().onPlayer);
        CHECK(f.player().wormReplicaCount == 3 && f.lastDamage() == 20);
        int left = 0;
        for (int i = 0; i < 3; ++i) left += f.player().wormReplicas[i].health;
        CHECK(left == 20);
        // More of them is more to swat. Two alone are both gone, and the pet is still not touched.
        const Combat two = after(2, 8, seed);
        if (two.lastWormKill().happened())
            CHECK(two.lastWormKill().attackers == 2 && two.player().health == 400);
    }
    CHECK(swatted > 8 && swatted < 36);
}

// The shipped rows in a resolved fight: every cast makes its copy, the swarm fills to its cap, and
// attackers add to the parent's own swings.
void test_worm_replication_in_combat() {
    ContentRegistry r = ContentRegistry::embedded();
    for (const char* id : {"mass_mailer", "host_squat"}) {
        Combatant p = mkCombatant(r, "W", 100, 10, {id});
        p.setLine(r, "worm");
        Combat c;
        c.begin(p, mkCombatant(r, "E", 1000, 10, {"checksum_guard"}), {Combat::Stakes::Safe, 1});
        c.step();                                    // equal speed, the tie goes to P
        const bool defends = r.move(id)->kind == MoveDef::Kind::Defend;
        CHECK(c.player().wormReplicaCount == 1);
        CHECK(c.player().wormReplicas[0].defender == defends);
        CHECK(c.player().wormReplicas[0].maxHealth == (defends ? r.move(id)->replicaHealthPct : kWormAttackerHealthPct));
        for (int i = 0; i < 12; ++i) c.step();
        CHECK(c.player().wormReplicaCount == kWormReplicaSlots);
    }
    auto swing = [&](int attackers, int defenders) {
        Combatant w = mkCombatant(r, "W", 100, 10, {"quick_jab"});   // 6 power
        for (int i = 0; i < attackers + defenders; ++i)
            w.wormReplicas[w.wormReplicaCount++] = {i >= attackers, 6, 6, i < attackers ? 4 : 0};
        Combat f;
        f.begin(w, mkCombatant(r, "T", 100, 10, {"checksum_guard"}), {Combat::Stakes::Safe, 1});
        f.step();
        return 100 - f.enemy().health;
    };
    CHECK(swing(0, 0) == 6 && swing(1, 0) == 10 && swing(3, 2) == 18);
}

// A copy is whole when it is made: a defender a body with no swing, an attacker a thin one
// with.
void test_worm_copies_arrive_whole() {
    const ContentRegistry r = ContentRegistry::embedded();
    MoveDef defend = *r.move("host_squat");
    MoveDef attack = defend;
    attack.kind = MoveDef::Kind::Attack;
    attack.power = 20;
    attack.replicaPowerPct = 50;
    Combatant w = mkCombatant(r, "W", 100, 10, {"quick_jab"});
    spawnReplica(w, defend);
    const int swing = wormAttackerDamage(w, attack.power, attack.replicaPowerPct);
    spawnReplica(w, attack);
    CHECK(w.wormReplicaCount == 2);
    const WormReplica& body = w.wormReplicas[0];
    const WormReplica& arm = w.wormReplicas[1];
    CHECK(body.defender && body.health > 1 && body.health == body.maxHealth && body.attack == 0);
    CHECK(!arm.defender && arm.health == kWormAttackerHealthPct && arm.health == arm.maxHealth &&
          arm.attack == swing && w.swarmRow == &attack);
    CHECK(swing > 1);
}

// A DEFENDER that eats a hit bites back at whoever swung, by the worm's stage; an ATTACKER
// copy that eats one does not. Every seed, because which body takes the hit is a draw.
void test_worm_defender_bites_back() {
    ContentRegistry r = ContentRegistry::embedded();
    const int bite = 12 * kWormDefenderBitePctByStage[stageIndex(Stage::Daemon)] / 100;
    int bitten = 0;
    for (uint32_t seed = 1; seed <= 40; ++seed) {
        Combatant pc = mkCombatant(r, "P", 400, 5, {"quick_jab"});
        pc.stage = Stage::Daemon;
        pc.wormReplicaCount = 3;
        for (int i = 0; i < 3; ++i) pc.wormReplicas[i] = WormReplica{true, 300, 300};
        Combatant e = mkCombatant(r, "E", 400, 5, {"packet_storm"});   // 12 power
        Combat c; c.begin(pc, e, {Combat::Stakes::Safe, seed, Combat::Opener::Enemy});
        c.step();
        if (c.player().health < 400) CHECK(c.enemy().health == 400);   // the pet took it
        else { CHECK(c.enemy().health == 400 - bite); ++bitten; }
    }
    CHECK(bite > 0 && bitten > 20);
}
