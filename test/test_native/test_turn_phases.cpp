// test_turn_phases.cpp: native gates for a turn around its swing: the ticks that open it,
// how it picks and commits a cast, what a Defend lays down, and who is dealt the next one.
#include "test_gates.h"

#include <set>
#include <utility>

#include "bare_fight.h"
#include "core/model/level_curves.h"

namespace {

MoveDef defend(int power) {
    MoveDef m = kIdle;
    m.power = power;
    return m;
}

// A Defend row of the Cipher track: `gain` a cast up to `cap`.
MoveDef cipher(int gain, int cap) {
    MoveDef m = kIdle;
    m.stackDefensePct = gain;
    m.stackDefenseCap = cap;
    return m;
}

const Setup kHijacked = [](Combatant&, Combatant& t) {
    t.linePassives = linePassives(LinePassive::ExecOverride);
    t.mods.arm(ModEffect::ExecOverridePct, 100);
};

}  // namespace

// The riders' own refusals: Crib Sheet's, and a longer scramble's.
void test_scramble_is_warded_and_never_shortened() {
    MoveDef mv = attack(10);
    mv.scrambleTurns = 2;
    CHECK(swing(mv).enemy().scrambleTurns == 2);
    CHECK(swing(mv, [](Combatant&, Combatant& t) {
        t.mods.arm(ModEffect::ScrambleWard, 1);
    }).enemy().scrambleTurns == 0);
    CHECK(swing(mv, [](Combatant&, Combatant& t) { t.scrambleTurns = 5; })
              .enemy().scrambleTurns == 5);
    CHECK(swing(mv, [](Combatant&, Combatant& t) { t.scrambleTurns = kScrambleWholeFight; })
              .enemy().scrambleTurns == kScrambleWholeFight);
    // One comes off each turn its wearer takes.
    CHECK(swing(kIdle, [](Combatant& a, Combatant&) { a.scrambleTurns = 3; }, 2)
              .player().scrambleTurns == 1);
}

// A Watchdog Timer cuts a stun to its own length, and adds nothing to a shorter one. A mirror
// takes the riders of the one hit it eats.
void test_a_stun_is_clamped_and_mirrored_once() {
    MoveDef mv = attack(10);
    const auto watched = [](Combatant&, Combatant& t) { t.mods.arm(ModEffect::WatchdogClamp, 2); };
    mv.lockTurns = 1;
    CHECK(swing(mv, watched).enemy().lockedTurnsLeft == 1);
    mv.lockTurns = 3;
    CHECK(swing(mv, watched).enemy().lockedTurnsLeft == 2);
    CHECK(swing(mv).enemy().lockedTurnsLeft == 3);
    const auto mirrored = [](Combatant&, Combatant& t) { t.mods.arm(ModEffect::RaidMirror); };
    CHECK(swing(mv, mirrored, 1).enemy().lockedTurnsLeft == 0);
    CHECK(swing(mv, mirrored, 2).enemy().lockedTurnsLeft == 3);
}

// What a Defend puts up, for the caster and for a rival copying its buffs.
void test_a_defend_lays_down_what_it_says() {
    const Setup copied = [](Combatant&, Combatant& t) {
        t.crewExploit.kind = CrewExploitKind::MirrorEnemyBuffs;
    };
    CHECK(swing(defend(10), nullptr, 3).player().guard == 30);    // braces add up
    MoveDef pool = defend(10);
    pool.shieldPool = 1;
    CHECK(swing(pool, copied).enemy().shieldHp == 10);
    // A plain bubble laid over a poisoned one leaves the poison in it.
    CHECK(swing(pool, [](Combatant& a, Combatant&) { a.poolDotDamage = 7; })
              .player().poolDotDamage == 7);

    // A row that spawns braces only when no body comes of it: off the line, or a full board.
    MoveDef squat = defend(10);
    squat.replicaSpawnPct = 100;
    squat.replicaHealthPct = 20;
    const Combat stranger = swing(squat);
    CHECK(stranger.player().guard == 10 && stranger.player().wormReplicaCount == 0);
    const Setup worm = [](Combatant& a, Combatant&) {
        a.linePassives = linePassives(LinePassive::Replication);
    };
    CHECK(swing(squat, worm).player().guard == 0);
    CHECK(swing(defend(10), worm).player().guard == 10);   // an ordinary brace is still one
    const Combat crowded = swing(squat, worm, 2 * kWormReplicaSlots + 1);   // turn about
    CHECK(crowded.player().wormReplicaCount == kWormReplicaSlots);
    CHECK(crowded.player().guard == 10);

    // Replication Bus raises the odds of a row that spawns, and gives none to one that does not.
    CHECK(swing(defend(10), [](Combatant& a, Combatant&) {
        a.linePassives = linePassives(LinePassive::Replication);
        a.mods.arm(ModEffect::ReplicaSpawnPct, 100);
    }).player().wormReplicaCount == 0);
    MoveDef rare = squat;
    rare.replicaSpawnPct = 1;
    CHECK(swing(rare, [](Combatant& a, Combatant&) {
        a.linePassives = linePassives(LinePassive::Replication);
        a.mods.arm(ModEffect::ReplicaSpawnPct, 99);
    }).player().wormReplicaCount == 1);
}

// The Cipher wall arms a seizure when it fills, for a pet not already holding a move.
void test_a_full_wall_arms_one_seizure() {
    const MoveDef row = cipher(10, 20);
    CHECK(!swing(row, nullptr, 1).player().ransomSeizure.armed);
    CHECK(swing(row, nullptr, 2).player().ransomSeizure.armed);
    CHECK(!swing(row, [](Combatant& a, Combatant&) {
        a.ransomSeizure.heldMove = &kIdle;
        a.ransomSeizure.slot = 1;
    }, 2).player().ransomSeizure.armed);
    // A hijacked wall belongs to no slot of the hijacker's, so it arms nothing there.
    const Combat stolen = swing(cipher(10, 10), kHijacked);
    CHECK(stolen.enemy().stackDefenseBonus == 10 && !stolen.enemy().ransomSeizure.armed);
}

// What the seizure takes, and the clock it runs on.
void test_a_seizure_takes_the_payload_and_starts_the_clock() {
    static const MoveDef kStep = attack(3);
    const Setup armed = [](Combatant&, Combatant& t) {
        t.chainFollow = {&kStep};
        t.ransomSeizure.armed = true;
        t.ransomSeizure.slot = 0;
    };
    const MoveDef hit = attack(100);
    const Combat c = swing(hit, armed);
    CHECK(c.enemy().moves[0] == &hit && !c.enemy().chainFollow[0]);
    CHECK(c.enemy().ransomSeizure.heldFollow == &kStep);
    CHECK(c.enemy().ransomTurnsLeft == kRansomHoldTurns);
    // An attack that does no damage takes neither: the seizure and the ransom window both wait.
    const Combat spared = swing(attack(0), [](Combatant&, Combatant& t) {
        t.ransomSeizure.armed = true;
        t.ransomSeizure.slot = 0;
        t.ransomArmed = true;
    });
    CHECK(spared.enemy().ransomSeizure.armed && spared.enemy().ransomArmed);
    CHECK(spared.enemy().moves[0] == &kIdle && spared.enemy().ransomTurnsLeft == 0);
    // Announced on the turn it happened and no later one.
    CHECK(c.lastSeizure().happened && !swing(hit, armed, 2).lastSeizure().happened);
    // An unresolved wildcard is no payload: there is no pool on this side to roll it from.
    MoveDef wild = hit;
    wild.drawLineA = "worm";
    CHECK(!swing(wild, armed).enemy().ransomSeizure.holding());
}

// A seized move has no follow-up, so the turn its ransom settles opens the brace it gave back
// and not the step that brace leads to.
void test_a_seized_cast_starts_no_chain() {
    static const MoveDef taken = attack(1), step = attack(500);
    const Combat c = swing(taken, [](Combatant& a, Combatant&) {
        a.ransomSeizure.slot = 0;
        a.ransomSeizure.heldMove = &kIdle;
        a.ransomSeizure.heldFollow = &step;
        a.ransomTurnsLeft = 2;
    }, 2);
    CHECK(!c.player().ransomSeizure.holding() && c.player().chainFollow[0] == &step);
    CHECK(std::strcmp(c.lastMoveName(), kIdle.displayName) == 0);
}

// The pile of traps: three at most, the oldest giving way, the newest springing first.
void test_trojan_traps_stack_and_spring() {
    static MoveDef kTraps[kTrojanTrapCap + 1];
    for (MoveDef& t : kTraps) t = kIdle, t.trapArm = 1;
    Combatant a = fighter(kTraps[0], 1000);
    a.trojanTrapCount = kTrojanTrapCap;
    for (int i = 0; i < kTrojanTrapCap; ++i) a.trojanTraps[i] = &kTraps[i + 1];
    Combat c;
    c.begin(a, fighter(kIdle, 1), {Combat::Stakes::Safe, 1});
    c.step();
    CHECK(c.player().trojanTrapCount == kTrojanTrapCap);
    CHECK(c.player().trojanTraps[0] == &kTraps[2]);
    CHECK(c.player().trojanTraps[kTrojanTrapCap - 1] == &kTraps[0]);

    // It reflects only what the trap and the wall kept off, and rots a floored striker not
    // at all. A cast with no damage in it does not set it off.
    static MoveDef kMirror = kIdle;
    kMirror.trapArm = 1;
    kMirror.trapEvasionPct = 40;
    kMirror.trapReboundPct = 50;
    kMirror.trapArmorRot = 10;
    const Setup trapped = [](Combatant&, Combatant& t) {
        t.trojanTrapCount = 1;
        t.trojanTraps[0] = &kMirror;
    };
    const Combat sprung = swing(attack(100), trapped);
    CHECK(sprung.enemy().health == kBody - 60 && sprung.player().health == kBody - 20);
    CHECK(sprung.player().defense == -10);
    CHECK(swing(attack(100), [](Combatant& a2, Combatant& t) {
        t.trojanTrapCount = 1;
        t.trojanTraps[0] = &kMirror;
        a2.crewExploit.kind = CrewExploitKind::ResetStatsAndFloor;
    }).player().defense == 0);
    CHECK(swing(attack(0), trapped).enemy().trojanTrapCount == 1);
}

// Thorns answer a hit that landed; Tripwire pays from its threshold down.
void test_thorns_wait_for_a_landed_hit() {
    CHECK(swing(attack(100), [](Combatant&, Combatant& t) {
        t.mods.arm(ModEffect::Thorns, 9);
        t.raiseShield(500);
    }).player().health == kBody);
    CHECK(swing(attack(700), [](Combatant&, Combatant& t) {
        t.mods.arm(ModEffect::ConditionalThorns, 9, 30);
    }).player().health == kBody - 9);
}

// The steals' own limits: a floored target, a stat with nothing left, a body down to one.
void test_steals_stop_at_what_is_there() {
    const Setup floored = [](Combatant&, Combatant& t) {
        t.defense = 50;
        t.crewExploit.kind = CrewExploitKind::ResetStatsAndFloor;
    };
    MoveDef shred = attack(10);
    shred.stealDefensePct = 20;
    CHECK(swing(shred, floored).enemy().defense == 50);
    const Combat bare = swing(shred, [](Combatant&, Combatant& t) { t.defense = -50; });
    CHECK(bare.enemy().defense == -50 && bare.player().defense == 0);
    const Combat walled = swing(shred, [](Combatant&, Combatant& t) { t.defense = 50; });
    CHECK(walled.enemy().defense == 40 && walled.player().defense == 10);

    MoveDef shrink = attack(10);
    shrink.stealMaxHpPct = 50;
    CHECK(swing(shrink, floored).enemy().maxHealth == kBody);
    // A full bar comes down with its ceiling.
    const Combat halved = swing(shrink);
    CHECK(halved.enemy().maxHealth == kBody / 2 && halved.enemy().health == kBody / 2);
    shrink.stealMaxHpPct = 100;
    CHECK(swing(shrink).enemy().maxHealth == kBody);

    // The frenzy heals at least a point off a bubble too thin to share.
    MoveDef bite = attack(10);
    bite.stealPowerPct = 10;
    CHECK(swing(bite, [](Combatant& a, Combatant&) {
        a.health = 500;
        a.raiseShield(1);
    }).player().health == 501);
    CHECK(swing(bite, [](Combatant& a, Combatant&) { a.health = 500; }).player().health == 500);
    // The dead have no Health to drain.
    MoveDef drain = attack(kBody + 500);
    drain.stealCurrentHpPct = 50;
    CHECK(swing(drain, [](Combatant& a, Combatant&) {
        a.health = 500;
        a.raiseShield(1);
    }).player().health == 500);
}

// Perfect Bite doubles the bite, and the Rod makes that half bigger again. A kit without a
// gated steal never rolls for one, so its bubble cannot move the fight's stream.
void test_perfect_bite_is_the_half_the_rod_scales() {
    MoveDef bite = attack(0);
    bite.power = 1;
    bite.stealSpeedPct = 10;
    std::set<int> bare, rodded;
    for (uint32_t seed = 1; seed <= 30; ++seed) {
        bare.insert(static_cast<int>(swing(bite, [](Combatant& a, Combatant& t) {
            a.raiseShield(1);
            t.speed = 100;
        }, 1, seed).enemy().speed));
        rodded.insert(static_cast<int>(swing(bite, [](Combatant& a, Combatant& t) {
            a.raiseShield(1);
            t.speed = 100;
            a.mods.arm(ModEffect::StealAmplifyPct, 50);
        }, 1, seed).enemy().speed));
    }
    CHECK((bare == std::set<int>{80, 90}));
    CHECK((rodded == std::set<int>{75, 90}));

    // A bite that could double either of two steals doubles one of them, and each in its turn.
    bite.stealCurrentHpPct = 10;
    std::set<std::pair<int, int>> both;
    for (uint32_t seed = 1; seed <= 60; ++seed) {
        const Combat c = swing(bite, [](Combatant& a, Combatant& t) {
            a.raiseShield(1);
            t.speed = 100;
        }, 1, seed);
        both.insert({static_cast<int>(c.enemy().speed), c.enemy().health});
    }
    const int hit = kBody - 1;
    CHECK((both == std::set<std::pair<int, int>>{
        {90, hit - hit / 10}, {80, hit - hit / 10}, {90, hit - hit / 5}}));

    // One that steals only Health bites too.
    bite.stealSpeedPct = 0;
    const auto bitten = [&bite](uint32_t seed) {
        return swing(bite, [](Combatant& a, Combatant& t) {
            a.raiseShield(1);
            t.speed = 100;
        }, 1, seed).enemy();
    };
    std::set<int> drained;
    std::vector<bool> healthBites, speedBites;
    for (uint32_t seed = 1; seed <= 30; ++seed) {
        drained.insert(bitten(seed).health);
        healthBites.push_back(bitten(seed).health == hit - hit / 5);
    }
    CHECK((drained == std::set<int>{hit - hit / 10, hit - hit / 5}));
    // With one steal to double there is nothing to choose, so no bite goes to the one it lacks.
    bite.stealCurrentHpPct = 0;
    bite.stealSpeedPct = 10;
    for (uint32_t seed = 1; seed <= 30; ++seed)
        speedBites.push_back(bitten(seed).speed == 80);
    CHECK(speedBites == healthBites);

    const auto order = [](int shield) {
        MoveDef rows[3] = {attack(1), attack(1), attack(1)};
        const char* const names[3] = {"1", "2", "3"};
        Combatant a = fighter(rows[0], 1000);
        a.moves = {&rows[0], &rows[1], &rows[2]};
        for (int i = 0; i < 3; ++i) rows[i].displayName = names[i];
        a.raiseShield(shield);
        Combat c;
        c.begin(a, fighter(kIdle, 1), {Combat::Stakes::Safe, 9});
        std::string played;
        for (int i = 0; i < 20; ++i) {
            c.step();
            played += c.lastMoveName();
        }
        return played;
    };
    CHECK(order(0) == order(1));
}

// The ticks that open a turn, each once.
void test_turn_start_debts_and_heals() {
    Combatant a = fighter(kIdle, 1000);
    a.mods.arm(ModEffect::LoadBalance, 100, 50);
    a.mods.find(ModEffect::LoadBalance)->pending = 30;
    Combat c;
    c.begin(a, fighter(kIdle, 1), {Combat::Stakes::Safe, 1});
    c.step();
    c.step();
    CHECK(c.player().health == kBody - 30);           // the debt is paid once

    CHECK(swing(kIdle, [](Combatant& s, Combatant&) {
        s.bodyHealth = 10;                             // too small for its share to round up
        s.scrubPct = 1;
        s.health = 500;
    }).player().health == 501);
    CHECK(swing(kIdle, [](Combatant& s, Combatant&) {
        s.mods.arm(ModEffect::RegenPerTurn, 7);
        s.health = 500;
    }).player().health == 507);

    const Combat frozen = swing(kIdle, [](Combatant& s, Combatant&) { s.lockedTurnsLeft = 1; });
    CHECK(frozen.lastWasStunned() && frozen.lastWasCharge());
    CHECK(frozen.player().lockedTurnsLeft == 0);
}

// A channel charges, lands and starts over; nothing hijacks it halfway.
void test_a_channel_winds_up_every_time() {
    MoveDef slow = attack(100);
    slow.channelTurns = 2;
    Combatant a = fighter(slow, 1000);
    Combat c;
    c.begin(a, fighter(kIdle, 1), {Combat::Stakes::Safe, 1});
    for (int round = 1; round <= 3; ++round) {
        c.step();
        CHECK(c.lastWasCharge() && c.enemy().health == kBody - 100 * (round - 1));
        CHECK(c.player().lastMoveIdx == 0);            // the cues name the move charging
        c.step();
        CHECK(!c.lastWasCharge() && c.enemy().health == kBody - 100 * round);
    }
    const Combat midway = swing(slow, [](Combatant& s, Combatant& t) {
        kHijacked(s, t);
        s.channelMoveIdx = 0;
        s.channelLeft = 1;
    });
    CHECK(midway.enemy().health == kBody - 100);
    // A wind-up holds the turns after it, though the kit has another move to play.
    MoveDef other = attack(1);
    Combatant winding = fighter(slow, 1000);
    winding.moves = {&slow, &other};
    winding.channelMoveIdx = 0;
    winding.lastMoveIdx = 0;       // so a roll could only give the other
    winding.channelLeft = 1;
    c.begin(winding, fighter(kIdle, 1), {Combat::Stakes::Safe, 1});
    c.step();
    CHECK(c.enemy().health == kBody - 100);
    // A move taken at the roll counts as used, so the next turn plays the other one.
    MoveDef first = attack(1), second = attack(1);
    Combatant robbed = fighter(first, 1000), trojan = fighter(kIdle, 1);
    robbed.moves = {&first, &second};
    kHijacked(robbed, trojan);
    Combat r;
    r.begin(robbed, trojan, {Combat::Stakes::Safe, 4});
    int before = -1;
    for (int i = 0; i < 10; ++i) {
        r.step();
        CHECK(r.player().lastMoveIdx >= 0 && r.player().lastMoveIdx != before);
        before = r.player().lastMoveIdx;
    }
}

// A forced move is the player's next turn, whatever they or the enemy were in the middle of.
void test_a_forced_move_breaks_what_was_running() {
    static MoveDef kSlow = attack(1), kQuick = attack(1), kStep = attack(1);
    kSlow.channelTurns = 3;
    kSlow.displayName = "Slow";
    kQuick.displayName = "Quick";
    kStep.displayName = "Step";
    const auto forceQuick = [](Combat& c) {
        c.openPicker();
        c.picker().next();
        CHECK(c.picker().choice() && c.picker().choice()->index == 1);
        CHECK(c.commitPick());
    };
    Combatant a = fighter(kSlow, 1000);
    a.moves = {&kSlow, &kQuick};
    a.channelMoveIdx = 0;
    a.channelLeft = 2;
    Combat c;
    c.begin(a, fighter(kIdle, 1), {Combat::Stakes::Safe, 1});
    forceQuick(c);
    c.step();
    CHECK(std::strcmp(c.lastMoveName(), "Quick") == 0);
    CHECK(c.player().channelMoveIdx < 0);

    a = fighter(kQuick, 1000);
    a.moves = {&kStep, &kQuick};
    a.chainFollow = {&kSlow, nullptr};
    a.chainSlot = 0;
    c.begin(a, fighter(kIdle, 1), {Combat::Stakes::Safe, 1});
    forceQuick(c);
    c.step();
    CHECK(std::strcmp(c.lastMoveName(), "Quick") == 0);

    // The enemy's turn in between is its own.
    Combatant foe = fighter(kIdle, 1000);
    foe.moves = {&kStep, &kSlow};
    foe.lastMoveIdx = 1;
    a = fighter(kSlow, 1);
    a.moves = {&kSlow, &kQuick};
    c.begin(a, foe, {Combat::Stakes::Safe, 1, Combat::Opener::Enemy});
    forceQuick(c);
    c.step();
    CHECK(!c.lastByPlayer() && std::strcmp(c.lastMoveName(), "Step") == 0);
}

// What a cast leaves on its caster: a borrowed line's passives, and an effect's pay only for
// a fighter that plays the metamorphic game.
void test_a_cast_grants_only_what_it_should() {
    static MoveDef kWild = kIdle, kDrawn = kIdle;
    kWild.drawLineA = "worm";
    kDrawn.line = "worm";
    const Combat c = swing(kWild, [](Combatant& a, Combatant&) {
        WildPool pool;
        pool.rows = {&kDrawn};
        pool.lineAEnd = 1;
        pool.passivesA = linePassives(LinePassive::Replication);
        a.wildPools = {pool};
    });
    CHECK(hasLinePassive(c.player().linePassives, LinePassive::Replication));

    MoveDef rot = attack(1);
    rot.dotDamage = 1;
    rot.dotTurns = 1;
    CHECK(swing(rot, [](Combatant& a, Combatant&) {
        a.mods.arm(ModEffect::PolymorphEffectPct, 5);
    }).player().powerMultPct == 100);
}

// Failover runs the cast again, copies included, and keeps its charge when the first pass
// left nothing to hit.
void test_failover_repeats_a_whole_cast() {
    const Setup spare = [](Combatant& a, Combatant&) {
        a.linePassives = linePassives(LinePassive::Replication);
        a.crewExploit.kind = CrewExploitKind::SpareFailover;
        a.crewExploit.charges = 1;
    };
    MoveDef squat = defend(1);
    squat.replicaSpawnPct = 100;
    squat.replicaHealthPct = 20;
    CHECK(swing(squat, spare).player().wormReplicaCount == 2);
    const Combat won = swing(attack(kBody * 2), spare);
    CHECK(won.outcome() == Combat::Outcome::Win);
    CHECK(won.player().crewExploit.charges == 1);
    CHECK(won.enemy().health == 0);                    // floored however deep it was buried

    // One Health is still a fighter: the rally brings it back standing.
    const Combat tiny = swing(attack(5), [](Combatant&, Combatant& t) {
        t.maxHealth = 1;
        t.crewExploit.kind = CrewExploitKind::DeathSaveRally;
        t.crewExploit.turns = 1;
    });
    CHECK(tiny.enemy().health == 1 && tiny.outcome() == Combat::Outcome::Ongoing);
}

// How turns are dealt: by live speed, never none, and in step with a worm.
void test_turns_are_dealt_by_live_speed() {
    const auto playerTurns = [](const Setup& stage, int turns) {
        Combatant a = fighter(kIdle, 100), t = fighter(kIdle, 100);
        stage(a, t);
        Combat c;
        c.begin(a, t, {Combat::Stakes::Safe, 1, Combat::Opener::BySpeed, a.health});
        int mine = 0;
        for (int i = 0; i < turns; ++i) {
            c.step();
            mine += c.lastByPlayer();
        }
        return mine;
    };
    // A fighter siphoned to nothing still acts as if it had one point, on either side.
    CHECK(playerTurns([](Combatant& a, Combatant& t) { a.speed = 0, t.speed = 9; }, 60) == 6);
    CHECK(playerTurns([](Combatant& a, Combatant& t) { a.speed = 9, t.speed = 0; }, 60) == 54);

    // Adrenaline is read off the Health missing now, for whichever side is hurt.
    CHECK(playerTurns([](Combatant& a, Combatant&) {
        a.adrenalinePerStep = 100;
        a.health = 1;
    }, 60) > 40);
    MoveDef gash = attack(900);
    Combatant quick = fighter(kIdle, 100), hurt = fighter(kIdle, 100);
    quick.moves = {&gash};
    hurt.adrenalinePerStep = 100;
    Combat c;
    c.begin(quick, hurt, {Combat::Stakes::Safe, 1});
    c.step();
    int theirs = 0;
    for (int i = 0; i < 3; ++i) {
        CHECK(!c.playerTurnNext());
        c.step();
        ++theirs;
    }
    CHECK(theirs == 3);

    // Speed is shared with a worm from either seat; two of them keep their own.
    const LinePassives worm = linePassives(LinePassive::Replication);
    const auto speeds = [&](bool me, bool them) {
        Combatant a = fighter(kIdle, 100), t = fighter(kIdle, 30);
        if (me) a.linePassives = worm;
        if (them) t.linePassives = worm;
        Combat f;
        f.begin(a, t, {Combat::Stakes::Safe, 1});
        return std::make_pair(f.player().speed, f.enemy().speed);
    };
    CHECK(speeds(true, false) == std::make_pair(30.0f, 30.0f));
    CHECK(speeds(false, true) == std::make_pair(100.0f, 100.0f));
    CHECK(speeds(true, true) == std::make_pair(100.0f, 30.0f));
}

// A tempo refund is a Defend's, and shortens the wait without handing over a turn.
void test_a_tempo_refund_is_never_a_free_turn() {
    const auto playerTurns = [](MoveDef mv, int refund) {
        mv.speedRefundPct = refund;
        Combatant a = fighter(mv, 10);
        Combat c;
        c.begin(a, fighter(kIdle, 10), {Combat::Stakes::Safe, 1});
        int mine = 0;
        for (int i = 0; i < 40; ++i) {
            c.step();
            mine += c.lastByPlayer();
        }
        return mine;
    };
    CHECK(playerTurns(kIdle, 0) == 20);
    CHECK(playerTurns(kIdle, 50) > 20);
    CHECK(playerTurns(attack(1), 50) == 20);
    // Even refunded whole, the rival still acts: one point of the wait is always left.
    CHECK(playerTurns(kIdle, 500) < 40);
}

// An Exploit a fighter fires itself waits on its own Health unless told to watch both, and
// a fight that is over cannot be fled.
void test_auto_exploit_watches_its_own_health() {
    Combatant hurt = fighter(kIdle, 1), rival = fighter(kIdle, 1000);
    hurt.health = 100;
    rival.autoExploit = {"NEGATE", CrewExploitKind::NegateNextHits, 3};
    const auto fires = [&](ExploitWatch watch) {
        rival.autoExploitCue = {50, watch};
        Combat c;
        c.begin(hurt, rival, {Combat::Stakes::Safe, 1, Combat::Opener::Enemy, hurt.health});
        c.step();
        return c.enemy().autoExploitFired;
    };
    CHECK(!fires(ExploitWatch::Own) && fires(ExploitWatch::Either));
    hurt.health = 900;
    CHECK(!fires(ExploitWatch::Either));

    Combat over = swing(attack(kBody));
    CHECK(over.outcome() == Combat::Outcome::Win);
    over.flee();
    CHECK(over.outcome() == Combat::Outcome::Win);
}

// Each crew Exploit is counted the way its kind says, and only that way.
void test_a_crew_exploit_arms_one_counter() {
    const auto armed = [](CrewExploitKind kind) {
        Combat c;
        c.begin(fighter(kIdle, 1), fighter(kIdle, 1), {Combat::Stakes::Safe, 1});
        c.openPicker({}, CrewExploit{"X", kind, 3});
        while (c.picker().bandAt(c.picker().bandPick()) != ExploitBand::Crew) c.picker().next();
        c.picker().enterBand();
        CHECK(c.commitPick());
        return c.player().crewExploit;
    };
    for (const CrewExploitKind kind :
         {CrewExploitKind::NegateNextHits, CrewExploitKind::PowerByDamageDealt,
          CrewExploitKind::SpareFailover})
        CHECK(armed(kind).charges == 3 && armed(kind).turns == 0);
    for (const CrewExploitKind kind :
         {CrewExploitKind::DeathSaveRally, CrewExploitKind::LeechOnHit})
        CHECK(armed(kind).turns == 3 && armed(kind).charges == 0);
}

// The Exploit spent on one row does nothing of the others'.
void test_a_picked_row_is_the_only_one_that_happens() {
    static const MoveDef kJab = attack(1);
    const auto pick = [](ExploitBand band) {
        Combatant a = fighter(kIdle, 1000);
        a.moves = {&kIdle, &kIdle};
        a.chainFollow = {nullptr, nullptr};
        a.wildPools.resize(2);
        a.wildPools[1].lastRolled = &kJab;
        Combat c;
        c.begin(a, fighter(kIdle, 1), {Combat::Stakes::Safe, 1, Combat::Opener::BySpeed, 500});
        c.openPicker({{"snack", "SNACK", 40}},
                     CrewExploit{"X", CrewExploitKind::NegateNextHits, 3});
        while (c.picker().bandAt(c.picker().bandPick()) != band) c.picker().next();
        c.picker().enterBand();
        CHECK(c.commitPick());
        return c;
    };
    for (const ExploitBand band :
         {ExploitBand::Move, ExploitBand::Item, ExploitBand::Lock, ExploitBand::Crew}) {
        Combat c = pick(band);
        CHECK((c.player().health == 540) == (band == ExploitBand::Item));
        CHECK((c.takeCommittedItem() != nullptr) == (band == ExploitBand::Item));
        CHECK((c.player().moves[1] == &kJab) == (band == ExploitBand::Lock));
        CHECK((c.player().crewExploit.charges == 3) == (band == ExploitBand::Crew));
    }
}

// Whoever stands in the middle gets the other side's stacked Power as well as its walls.
void test_the_middle_copies_a_stacked_attack() {
    MoveDef lock = attack(10);
    lock.stackPowerPct = 5;
    lock.stackPowerCap = 20;
    const Setup watched = [](Combatant&, Combatant& t) {
        t.crewExploit.kind = CrewExploitKind::MirrorEnemyBuffs;
    };
    CHECK(swing(lock, watched).enemy().stackPowerBonus == 5);
    CHECK(swing(lock).enemy().stackPowerBonus == 0);
}

// A Combat begun again is a new fight: same seed, same fight, whatever it held before.
void test_a_combat_begun_again_keeps_nothing() {
    const MoveDef jab = attack(7);
    Combatant a = fighter(jab, 12), b = fighter(jab, 10);
    a.maxHealth = b.maxHealth = 5000;
    const auto play = [&](Combat& c) {
        c.begin(a, b, {Combat::Stakes::Safe, 9});
        CHECK(c.player().health == 5000 && c.streakCount() == 0 && c.strikeCount() == 0);
        CHECK(!c.lastMoveName()[0] && c.lastDamage() == 0 && !c.lastWasStrike());
        int turns = 0;
        for (; c.outcome() == Combat::Outcome::Ongoing; ++turns) c.step();
        return turns;
    };
    Combat c;
    CHECK(play(c) == kCombatTurnCap && play(c) == kCombatTurnCap);
}

// The side with fewer points in Speed is paid for them at the bell.
void test_the_bell_settles_the_speed_rivalry() {
    Combatant a = fighter(kIdle, 10), b = fighter(kIdle, 10);
    a.speedPoints = 20;
    b.speedPoints = 40;
    Combat c;
    c.begin(a, b, {Combat::Stakes::Safe, 1});
    applySpeedRivalry(a, b);
    CHECK(a.speed != 10 || b.speed != 10);
    CHECK(c.player().speed == a.speed && c.enemy().speed == b.speed);
}
