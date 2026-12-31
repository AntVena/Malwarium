// test_hit_pipeline.cpp: native gates for what one swing is worth and who it pays, a phase
// at a time. Each stages the one field a phase reads on a fighter with nothing else on it,
// so a wrong number names the phase. The phases' ORDER is test_combat.cpp's.
#include "test_gates.h"

#include <set>

#include "bare_fight.h"
#include "core/model/level_curves.h"

constexpr LinePassives kLure = linePassives(LinePassive::Lure);

// What the swing carries before the far side has a say.
void test_swing_strength_reads_every_pool_it_owns() {
    const MoveDef hit = attack(100);
    CHECK(damage(hit) == 100);
    // Extortion Ledger pays nothing with no ransom owed.
    CHECK(damage(hit, [](Combatant& a, Combatant&) {
        a.mods.arm(ModEffect::ExtortionLedger, 0, 20);
    }) == 100);
    // Its power half, doubled by a pool as deep as the stage's own body.
    CHECK(damage(hit, [](Combatant& a, Combatant&) {
        a.mods.arm(ModEffect::ExtortionLedger, 0, 20);
        a.ransomPool = kMaxHealthByStage[stageIndex(a.stage)];
    }) == 140);
    // Meltdown Core pays AT its threshold, not only under it.
    CHECK(damage(hit, [](Combatant& a, Combatant&) {
        a.mods.arm(ModEffect::LowHealthPowerPct, 30, 40);
        a.health = 300;
    }) == 140);
    // The banked frenzy rides steal-attacks alone.
    const Setup frenzied = [](Combatant& a, Combatant&) { a.phishComboBonus = 7; };
    MoveDef bite = hit;
    bite.stealPowerPct = 1;
    CHECK(damage(bite, frenzied) == 107);
    CHECK(damage(hit, frenzied) == 100);
    // A seized move swings with the wall behind it; the pet's own slots do not.
    CHECK(damage(hit, [](Combatant& a, Combatant&) {
        a.ransomSeizure.heldMove = &kIdle;
        a.ransomSeizure.slot = 0;
        a.stackDefenseBonus = 100;
    }) == 100 + defenseCutPct(100) * kRansomSeizedWallPct / 100);
    CHECK(damage(hit, [](Combatant& a, Combatant&) {
        a.ransomSeizure.heldMove = &kIdle;
        a.ransomSeizure.slot = 1;
        a.stackDefenseBonus = 100;
    }) == 100);
    // Health T2 rides a damaging hit, and gives a cast that deals none nothing.
    const Setup heavy = [](Combatant& a, Combatant&) { a.ownHealthDamagePct = 10; };
    CHECK(damage(hit, heavy) == 200);
    CHECK(damage(attack(0), heavy) == 0);
}

// A cast that deals no damage is not the fight's opening blow.
void test_first_strike_waits_for_a_hit() {
    MoveDef rider = attack(0);
    rider.id = "t_rider";
    rider.displayName = "Rider";
    const MoveDef hit = attack(100);
    int riderFirst = 0;
    for (uint32_t seed = 1; seed <= 20; ++seed) {
        Combatant a = fighter(rider, 1000);
        a.moves.push_back(&hit);
        a.firstStrikeMult = 2;
        Combat c;
        c.begin(a, fighter(kIdle, 1), {Combat::Stakes::Safe, seed});
        c.step();
        riderFirst += c.enemy().health == kBody;
        c.step();                                    // never the same move twice running
        CHECK(c.enemy().health == kBody - 200);
    }
    CHECK(riderFirst > 0 && riderFirst < 20);
}

// What stands between a swing and Health.
void test_mitigation_reads_every_wall_it_meets() {
    const MoveDef hit = attack(100);
    CHECK(damage(hit, [](Combatant&, Combatant& t) { t.stackDefenseBonus = 100; }) == 50);
    CHECK(damage(hit, [](Combatant& a, Combatant& t) {
        t.defense = 100;
        a.mods.arm(ModEffect::ArmorPiercePct, 50);
    }) == defendedDamage(100, 50));
    // A row that ignores a wall ignores a brace too.
    MoveDef drill = hit;
    drill.armorPiercePct = 50;
    CHECK(damage(drill, [](Combatant&, Combatant& t) { t.guard = 60; }) == 70);

    // Load Balancer splits a hit AT its threshold, and queues a second onto the first.
    const Combat split = swing(hit, [](Combatant&, Combatant& t) {
        t.mods.arm(ModEffect::LoadBalance, 100, 50);
    }, 2);
    CHECK(split.enemy().health == kBody - 100);
    CHECK(split.enemy().mods.find(ModEffect::LoadBalance)->pending == 100);

    // A bubble the size of the hit covers it entirely, so no rider lands either.
    MoveDef stun = hit;
    stun.lockTurns = 2;
    const Combat popped = swing(stun, [](Combatant&, Combatant& t) { t.raiseShield(100); });
    CHECK(popped.enemy().health == kBody && popped.enemy().shieldHp == 0);
    CHECK(popped.enemy().lockedTurnsLeft == 0);

    // Poisoned data: Faraday cuts what the striker takes home, and it never washes out a
    // stronger rot already running.
    const Setup poisoned = [](Combatant& a, Combatant& t) {
        t.raiseShield(500);
        t.poolDotDamage = 10;
        t.poolDotTurns = 2;
        a.mods.arm(ModEffect::FaradayCut, 50);
    };
    CHECK(swing(hit, poisoned).player().dotPerTurn == 5);
    CHECK(swing(hit, [](Combatant& a, Combatant& t) {
        t.raiseShield(500);
        t.poolDotDamage = 10;
        t.poolDotTurns = 2;
        a.dotPerTurn = 20;
        a.dotTurnsLeft = 5;
    }).player().dotPerTurn == 20);
    // A popped bubble has no more to give.
    CHECK(swing(hit, [](Combatant&, Combatant& t) {
        t.poolDotDamage = 10;
        t.poolDotTurns = 2;
    }).player().dotTurnsLeft == 0);
    // Cut to nothing, it leaves no rot at all.
    CHECK(swing(hit, [](Combatant& a, Combatant& t) {
        t.raiseShield(500);
        t.poolDotDamage = 10;
        t.poolDotTurns = 2;
        a.mods.arm(ModEffect::FaradayCut, 100);
    }).player().dotTurnsLeft == 0);
    // Canary Trap waits for a hit that does damage.
    CHECK(swing(attack(0), [](Combatant&, Combatant& t) {
        t.mods.arm(ModEffect::FirstHitCutPct, 50);
    }).enemy().mods.armed(ModEffect::FirstHitCutPct));
    // A rider cut to nothing buys the rot already there no extra turns.
    MoveDef rot = hit;
    rot.dotDamage = 10;
    rot.dotTurns = 9;
    CHECK(swing(rot, [](Combatant&, Combatant& t) {
        t.dotPerTurn = 1;
        t.dotTurnsLeft = 5;
        t.mods.arm(ModEffect::FaradayCut, 100);
    }).enemy().dotTurnsLeft == 5);
}

// A worm copy that eats the hit: what it takes, what it gives back and who is left.
void test_a_replica_takes_the_hit_for_what_it_has() {
    MoveDef hit = attack(100);
    hit.stealCurrentHpPct = 50;                       // a drain has to reach the pet itself
    const int bite = 100 * kWormDefenderBitePctByStage[stageIndex(Stage::Daemon)] / 100;
    int soaked = 0, shot = 0;
    for (uint32_t seed = 1; seed <= 30; ++seed) {
        const Combat wall = swing(hit, [](Combatant& a, Combatant& t) {
            a.raiseShield(50);
            a.defense = 100;
            t.wormReplicaCount = 3;
            for (WormReplica& r : t.wormReplicas) r = {true, 100, 100, 0};
        }, 1, seed);
        if (wall.enemy().health == kBody) {
            ++soaked;
            CHECK(wall.player().health == kBody - defendedDamage(bite, 100));
            CHECK(wall.enemy().wormReplicaCount == 2);
            CHECK(wall.lastBacklash().from == Backlash::From::Swarm);
            CHECK(wall.lastDamage() == 100 && std::strcmp(wall.lastMoveName(), "Hit") == 0);
        }
        const Combat swarm = swing(attack(40), [](Combatant&, Combatant& t) {
            t.wormReplicaCount = 3;
            for (int i = 0; i < 3; ++i) t.wormReplicas[i] = {false, 40, 40 + i, 4};
        }, 1, seed);
        CHECK(swarm.player().health == kBody);        // only a defender bites
        if (swarm.enemy().wormReplicaCount == 2) {
            ++shot;
            // The two left are the two that were not hit.
            const WormReplica* const left = swarm.enemy().wormReplicas;
            CHECK(left[0].health == 40 && left[1].health == 40);
            CHECK(left[0].maxHealth != left[1].maxHealth);
            Combat after = swarm;                     // told once, on the turn it happened
            CHECK(after.lastWormKill().happened());
            while (after.enemy().wormReplicaCount > 0) after.step();
            CHECK(after.lastWormKill().happened());
            after.step();
            CHECK(!after.lastWormKill().happened());
        }
    }
    CHECK(soaked > 0 && shot > 0);
}

// What the swing pays its own caster, and when it pays nothing.
void test_a_swing_pays_its_caster_only_for_damage() {
    const MoveDef hit = attack(100);
    const Setup lure = [](Combatant& a, Combatant&) { a.linePassives = kLure; };
    CHECK(swing(hit, lure).enemy().powerMultPct < 100);
    CHECK(swing(attack(0), lure).enemy().powerMultPct == 100);
    CHECK(swing(hit, [](Combatant& a, Combatant& t) {
        a.linePassives = kLure;
        t.crewExploit.kind = CrewExploitKind::ResetStatsAndFloor;
    }).enemy().powerMultPct == 100);
    // A drain takes Health, so a bubble that ate the hit keeps it.
    MoveDef drain = hit;
    drain.stealCurrentHpPct = 50;
    CHECK(swing(drain, [](Combatant& a, Combatant& t) {
        a.raiseShield(50);
        t.raiseShield(500);
    }).enemy().health == kBody);
    // Protection Racket rakes at least a point out of a hit too small to share.
    CHECK(swing(attack(1), [](Combatant& a, Combatant&) {
        a.health = 500;
        a.crewExploit.kind = CrewExploitKind::LeechOnHit;
        a.crewExploit.turns = 3;
    }).player().health == 501);
    // An attack that arms the ransom is still an attack: only a pure rider works the pet up.
    MoveDef note = hit;
    note.armsRansom = true;
    const Setup owed = [](Combatant& a, Combatant&) {
        a.linePassives = linePassives(LinePassive::RansomNote);
        a.ransomPool = 200;
    };
    CHECK(swing(note, owed).player().powerMultPct == 100);
    note.power = 0;
    note.lockTurns = 1;
    CHECK(swing(note, owed).player().powerMultPct > 100);
}

// Deadman Switch answers the hit that puts the pet down, once, whoever gets back up.
void test_death_blast_waits_for_the_kill_and_fires_once() {
    const Setup rigged = [](Combatant&, Combatant& t) {
        t.mods.arm(ModEffect::DeathBlast, 12);
        t.crewExploit.kind = CrewExploitKind::DeathSaveRally;   // back up at half
        t.crewExploit.turns = 1;
    };
    CHECK(swing(attack(100), rigged).player().health == kBody);
    const Combat once = swing(attack(kBody), rigged);
    CHECK(once.enemy().health == kBody / 2);           // the rally is asked of either side
    CHECK(once.outcome() == Combat::Outcome::Ongoing);
    const Combat twice = swing(attack(kBody), rigged, 2);
    CHECK(twice.outcome() == Combat::Outcome::Win);
    CHECK(twice.player().health == kBody - 12);
}

// The two re-rolls off a Defend, and what a kit with no Defend in it does with them.
void test_the_frenzy_lean_only_moves_a_defend() {
    const MoveDef one = attack(1);
    MoveDef two = one;
    two.displayName = "Other";
    Combatant a = fighter(one, 1000);
    a.moves.push_back(&two);
    a.phishShieldPeak = kBody * 10;                   // the whole lean
    Combat c;
    c.begin(a, fighter(kIdle, 1), {Combat::Stakes::Safe, 3});
    std::string last;
    for (int i = 0; i < 30; ++i) {
        c.step();
        CHECK(last != c.lastMoveName());              // two attacks still take turns
        last = c.lastMoveName();
    }
    a.phishShieldPeak = kBody * 3 / 4;                // a bubble smaller than the pet
    CHECK(phishFrenzyLeanPct(a) == 0);

    CHECK(braceOnlyDefend(kIdle));
    MoveDef spawner = kIdle;
    spawner.replicaSpawn = 1;
    CHECK(!braceOnlyDefend(spawner));
    MoveDef wild = kIdle;
    wild.drawLineA = "worm";
    CHECK(!braceOnlyDefend(wild));
}

// A ransom that runs out with nothing banked costs its holder no turn.
void test_an_empty_ransom_takes_no_turn() {
    const Combat c = swing(attack(100), [](Combatant& a, Combatant&) { a.ransomTurnsLeft = 1; });
    CHECK(c.enemy().health == kBody - 100);
}

// A settled ransom hands the slot back whole: the move and the step it leads into.
void test_a_released_seizure_returns_the_chain() {
    const MoveDef taken = attack(1);
    const MoveDef step = attack(2);
    Combatant a = fighter(taken, 1000);
    a.ransomSeizure.slot = 0;
    a.ransomSeizure.heldMove = &kIdle;
    a.ransomSeizure.heldFollow = &step;
    a.ransomTurnsLeft = 1;
    Combat c;
    c.begin(a, fighter(kIdle, 1), {Combat::Stakes::Safe, 3});
    c.step();
    CHECK(c.player().moves[0] == &kIdle && c.player().chainFollow[0] == &step);
    CHECK(!c.player().ransomSeizure.holding());
}

// The readings a fighter answers on its own.
void test_fighter_readings() {
    Combatant c = fighter(kIdle, 10);
    c.shieldHp = kMaxHealthByStage[stageIndex(c.stage)] / 2;
    const int bare = phishPoolSiphonBonusPct(c);
    c.mods.arm(ModEffect::StealAmplifyPct, 50);
    CHECK(bare == 50 && phishPoolSiphonBonusPct(c) == 75);   // the Rod sharpens the bubble

    const MoveDef hit = attack(5);
    MoveDef wall = kIdle;
    wall.power = 5;
    CHECK(attackPowerRank({&hit, &wall}, 0) == 1);
    CHECK(attackPowerRank({&hit, &wall}, 1) == 0);           // a Defend has no rank

    // Speed T2 pays whichever side is behind, wherever it stands.
    Combatant slow = fighter(kIdle, 10), fast = fighter(kIdle, 10);
    slow.speedPoints = 40;
    fast.speedPoints = 90;
    const float owed = static_cast<float>(levelSpeedUnderdogBonus(40, 90));
    applySpeedRivalry(fast, slow);
    CHECK(owed > 0 && slow.speed == 10 + owed && fast.speed == 10);
}
