// test_worm_replicas.cpp: native gates for the Worm line's copies: the speed it shares,
// what a copy is worth, and which body a hit lands on.
#include "test_gates.h"

#include "core/model/worm_replicas.h"

// Shared Resources (Worm), the SPEED half: a worm's speed is not its own. It is the
// opponent's, continuously. It matches at the opening bell (so the baseline the stat
// panel diffs against is already the matched value), it re-matches the moment the
// opponent's speed MOVES mid-fight, and the equal gauges it produces mean neither side
// ever takes two actions in a row.
void test_worm_shared_resources_speed() {
    ContentRegistry r = ContentRegistry::embedded();

    // Matched at the bell, from far behind: a speed-10 worm against a speed-40 enemy
    // opens the fight at 40, not at 10.
    Combatant slow = mkCombatant(r, "W", 100, 10, {"quick_jab"});
    slow.setLine(r, "worm");
    Combatant fast = mkCombatant(r, "E", 100, 40, {"quick_jab"});
    Combat c; c.begin(slow, fast, {Combat::Stakes::Safe, 1});
    CHECK(c.player().speed == 40.0f);
    CHECK(c.player().baseSpeed == 40.0f);          // baselined AFTER the match
    // ...and lockstep speed means lockstep turns: nobody ever gets a second action
    // before the other has had one.
    for (int i = 0; i < 8; ++i) { c.step(); CHECK(c.streakCount() == 1); }

    // It TRACKS: a Phishing speed siphon drags the enemy's speed up and would normally
    // leave its victim behind. The worm comes with it instead, and the pair stay equal.
    Combatant worm = mkCombatant(r, "W", 100, 50, {"quick_jab"});
    worm.setLine(r, "worm");
    Combatant thief = mkCombatant(r, "E", 100, 50, {"smish_hook"});
    thief.shieldHp = 50;                            // the bubble the siphon is gated on
    Combat c2; c2.begin(worm, thief, {Combat::Stakes::Safe, 1});
    for (int i = 0; i < 4; ++i) c2.step();
    CHECK(c2.enemy().speed > 50.0f);                // the siphon moved it
    CHECK(c2.player().speed == c2.enemy().speed);   // and the worm moved with it

    // No worm in the fight, nothing matched: an ordinary speed gap stays a speed gap.
    Combatant a = mkCombatant(r, "A", 100, 10, {"quick_jab"});
    Combatant b = mkCombatant(r, "B", 100, 40, {"quick_jab"});
    Combat c3; c3.begin(a, b, {Combat::Stakes::Safe, 1});
    CHECK(c3.player().speed == 10.0f && c3.enemy().speed == 40.0f);
}

// Shared Resources (Worm), the ARITHMETIC half: the pure functions the balance is
// actually written in (worm_replicas.h). Each kind's magnitude comes from the OTHER kind's count
// AT SPAWN, floored at kWormReplicaMultFloor so the first copy of either sort is worth its
// base rather than nothing; incoming attacks draw a victim by weight, defenders hardest.
void test_worm_replica_arithmetic() {
    Combatant w;
    w.maxHealth = 100;
    w.powerMultPct = 100;
    CHECK(wormReplicaDamage(w) == 0);                     // an empty board adds nothing

    // One attacker, no defenders: the floor pays it its base and no more.
    w.wormReplicas[w.wormReplicaCount++] = {/*defender=*/false, 1, 1, /*attack=*/5};
    CHECK(wormReplicaCount(w, ReplicaRole::Attacker) == 1);
    CHECK(wormReplicaDamage(w) == 5);
    // Cover arriving AFTERWARDS does not reach it. A copy banks what it is worth when it
    // spawns and keeps it: it has its own Health, its own damage and its own chance of
    // being hit, and a later arrival is a different thing, not a buff to this one.
    w.wormReplicas[w.wormReplicaCount++] = {/*defender=*/true, 20, 20, 0};
    w.wormReplicas[w.wormReplicaCount++] = {/*defender=*/true, 20, 20, 0};
    CHECK(wormReplicaCount(w, ReplicaRole::Defender) == 2);
    CHECK(wormReplicaDamage(w) == 5);

    // What the cover DOES buy is worth more teeth from here on, which is the same dial
    // read at the moment it matters, so spawn ORDER is the decision, not spawn count.
    Combatant uncovered;
    uncovered.maxHealth = 100;
    uncovered.powerMultPct = 100;
    const int alone = wormAttackerDamage(uncovered, /*movePower=*/10, /*pct=*/60);
    const int behindCover = wormAttackerDamage(w, /*movePower=*/10, /*pct=*/60);
    CHECK(alone == 6);                                    // 10 * 60% * 100% * floor(1)
    CHECK(behindCover == 12);                             // ...times the two defenders
    // ...and a copy is never worth nothing, however the shares round down.
    CHECK(wormAttackerDamage(uncovered, /*movePower=*/1, /*pct=*/1) >= 1);

    // A defender's Health is the mirror image: a share of the PARENT's max, times the
    // attackers already standing (and the same floor when there are none).
    Combatant q;
    q.maxHealth = 100;
    CHECK(wormDefenderHealth(q, 20) == 20);
    q.wormReplicas[q.wormReplicaCount++] = {false, 1, 1, 5};
    q.wormReplicas[q.wormReplicaCount++] = {false, 1, 1, 5};
    CHECK(wormDefenderHealth(q, 20) == 40);
    q.mods.arm(ModEffect::ReplicaWorthPct, 50);           // the bus grows bodies too
    CHECK(wormDefenderHealth(q, 20) == 60);
    q.maxHealth = 1;
    CHECK(wormDefenderHealth(q, 1) == 1);                 // and none spawns already dead

    // Targeting: index 0 is the parent, 1+ the replicas, weighted by kind.
    const std::vector<int> wt = wormTargetWeights(w);
    CHECK(wt.size() == 4);
    CHECK(wt[0] == kWormTargetWeightParent);
    CHECK(wt[1] == kWormTargetWeightAttacker);
    CHECK(wt[2] == kWormTargetWeightDefender && wt[3] == kWormTargetWeightDefender);
    CHECK(kWormTargetWeightDefender > kWormTargetWeightAttacker);
    CHECK(kWormTargetWeightAttacker > kWormTargetWeightParent);

    // ...resolved by a pure roll, so a duel's two devices name the same victim. Total
    // weight is 1+2+4+4 = 11, laid out parent / attacker / defender / defender.
    CHECK(wormTargetPick(w, 0) == -1);                    // the parent itself
    CHECK(wormTargetPick(w, 1) == 0 && wormTargetPick(w, 2) == 0);
    CHECK(wormTargetPick(w, 3) == 1 && wormTargetPick(w, 6) == 1);
    CHECK(wormTargetPick(w, 7) == 2 && wormTargetPick(w, 10) == 2);
    CHECK(wormTargetPick(w, 11) == -1);                   // wraps

    // A worm with no copies out is always the target: nothing to hide behind.
    Combatant bare;
    CHECK(wormTargetPick(bare, 0) == -1 && wormTargetPick(bare, 999) == -1);
}

// Shared Resources (Worm) in a resolved fight: a Defend move puts a body on the board
// with certainty and stops at the slot cap; attacking copies pile onto the parent's own
// swings; and an attack aimed at the worm is often eaten by a copy instead, which dies
// and frees its slot.
void test_worm_replication_in_combat() {
    ContentRegistry r = ContentRegistry::embedded();
    const MoveDef* squat = r.move("host_squat");
    CHECK(squat && squat->kind == MoveDef::Kind::Defend && squat->replicaSpawnPct == 100);

    // A Defend cast is certain, and its body is sized off the parent (20% of 100, times
    // the floor with no attackers out). The enemy only braces, so nothing kills a copy.
    Combatant p = mkCombatant(r, "W", 100, 10, {"host_squat"});
    p.setLine(r, "worm");
    Combatant e = mkCombatant(r, "E", 100, 10, {"checksum_guard"});
    Combat c; c.begin(p, e, {Combat::Stakes::Safe, 1});
    c.step();                                        // equal speed, the tie goes to P
    CHECK(c.player().wormReplicaCount == 1);
    CHECK(c.player().wormReplicas[0].defender);
    CHECK(c.player().wormReplicas[0].maxHealth == 20);
    // ...and the slots are a hard ceiling: four more of the worm's own turns add three.
    for (int i = 0; i < 8; ++i) c.step();
    CHECK(c.player().wormReplicaCount == kWormReplicaSlots);

    // Attacking copies pile onto the parent's swing, each adding exactly what it banked
    // when it spawned. Built directly on the Combatant so the arithmetic is read off one
    // swing rather than through a run of spawn rolls, which is also what makes the
    // banking visible here: these copies are handed their `attack` outright, so cover
    // standing beside them at swing time is cover that arrived too late to matter.
    auto swing = [&](int attackers, int defenders) {
        Combatant w = mkCombatant(r, "W", 100, 10, {"quick_jab"});   // 6 power
        w.setLine(r, "worm");
        for (int i = 0; i < attackers; ++i)
            w.wormReplicas[w.wormReplicaCount++] = {false, 1, 1, /*attack=*/4};
        for (int i = 0; i < defenders; ++i)
            w.wormReplicas[w.wormReplicaCount++] = {true, 20, 20, 0};
        Combatant t = mkCombatant(r, "T", 100, 10, {"checksum_guard"});
        Combat f; f.begin(w, t, {Combat::Stakes::Safe, 1});
        f.step();                                    // the worm swings first
        return 100 - f.enemy().health;
    };
    CHECK(swing(0, 0) == 6);                         // the parent alone is feeble
    CHECK(swing(1, 0) == 10);                        // + one attacker's banked 4
    CHECK(swing(1, 2) == 10);                        // cover that arrived later adds none
    // What cover DOES buy is the next copy: banked behind two defenders, one attacker is
    // worth double, and it keeps that for the rest of the fight however the board moves.
    Combatant covered = mkCombatant(r, "W", 100, 10, {"quick_jab"});
    covered.powerMultPct = 100;
    for (int i = 0; i < 2; ++i)
        covered.wormReplicas[covered.wormReplicaCount++] = {true, 20, 20, 0};
    CHECK(wormAttackerDamage(covered, /*movePower=*/10, /*pct=*/20) == 4);   // 2 * floor2

    // An attack into a worm picks its victim by weight. Both outcomes are reachable, and
    // when a copy catches it the parent takes NOTHING: a copy is not armour, it is
    // somebody else standing there. A 1-Health attacker dies to it and frees its slot,
    // leaving the trace the combat screen plays the dissolve from.
    bool sawParentHit = false, sawCopyKilled = false;
    for (uint32_t seed = 1; seed <= 40; ++seed) {
        Combatant w = mkCombatant(r, "W", 100, 10, {"checksum_guard"});
        w.setLine(r, "worm");
        w.wormReplicas[w.wormReplicaCount++] = {false, 1, 1, 4};
        Combatant hitter = mkCombatant(r, "H", 100, 10, {"buffer_overflow"});  // 20 power
        Combat f; f.begin(w, hitter, {Combat::Stakes::Safe, seed,
                          Combat::Opener::Enemy});
        f.step();                                    // the enemy's opening swing
        if (f.player().wormReplicaCount == 0) {      // the copy ate it and popped
            CHECK(f.player().health == 100);         // ...and the worm is untouched
            CHECK(f.lastWormKill().happened && !f.lastWormKill().defender);
            CHECK(f.lastWormKill().onPlayer);
            sawCopyKilled = true;
        } else {                                     // the roll found the parent
            CHECK(f.player().health < 100);
            CHECK(!f.lastWormKill().happened);
            sawParentHit = true;
        }
    }
    CHECK(sawCopyKilled && sawParentHit);
}

// A copy is whole when it is made: a defender a body with no swing, an attacker a swing that one
// hit takes.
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
    CHECK(!arm.defender && arm.health == 1 && arm.maxHealth == 1 && arm.attack == swing);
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
