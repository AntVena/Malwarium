// test_turn_phases.cpp: native gates for a turn around its swing: the ticks that open it,
// how it picks and commits a cast, what a Defend lays down, and who is dealt the next one.
#include "test_gates.h"

#include <algorithm>
#include <set>
#include <utility>

#include "bare_fight.h"
#include "core/model/combat_enemy.h"
#include "core/model/combat_factory.h"
#include "core/model/sim_dummy.h"
#include "core/model/level_curves.h"

namespace {

MoveDef defend(int power) {
    MoveDef m = kIdle;
    m.power = power;
    return m;
}

// A Defend row of the Cipher track: a brace that hardens up to `cap`.
MoveDef cipher(int brace, int cap) {
    MoveDef m = defend(brace);
    m.hardenCap = cap;
    return m;
}

// The far side's Backdoor stands open. A Combat sets the marks from the mod as it begins.
const Setup kOpenDoor = [](Combatant&, Combatant& t) {
    t.linePassives = linePassives(LinePassive::Backdoor);
    t.mods.arm(ModEffect::BackdoorFoothold, kBackdoorMarks);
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
    MoveDef mend = defend(0);
    mend.bubbleMendPct = 50;
    CHECK(swing(mend, copied).enemy().shieldHp ==
          kPhishBubbleByStage[stageIndex(Stage::Daemon)] / 2);

    // A row that spawns braces only when no body comes of it: off the line, or a full board.
    MoveDef squat = defend(10);
    squat.replicaSpawn = 1;
    squat.replicaHealthPct = 20;
    const Combat stranger = swing(squat);
    CHECK(stranger.player().guard == 10 && stranger.player().wormReplicaCount == 0);
    const Setup worm = [](Combatant& a, Combatant&) {
        a.linePassives = linePassives(LinePassive::Replication);
    };
    CHECK(swing(squat, worm).player().guard == 0);
    CHECK(swing(defend(10), worm).player().guard == 10);   // an ordinary brace is still one
    const Combat crowded = swing(squat, worm, 4);   // a cast and a spread a turn
    CHECK(crowded.player().wormReplicaCount == kWormReplicaSlots);
    CHECK(crowded.player().guard == 10);

    CHECK(swing(defend(10), worm, 3).player().wormReplicaCount == 0);   // nothing to spread from
}

// What no hit has used of a Cipher brace becomes DEF at its caster's next turn. It is as thick
// as its caster's POWER, so a held ransom thickens it. A plain brace goes by Defense and never does.
void test_an_unused_cipher_brace_hardens() {
    const MoveDef row = cipher(10, 100);
    CHECK(swing(row).player().stackDefenseBonus == 0 && swing(row).player().guard == 10);
    CHECK(swing(row, nullptr, 2).player().stackDefenseBonus == 10);
    const Setup mean = [](Combatant& a, Combatant&) { a.powerMultPct = 300; };
    CHECK(swing(row, mean, 2).player().stackDefenseBonus == 30);
    CHECK(swing(defend(10), mean).player().guard == 10);
    CHECK(swing(row, [](Combatant& a, Combatant&) { a.defenseMultPct = 300; }).player().guard == 10);
    CHECK(swing(row, [](Combatant& a, Combatant&) {
        a.stage = Stage::Daemon;
        a.ransomPool = 100;
        a.ransomTurnsLeft = 9;
    }).player().guard == 10 * (100 + kRansomBracePowerPctByStage[3]) / 100);
    const Combat braced = swing(row, [](Combatant& a, Combatant&) { a.guard = 30; }, 2);
    CHECK(braced.player().stackDefenseBonus == 10 && braced.player().guard == 40);
    // A brace a hit has eaten into hardens by what is left of it.
    const auto eaten = [&](int hit) {
        static MoveDef blow;
        blow = attack(hit);
        Combat c;
        c.begin(fighter(row, 10), fighter(blow, 10), {Combat::Stakes::Safe, 5});
        while (!c.playerTurnNext()) c.step();
        for (int mine = 0; mine < 2; c.step()) mine += c.playerTurnNext();
        return c.player().stackDefenseBonus;
    };
    CHECK(eaten(50) == 0);
}

// Collecting: both sides take the pool through the DEF they have by then. The rival pays first, and
// a brace answers a swing and not a bill.
void test_a_collected_ransom_costs_both_sides() {
    const auto collect = [](Setup more) {
        Combatant a = fighter(kIdle, 1000), t = fighter(kIdle, 1);
        a.ransomPool = 100;
        a.ransomTurnsLeft = 1;
        more(a, t);
        Combat c;
        c.begin(a, t, {Combat::Stakes::Safe, 5, Combat::Opener::BySpeed, a.health});
        c.step();
        return c;
    };
    const Combat even = collect([](Combatant&, Combatant&) {});
    CHECK(even.enemy().health == kBody - 100 && even.player().health == kBody - 100);
    CHECK(even.lastDamage() == 100 && even.lastBacklash().cost == 100);
    const Combat hard = collect([](Combatant& a, Combatant& t) {
        a.stackDefenseBonus = 100;
        a.guard = t.guard = 500;
    });
    // What the pet's own armour turned away, the rival paid on top.
    CHECK(hard.player().health == kBody - 50 && hard.enemy().health == kBody - 150);
    CHECK(collect([](Combatant&, Combatant& t) { t.defense = 100; }).enemy().health == kBody - 50);
    // A Cipher brace left up hardens in time for it.
    CHECK(collect([](Combatant& a, Combatant&) {
        a.guard = 50;
        a.hardening = {50, 100};
    }).player().health == kBody - defendedDamage(100, 50));
    // The rival it drops never makes the pet pay.
    const Combat won = collect([](Combatant&, Combatant& t) { t.maxHealth = t.health = 50; });
    CHECK(won.outcome() == Combat::Outcome::Win && won.player().health == kBody);

    // An attack that collects early takes its share now, and spends the pool.
    MoveDef early = attack(10);
    early.ransomCashPct = 50;
    const Combat c = swing(early, [](Combatant& a, Combatant&) {
        a.stage = Stage::BootSector;   // which works nothing up
        a.ransomPool = 100;
        a.ransomTurnsLeft = 3;
    });
    CHECK(c.enemy().health == kBody - 60 && c.lastDamage() == 60);
    CHECK(c.player().health == kBody - 50 && c.player().ransomPool == 0);
}

// A new ransom holds one of the rival's tricks with the hit, and nobody has the use of it until it
// is collected. An honest kit loses nothing, and neither does a pet's only move.
void test_a_ransom_holds_a_trick() {
    static const MoveDef honest = attack(10);
    static MoveDef rot = attack(10);
    rot.dotDamage = 1;
    rot.dotTurns = 1;
    const auto fight = [](std::vector<const MoveDef*> kit) {
        Combatant holder = fighter(kIdle, 100), rival = fighter(honest, 100);
        holder.linePassives = linePassives(LinePassive::RansomNote);
        holder.stage = Stage::BootSector;                 // which arms no more by itself
        holder.ransomArmed = true;
        rival.chainFollow.assign(kit.size(), nullptr);
        rival.moves = std::move(kit);
        Combat c;
        c.begin(rival, holder, {Combat::Stakes::Safe, 5});
        c.step();
        CHECK(c.enemy().ransomPool > 0);
        return c;
    };
    CHECK(fight({&honest, &honest}).player().heldMoves == 0);
    CHECK(fight({&rot}).player().heldMoves == 0);

    Combat c = fight({&honest, &rot, &honest});
    CHECK(c.player().heldMoves == 2u && c.lastProvoked().held[0] == &rot);
    c.openPicker();
    const ExploitPicker& picker = c.picker();
    for (int i = 0; i < 3; ++i) CHECK(picker.legible(i) == (i != 1));
    c.picker().close();
    while (c.enemy().ransomPool > 0) {
        c.step();
        if (c.enemy().ransomPool > 0 && c.lastByPlayer()) CHECK(c.player().lastMoveIdx != 1);
    }
    CHECK(c.player().heldMoves == 0);                  // paid, and handed back

    // With one move left it is cast twice running.
    c = fight({&rot, &honest});
    for (int i = 0; i < 4; ++i) {
        c.step();
        if (c.lastByPlayer() && c.enemy().ransomPool > 0) CHECK(c.player().lastMoveIdx == 1);
    }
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

    // It throws back its share and what the wall kept off, through what armour the striker has
    // built. A cast with no damage in it does not set it off.
    static MoveDef kMirror = kIdle;
    kMirror.trapArm = 1;
    kMirror.trapReflectPct = 40;
    const Setup trapped = [](Combatant&, Combatant& t) {
        t.trojanTrapCount = 1;
        t.trojanTraps[0] = &kMirror;
    };
    const Combat sprung = swing(attack(100), trapped);
    CHECK(sprung.enemy().health == kBody - 60 && sprung.player().health == kBody - 40);
    CHECK(sprung.lastBacklash().from == Backlash::From::Trap && sprung.lastBacklash().cost == 40);
    CHECK(sprung.enemy().backdoorMarks == 0);          // only the line keeps count
    CHECK(swing(attack(100), [](Combatant& a2, Combatant& t) {
        t.trojanTrapCount = 1;
        t.trojanTraps[0] = &kMirror;
        t.defense = 100;
        a2.stackDefenseBonus = 100;
    }).player().health == kBody - 35);
    CHECK(swing(attack(0), trapped).enemy().trojanTrapCount == 1);
}

// Three sprung traps, then the striker hits itself and the count starts over.
void test_a_backdoor_turns_the_blow_on_its_maker() {
    static MoveDef kTrap = kIdle;
    kTrap.trapArm = 1;
    static const MoveDef hit = attack(100);
    Combatant a = fighter(hit, 1000), t = fighter(kIdle, 1);
    t.linePassives = linePassives(LinePassive::Backdoor);
    t.trojanTrapCount = kTrojanTrapCap;
    for (const MoveDef*& trap : t.trojanTraps) trap = &kTrap;
    Combat c;
    c.begin(a, t, {Combat::Stakes::Safe, 5});
    for (int i = 1; i <= kBackdoorMarks; ++i) {
        CHECK(!Combat::backdoorOpen(c.enemy()));
        c.step();
        CHECK(c.enemy().backdoorMarks == i);
    }
    CHECK(Combat::backdoorOpen(c.enemy()));
    const int theirs = c.enemy().health, mine = c.player().health;
    c.step();
    CHECK(c.player().health == mine - 100 && c.enemy().health == theirs);
    CHECK(c.lastBacklash().from == Backlash::From::Backdoor && c.lastBacklash().cost == 100);
    CHECK(c.enemy().backdoorMarks == 0);
    c.step();
    CHECK(c.enemy().health < theirs);

    // Its own Power, its own armour, and all the move carries.
    MoveDef nasty = attack(100);
    nasty.lockTurns = 2;
    const Combat hard = swing(nasty, [](Combatant& s, Combatant& o) {
        kOpenDoor(s, o);
        s.powerMultPct = 200;
        s.defense = 100;
    });
    CHECK(hard.player().health == kBody - 100 && hard.player().lockedTurnsLeft == 2);
    // Neither a brace nor a cast with no hit in it is worth the door.
    for (const MoveDef& calm : {defend(10), attack(0)}) {
        const Combat held = swing(calm, kOpenDoor);
        CHECK(held.player().health == kBody && Combat::backdoorOpen(held.enemy()));
    }
    // Ring-0 Shim: the marks it holds are filled again as the door shuts.
    const Combat shim = swing(attack(100), kOpenDoor);
    CHECK(shim.enemy().backdoorMarks == kBackdoorMarks);
}

// An attack takes the armour off before it lands, by its caster's Power, and past bare.
void test_a_strip_bares_the_target_first() {
    MoveDef mv = attack(100);
    mv.stripDefense = 50;
    const Combat c = swing(mv, [](Combatant&, Combatant& t) { t.defense = 50; });
    CHECK(c.enemy().defense == 0 && c.enemy().health == kBody - 100);
    CHECK(swing(mv).enemy().defense == -50);
    CHECK(swing(mv, [](Combatant& a, Combatant&) { a.powerMultPct = 200; }).enemy().defense == -100);
    CHECK(swing(mv, [](Combatant&, Combatant& t) {
        t.crewExploit.kind = CrewExploitKind::ResetStatsAndFloor;
    }).enemy().defense == 0);
    // A hit the ransom holds still bares the pet it was aimed at.
    CHECK(swing(mv, [](Combatant&, Combatant& t) { t.ransomArmed = true; }).enemy().defense == -50);
}

// What sets one trap apart from another: what it takes off the striker, and what it is worth.
void test_a_trap_can_strip_or_count_twice() {
    static MoveDef snare, kill;
    snare = defend(0).armsTrap(0).strips(20);
    kill = defend(0).armsTrap(0).marks(2);
    const Setup snared = [](Combatant& a, Combatant& t) {
        t.linePassives = linePassives(LinePassive::Backdoor);
        t.trojanTraps[t.trojanTrapCount++] = &snare;
        t.powerMultPct = 200;
        a.defense = 0;
    };
    const Combat c = swing(attack(100), snared);
    CHECK(c.player().defense == -40);                     // by its owner's Power
    CHECK(c.enemy().backdoorMarks == 1);                  // bare or not, it is one trap
    const Setup killed = [](Combatant&, Combatant& t) {
        t.linePassives = linePassives(LinePassive::Backdoor);
        t.trojanTraps[t.trojanTrapCount++] = &kill;
        t.trojanTraps[t.trojanTrapCount++] = &kill;
    };
    CHECK(swing(attack(10), killed).enemy().backdoorMarks == 2);
    CHECK(swing(attack(10), killed, 2).enemy().backdoorMarks == kBackdoorMarks);
}

// The further in, the deeper the strip.
void test_a_strip_can_deepen_with_the_marks() {
    const MoveDef deep = attack(10).strips(10, 5);
    CHECK(swing(deep).enemy().defense == -10);
    CHECK(swing(deep, [](Combatant& a, Combatant&) {
        a.linePassives = linePassives(LinePassive::Backdoor);
        a.mods.arm(ModEffect::BackdoorFoothold, 2);
    }).enemy().defense == -20);
}

// A sleeper rots at once, and again with a mark when the rival takes a turn without hitting.
void test_a_sleeper_waits_for_a_quiet_turn() {
    static const MoveDef drop = attack(0).rots(4, 6).waitsForAQuietTurn();
    static MoveDef slow = attack(10);
    slow.channelTurns = 2;
    const auto then = [](const MoveDef& theirs, int stunned, int turns) {
        Combatant a = fighter(drop, 50), t = fighter(theirs, 50);
        a.linePassives = linePassives(LinePassive::Backdoor);
        t.lockedTurnsLeft = stunned;
        Combat c;
        c.begin(a, t, {Combat::Stakes::Safe, 1});
        for (int i = 0; i < turns; ++i) c.step();
        return c;
    };
    CHECK(then(kIdle, 0, 1).enemy().dotPerTurn == 4 && then(kIdle, 0, 1).player().sleeper == &drop);
    static const MoveDef hit = attack(10);
    static const MoveDef rider = attack(0).rots(1, 2);    // an attack with no hit in it
    for (const MoveDef* quiet : {&kIdle, static_cast<const MoveDef*>(&slow), &rider}) {
        const Combat woke = then(*quiet, 0, 2);
        CHECK(woke.lastSleeperWoke().happened && !woke.lastSleeperWoke().onPlayer);
        CHECK(woke.enemy().dotPerTurn == 8 && woke.player().backdoorMarks == 1);
        CHECK(!woke.player().sleeper);
    }
    // One that swings, or had no turn to take, leaves it asleep.
    for (const Combat& c : {then(hit, 0, 2), then(kIdle, 1, 2)}) {
        CHECK(!c.lastSleeperWoke().happened && c.player().sleeper == &drop);
        CHECK(c.player().backdoorMarks == 0 && c.enemy().dotPerTurn == 4);
    }
}

// A strip that finds no armour left is a mark toward the Backdoor, hardened armour included, and
// only for the line that has a door.
void test_a_strip_on_a_bare_rival_marks_the_backdoor() {
    static const MoveDef strip = attack(10).strips(20);
    const Setup trojan = [](Combatant& a, Combatant& t) {
        a.linePassives = linePassives(LinePassive::Backdoor);
        t.defense = 40;
    };
    // Two to bare it, then one mark each.
    for (int turns = 1; turns <= 7; ++turns)
        CHECK(swing(strip, trojan, turns).player().backdoorMarks ==
              std::max(0, std::min(turns - 2, kBackdoorMarks)));
    CHECK(Combat::backdoorOpen(swing(strip, trojan, 5).player()));
    CHECK(swing(strip, [](Combatant& a, Combatant& t) {
        a.linePassives = linePassives(LinePassive::Backdoor);
        t.stackDefenseBonus = 10;
    }).player().backdoorMarks == 0);
    CHECK(swing(strip).player().backdoorMarks == 0);
    CHECK(swing(attack(10), [](Combatant& a, Combatant&) {
        a.linePassives = linePassives(LinePassive::Backdoor);
    }).player().backdoorMarks == 0);
    // Net Neutrality: there is nothing to take off, and nothing gained by trying.
    CHECK(swing(strip, [](Combatant& a, Combatant& t) {
        a.linePassives = linePassives(LinePassive::Backdoor);
        t.crewExploit.kind = CrewExploitKind::ResetStatsAndFloor;
    }).player().backdoorMarks == 0);
}

// Thorns answer a hit that landed; Tripwire pays from its threshold down.
void test_thorns_wait_for_a_landed_hit() {
    CHECK(swing(attack(100), [](Combatant&, Combatant& t) {
        t.mods.arm(ModEffect::Thorns, 9);
        t.shieldHp = 500;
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
}

// ON THE HOOK. The line's own attacks set the hook from behind a bubble and raise the Trust, and the
// rival pays for it at the end of each turn it takes.
void test_a_con_runs_until_it_is_found_out() {
    static const MoveDef lure = attack(10).reelsIn();
    const Setup disguised = [](Combatant& a, Combatant& t) {
        a.linePassives = linePassives(LinePassive::Lure);
        a.shieldHp = 100;
        a.bubbleThickPct = 900;
        a.speed = t.speed = 50;                       // turn about
        a.stage = Stage::Daemon;
    };
    CHECK(swing(lure, disguised).player().trust == 1);
    CHECK(swing(attack(10), disguised, 5).player().trust == 0);   // anybody's hit is no lure
    CHECK(swing(lure, [](Combatant& a, Combatant&) { a.shieldHp = 100; }).player().trust == 0);
    CHECK(swing(lure, [](Combatant& a, Combatant&) {
        a.linePassives = linePassives(LinePassive::Lure);
        a.bubbleBackIn = 9;
    }).player().trust == 0);
    CHECK(swing(attack(0).reelsIn(), disguised).player().trust == 0);   // it has to land

    // A lure a turn, so x1, x2, x3 and x3 again, each of what is left.
    const int step = kPhishTrustPowerPctByStage[stageIndex(Stage::Daemon)];
    int left = 100, got = 100;
    for (int turns = 1; turns <= 5; ++turns) {
        const Combat c = swing(lure, disguised, 2 * turns - 1);
        CHECK(c.enemy().powerMultPct == left && c.player().powerMultPct == got);
        CHECK(c.player().trust == std::min(turns, kPhishTrustMax));
        // What it has won so far makes it take more.
        const int gave = left * ((step * std::min(turns, kPhishTrustMax) * got + 50) / 100) / 100;
        left -= gave;
        got += gave * kStealPowerGainPct / 100;
    }

    // Nobody working it: it goes on paying, and the Trust stays where it was.
    const auto standing = [](int stunned, CrewExploitKind held) {
        Combatant a = fighter(kIdle, 1), t = fighter(kIdle, 100);
        a.linePassives = linePassives(LinePassive::Lure);
        a.shieldHp = 100;
        a.bubbleThickPct = 900;
        a.trust = 2;
        t.lockedTurnsLeft = stunned;
        t.crewExploit.kind = held;
        Combat c;
        c.begin(a, t, {Combat::Stakes::Safe, 1, Combat::Opener::Enemy});
        for (int i = 0; i < 3; ++i) c.step();
        CHECK(c.player().trust == 2);
        return c.enemy().powerMultPct;
    };
    CHECK(standing(0, CrewExploitKind::None) < 100);
    // A turn lost to a stun pays nothing, and neither does a rival that cannot be lowered.
    CHECK(standing(3, CrewExploitKind::None) == 100);
    CHECK(standing(2, CrewExploitKind::None) < 100);
    CHECK(standing(0, CrewExploitKind::ResetStatsAndFloor) == 100);
}

// Vish-Hold: the next handover twice over, if the bubble is still there when it comes.
void test_a_held_line_doubles_one_handover() {
    const auto after = [](int shield, int rivalHit, int stunned, int turns) {
        static MoveDef vish, blow;
        vish = attack(5).doublesTheCon();
        blow = rivalHit ? attack(rivalHit) : kIdle;
        Combatant a = fighter(vish, 50), t = fighter(blow, 50);
        a.linePassives = linePassives(LinePassive::Lure);
        a.shieldHp = shield;
        a.bubbleThickPct = 900;
        t.lockedTurnsLeft = stunned;
        Combat c;
        c.begin(a, t, {Combat::Stakes::Safe, 1});
        for (int i = 0; i < turns; ++i) c.step();
        return c;
    };
    const int step = kPhishTrustPowerPctByStage[stageIndex(Stage::Daemon)];
    CHECK(after(100, 0, 0, 1).player().conDoubled && after(100, 0, 0, 1).player().trust == 1);
    const Combat paid = after(100, 0, 0, 2);
    CHECK(paid.enemy().powerMultPct == 100 - 2 * step && !paid.player().conDoubled);
    // The rival swings first, so breaking the bubble is the answer to it.
    const Combat popped = after(5, 50, 0, 2);
    CHECK(popped.enemy().powerMultPct == 100 && !popped.player().conDoubled);
    // A frozen one has not had its say yet.
    const Combat frozen = after(100, 0, 1, 2);
    CHECK(frozen.enemy().powerMultPct == 100 && frozen.player().conDoubled);
    // Nothing to hide behind, nobody on the line.
    CHECK(!after(0, 0, 0, 1).player().conDoubled || after(0, 0, 0, 1).player().shieldHp > 0);
}

// The bubble breaking ends the con, however it breaks, and gives back nothing.
void test_a_broken_bubble_is_the_con_found_out() {
    const auto struck = [](int shield, int tearDownPct) {
        MoveDef hit = attack(10);
        hit.tearDownPct = tearDownPct;
        Combatant a = fighter(kIdle, 1), t = fighter(hit, 100);
        a.linePassives = linePassives(LinePassive::Lure);
        a.shieldHp = shield;
        a.bubbleThickPct = 900;
        a.trust = 3;
        a.powerMultPct = a.basePowerMultPct = 100;
        Combat c;
        c.begin(a, t, {Combat::Stakes::Safe, 1, Combat::Opener::Enemy});
        c.step();
        // It swings before it pays, so a con it breaks costs it nothing.
        CHECK((c.player().powerMultPct > 100) == (c.player().trust > 0));
        CHECK(c.lastFoundOut().happened == (c.player().trust == 0));
        if (c.lastFoundOut().happened) CHECK(c.lastFoundOut().onPlayer);
        CHECK(!c.lastFoundOut().covered);
        return c;
    };
    CHECK(struck(100, 0).player().trust == 3);
    // Soaked whole, and the bubble broken by it.
    CHECK(struck(10, 0).player().trust == 0 && struck(10, 0).lastDamage() == 0);
    CHECK(struck(4, 0).player().trust == 0);
    CHECK(struck(100, 100).player().trust == 0);
    Combat c = struck(10, 0);
    c.step();
    CHECK(!c.lastFoundOut().happened);                 // told once
}

// Somebody else takes the blame, once: a Trust goes and the rest waits for the next bubble, worth
// nothing until it is up.
void test_a_covered_con_outlives_its_bubble() {
    MoveDef hit = attack(10);
    Combatant a = fighter(kIdle, 100), t = fighter(hit, 100);
    a.linePassives = linePassives(LinePassive::Lure);
    a.shieldHp = 5;
    a.trust = 3;
    a.conCovered = true;
    Combat c;
    c.begin(a, t, {Combat::Stakes::Safe, 1, Combat::Opener::Enemy});
    c.step();
    CHECK(c.lastFoundOut().happened && c.lastFoundOut().covered);
    CHECK(c.player().trust == 2 && c.player().liveTrust() == 0 && !c.player().conCovered);
    const int power = c.enemy().powerMultPct;
    c.step();
    c.step();
    CHECK(c.player().shieldHp == 0 && c.enemy().powerMultPct == power && c.player().trust == 2);
    while (c.player().shieldHp == 0) c.step();
    CHECK(c.player().liveTrust() == 2);
    c.step();
    CHECK(c.enemy().powerMultPct < power);                // and it goes on from there
}

// A poisoned bubble rots whoever strikes it, the same however hard and however often.
void test_a_poisoned_bubble_rots_the_striker() {
    static MoveDef hit = attack(10);
    const auto rot = [](int power, int faraday, int strikes) {
        hit = attack(power);
        Combatant a = fighter(hit, 1000), t = fighter(kIdle, 1);
        t.shieldHp = 500;
        t.bubbleDot = 5;
        t.bubbleDotTurns = 3;
        if (faraday) a.mods.arm(ModEffect::FaradayCut, faraday);
        Combat c;
        c.begin(a, t, {Combat::Stakes::Safe, 1});
        for (int i = 0; i < strikes; ++i) c.step();
        return c.player().dotPerTurn;
    };
    CHECK(rot(10, 0, 1) == 5 && rot(90, 0, 1) == 5 && rot(10, 0, 4) == 5);
    CHECK(rot(10, 100, 1) == 0 && rot(0, 0, 1) == 0);
}

// Power is worth having and not worth starting with: what the fight won counts whole.
void test_a_con_is_worth_what_the_power_behind_it_was_won_at() {
    Combatant c = fighter(kIdle, 1);
    c.powerMultPct = c.basePowerMultPct = 100;
    CHECK(conTakes(c, 10) == 10);
    c.powerMultPct = 150;                                 // won
    CHECK(conTakes(c, 10) == 15);
    c.basePowerMultPct = 150;                             // walked in with
    CHECK(conTakes(c, 10) > 10 && conTakes(c, 10) < 13);
    c.powerMultPct = 0;                                   // stripped bare, it still takes something
    CHECK(conTakes(c, 10) == 10 * kStealPowerFloorPct / 100);
    c = fighter(kIdle, 1);
    c.trust = 3;
    CHECK(conTakes(c, 10) == 10);                         // no bubble, no con
    c.shieldHp = c.wholeBubble();
    CHECK(conTakes(c, 10) == 30);
    ++c.shieldHp;                                         // too safe to be paid
    CHECK(c.liveTrust() == 0 && conTakes(c, 10) == 10 && c.trust == 3);
}

// Trust multiplies what a lure takes, and nothing else's theft. The Rod needs a hook to pull on.
void test_a_lure_reels_by_trust() {
    const auto taken = [](int trust, bool lure, int rod) {
        MoveDef mv = attack(1);
        mv.stealsMaxHealth(4);
        if (lure) mv.reelsIn();
        Combatant a = fighter(mv, 1000), t = fighter(kIdle, 1);
        a.linePassives = linePassives(LinePassive::Lure);
        a.shieldHp = 100;
        a.bubbleThickPct = 900;
        a.trust = trust;
        if (rod) a.mods.arm(ModEffect::StealAmplifyPct, rod);
        Combat c;
        c.begin(a, t, {Combat::Stakes::Safe, 1});
        c.step();
        return kBody - c.enemy().maxHealth;
    };
    const int share = kBody * 4 / 100;
    CHECK(taken(0, true, 0) == share && taken(1, true, 0) == share);
    CHECK(taken(2, true, 0) == 2 * share && taken(3, true, 0) == 3 * share);
    CHECK(taken(3, false, 0) == share);
    CHECK(taken(0, true, 50) == share && taken(2, true, 50) == 3 * share);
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

// A channel charges, lands and starts over; a Backdoor waits for the blow and not the wind-up.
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
    CHECK(swing(slow, kOpenDoor).player().health == kBody);
    const Combat turned = swing(slow, kOpenDoor, 2);
    CHECK(turned.enemy().health == kBody && turned.player().health == kBody - 100);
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
    // A move that backfired counts as used, so the next turn plays the other one.
    MoveDef first = attack(1), second = attack(1);
    Combatant robbed = fighter(first, 1000), trojan = fighter(kIdle, 1);
    robbed.moves = {&first, &second};
    kOpenDoor(robbed, trojan);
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
    squat.replicaSpawn = 1;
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

// How turns are dealt: by live speed, and never none.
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
    CHECK(playerTurns([](Combatant& a, Combatant& t) { a.speed = 0, t.speed = 3; }, 60) == 10);
    CHECK(playerTurns([](Combatant& a, Combatant& t) { a.speed = 3, t.speed = 0; }, 60) == 50);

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
}

// A worm spreads by itself, as long as something is left to spread from.
void test_a_swarm_grows_by_what_it_last_made() {
    static MoveDef row = attack(10);
    row.replicaSpawn = 1;
    row.replicaPowerPct = 50;
    const Setup seeded = [](Combatant& a, Combatant&) {
        a.linePassives = linePassives(LinePassive::Replication);
        a.wormReplicas[a.wormReplicaCount++] = {true, 5, 5, 0};
        a.swarmRow = &row;
    };
    const Combat c = swing(defend(1), seeded);
    CHECK(c.player().wormReplicaCount == 2 && !c.player().wormReplicas[1].defender);
    CHECK(swing(defend(1), seeded, 9).player().wormReplicaCount == kWormReplicaSlots);
    // Stunned, it spreads all the same. Off the line, or with none left, it does not.
    CHECK(swing(defend(1), [](Combatant& a, Combatant&) {
        a.linePassives = linePassives(LinePassive::Replication);
        a.wormReplicas[a.wormReplicaCount++] = {true, 5, 5, 0};
        a.swarmRow = &row;
        a.lockedTurnsLeft = 1;
    }).player().wormReplicaCount == 2);
    CHECK(swing(defend(1), [](Combatant& a, Combatant&) {
        a.wormReplicas[a.wormReplicaCount++] = {true, 5, 5, 0};
        a.swarmRow = &row;
    }).player().wormReplicaCount == 1);
    CHECK(swing(defend(1), [](Combatant& a, Combatant&) {
        a.linePassives = linePassives(LinePassive::Replication);
        a.swarmRow = &row;
    }).player().wormReplicaCount == 0);
}

// Shared Resources: each attacker on the rival slows it, a defender does not, and one swatted gives
// the speed back.
void test_a_speed_lead_pays_its_square() {
    const auto turnsPerRivalTurn = [](float mine, float theirs) {
        const Pace p = turnPace(fighter(kIdle, mine), fighter(kIdle, theirs));
        return p.a / p.b;
    };
    const auto near = [](float got, float want) { return std::fabs(got - want) < 0.01f; };
    CHECK(near(turnsPerRivalTurn(20, 20), 1));
    CHECK(near(turnsPerRivalTurn(13, 10), 1.09f));
    CHECK(near(turnsPerRivalTurn(20, 10), 2));
    CHECK(near(turnsPerRivalTurn(30, 10), 5));
    CHECK(near(turnsPerRivalTurn(10, 30), 0.2f));
    CHECK(near(turnsPerRivalTurn(90, 1), kSpeedTurnsMax));

    // However far ahead, the slower is still dealt its turn.
    Combat c;
    c.begin(fighter(kIdle, 90), fighter(kIdle, 15), {Combat::Stakes::Safe, 1});
    int theirs = 0;
    for (int i = 0; i < 110; ++i) {
        c.step();
        theirs += !c.lastByPlayer();
    }
    CHECK(theirs >= 9 && theirs <= 11);
}

// A bubble takes what comes back at the pet, and what comes due, as it takes a hit. Corruption it
// does not touch.
void test_a_bubble_soaks_what_comes_back_but_not_rot() {
    const MoveDef blow = attack(100);
    MoveDef trap = kIdle;
    trap.trapReflectPct = 50;
    const auto struck = [&](int bubble, auto&& arrange) {
        Combatant a = fighter(blow, 100), t = fighter(kIdle, 1);
        a.shieldHp = bubble;
        arrange(a, t);
        Combat c;
        c.begin(a, t, {Combat::Stakes::Safe, 1});
        c.step();
        return c;
    };
    const auto spared = [&](auto&& arrange) {
        const Combat open = struck(0, arrange), hidden = struck(1000, arrange);
        const int cost = open.player().maxHealth - open.player().health;
        CHECK(cost > 0);
        CHECK(hidden.player().shieldHp == 1000 - cost);
        return hidden.player().health == hidden.player().maxHealth;
    };
    CHECK(spared([&](Combatant&, Combatant& t) { t.trojanTraps[t.trojanTrapCount++] = &trap; }));
    CHECK(spared([](Combatant&, Combatant& t) {
        t.stage = Stage::Daemon;
        for (WormReplica& r : t.wormReplicas) r = {true, 500, 500, 0};
        t.wormReplicaCount = kWormReplicaSlots;
    }));
    CHECK(spared([](Combatant&, Combatant& t) { t.mods.arm(ModEffect::Thorns, 4); }));

    const Combat rot = struck(1000, [](Combatant& a, Combatant&) {
        a.dotPerTurn = 7;
        a.dotTurnsLeft = 3;
    });
    CHECK(rot.player().shieldHp == 1000 && rot.player().health == rot.player().maxHealth - 7);
}

void test_attackers_clog_the_rival() {
    const auto clogged = [](int attackers, int defenders, bool floored) {
        Combatant a = fighter(kIdle, 100), t = fighter(kIdle, 100);
        for (int i = 0; i < attackers + defenders; ++i)
            a.wormReplicas[a.wormReplicaCount++] = {i >= attackers, 5, 5, 0};
        if (floored) t.crewExploit.kind = CrewExploitKind::ResetStatsAndFloor;
        Combat c;
        c.begin(a, t, {Combat::Stakes::Safe, 1});
        CHECK(c.enemy().speed == 100 && c.player().clogPct == 0);
        return c.enemy().clogPct;
    };
    CHECK(clogged(0, 3, false) == 0);
    CHECK(clogged(2, 1, false) == 2 * kWormClogPct);
    CHECK(clogged(2, 0, true) == 0);
    CHECK(kWormClogPct * kWormReplicaSlots <= kWormClogMaxPct);   // plain ones all count

    Combatant c;
    c.speed = 50;
    c.clogPct = 40;
    CHECK(c.liveSpeed() == 30 && effectiveSpeed(c) == 50);
    // A share of its turns, whoever is faster, and not of a lead that squaring would shrink.
    Combatant rival = fighter(kIdle, 40);
    const Pace clear = turnPace(fighter(kIdle, 50), rival), slowed = turnPace(c, rival);
    CHECK(std::fabs(slowed.a - clear.a * 0.6f) < 0.01f && slowed.b == clear.b);

    // Turns follow: a full swarm of attackers costs a level rival a share of its own.
    Combatant a = fighter(kIdle, 100), t = fighter(kIdle, 100);
    for (; a.wormReplicaCount < kWormReplicaSlots; ++a.wormReplicaCount)
        a.wormReplicas[a.wormReplicaCount] = {false, 5, 5, 0};
    Combat f;
    f.begin(a, t, {Combat::Stakes::Safe, 1});
    int theirs = 0;
    for (int i = 0; i < 60; ++i) {
        f.step();
        theirs += !f.lastByPlayer();
    }
    CHECK(theirs > 15 && theirs < 27);
}

// A cast can make a held ransom bigger, or hold one a turn longer, and never the same one twice.
void test_a_cast_can_work_the_ransom() {
    const Setup held = [](Combatant& a, Combatant&) {
        a.linePassives = linePassives(LinePassive::RansomNote);
        a.ransomPool = 100;
        a.ransomTurnsLeft = 3;
    };
    const Setup none = [](Combatant& a, Combatant&) {
        a.linePassives = linePassives(LinePassive::RansomNote);
    };
    CHECK(swing(defend(0), held).player().ransomPool == 100);
    CHECK(swing(defend(0).raisesRansom(25), held).player().ransomPool == 125);
    CHECK(swing(defend(0).raisesRansom(25), none).player().ransomPool == 0);

    // The turn itself counts one off, and the stretch gives it back.
    const MoveDef longer = defend(0).holdsRansomLonger();
    CHECK(swing(defend(0), held).player().ransomTurnsLeft == 2);
    CHECK(swing(longer, held).player().ransomTurnsLeft == 3);
    // Cast every turn, it still comes due: one turn late, and the next can be stretched again.
    const auto collectedOn = [](const MoveDef& mv) {
        Combatant a = fighter(mv, 50), t = fighter(kIdle, 50);
        a.linePassives = linePassives(LinePassive::RansomNote);
        a.ransomPool = 100;
        a.ransomTurnsLeft = 3;
        Combat c;
        c.begin(a, t, {Combat::Stakes::Safe, 1});
        int turns = 0;
        while (c.player().ransomPool > 0 && turns < 20) {
            c.step();
            turns += c.lastByPlayer();
        }
        CHECK(!c.player().ransomStretched);
        return turns;
    };
    CHECK(collectedOn(defend(0)) == 3 && collectedOn(longer) == 4);

    // Before there is one, it waits for the next.
    static MoveDef early, blow;
    early = defend(0).armsTheRansom().holdsRansomLonger();
    blow = attack(10);
    Combatant a = fighter(early, 50), t = fighter(blow, 50);
    a.linePassives = linePassives(LinePassive::RansomNote);
    Combat c;
    c.begin(a, t, {Combat::Stakes::Safe, 1});
    c.step();
    c.step();
    CHECK(c.player().ransomPool == 10 && c.player().ransomTurnsLeft == kRansomHoldTurns + 1);
    // Off the line it is nothing.
    CHECK(!swing(longer).player().ransomStretched);
}

// What a line's mods give it on top of their number. Each adds to what the line already has.
void test_a_line_mod_adds_to_its_line() {
    static const MoveDef lure = attack(10).reelsIn(), hook = attack(10).gainsTrust(1);
    const auto phisher = [](Combatant& a) {
        a.linePassives = linePassives(LinePassive::Lure);
        a.bubbleThickPct = 900;
    };
    const Setup whale = [](Combatant& a, Combatant&) {
        a.linePassives = linePassives(LinePassive::Lure);
        a.bubbleThickPct = 900;
        a.mods.arm(ModEffect::FirstHookTrust, 1);
    };
    CHECK(swing(lure, whale).player().trust == 2);          // one, and one more
    CHECK(swing(hook, whale).player().trust == 3);          // on top of the move's own

    // And the catch: a share of max Health, once.
    const Combat landed = swing(lure, [](Combatant& a, Combatant&) {
        a.linePassives = linePassives(LinePassive::Lure);
        a.bubbleThickPct = 900;
        a.mods.arm(ModEffect::FirstHookTrust, 1, 12);
    }, 2);
    CHECK(landed.enemy().maxHealth == kBody * 88 / 100);
    CHECK(landed.player().maxHealth == kBody * 112 / 100);

    // The bubble that breaks takes the whole blow with it, and the next blow lands.
    const auto popped = [&](bool page, int blows) {
        static const MoveDef blow = attack(500);
        Combatant a = fighter(blow, 1000), t = fighter(kIdle, 1);
        phisher(t);
        t.bubbleThickPct = 0;
        if (page) t.mods.arm(ModEffect::BubbleNoSpill, 1);
        Combat c;
        c.begin(a, t, {Combat::Stakes::Safe, 1, Combat::Opener::BySpeed, a.health});
        for (int i = 0; i < blows; ++i) c.step();
        CHECK(c.enemy().shieldHp <= 0);
        return kBody - c.enemy().health;
    };
    CHECK(popped(false, 1) > 0 && popped(true, 1) == 0 && popped(true, 2) > 0);

    // A bubble that grows back: on top of what the con kept, and never the first of the fight.
    const auto regrown = [&](int trust, int backIn) {
        Combatant a = fighter(kIdle, 50), t = fighter(kIdle, 50);
        phisher(a);
        a.trust = trust;
        a.shieldHp = 0;
        a.mods.arm(ModEffect::RegrownTrust, 1);
        Combat c;
        a.bubbleBackIn = backIn;
        c.begin(a, t, {Combat::Stakes::Safe, 1});
        return c.player();
    };
    CHECK(regrown(0, 0).trust == 0 && regrown(0, 0).shieldHp > 0);
    CHECK(regrown(0, 1).trust == 1 && regrown(2, 1).trust == 3);
    CHECK(regrown(3, 1).trust == kPhishTrustMax);

    // The rod counts on what is handed over, as well as on a lure.
    const auto handed = [&](int rod) {
        Combatant a = fighter(kIdle, 50), t = fighter(kIdle, 100);
        phisher(a);
        a.trust = 2;
        a.stage = Stage::Daemon;
        if (rod) a.mods.arm(ModEffect::StealAmplifyPct, rod);
        Combat c;
        c.begin(a, t, {Combat::Stakes::Safe, 1, Combat::Opener::Enemy});
        c.step();
        return 100 - c.enemy().powerMultPct;
    };
    CHECK(handed(0) > 0 && handed(100) == 2 * handed(0));
    const auto healthHanded = [&](int trust, bool doubled) {
        Combatant a = fighter(kIdle, 50), t = fighter(kIdle, 100);
        phisher(a);
        a.trust = trust;
        a.conDoubled = doubled;
        a.mods.arm(ModEffect::HandoverMaxHealthPct, 2);
        Combat c;
        c.begin(a, t, {Combat::Stakes::Safe, 1, Combat::Opener::Enemy});
        c.step();
        return kBody - c.enemy().maxHealth;
    };
    CHECK(healthHanded(0, false) == 0 && healthHanded(1, false) == 20);
    CHECK(healthHanded(3, false) == 60 && healthHanded(3, true) == 120);

    const MoveDef strip = attack(10).strips(10);
    CHECK(swing(strip, [](Combatant& a, Combatant&) {
        a.mods.arm(ModEffect::DeeperStrips, 5);
    }).enemy().defense == swing(strip).enemy().defense - 5);

    // Thorns on a hit a copy took, for a worm with the mod for it.
    const auto pricked = [](bool copies) {
        static const MoveDef hit = attack(10);
        Combatant a = fighter(hit, 1000), t = fighter(kIdle, 1);
        t.linePassives = linePassives(LinePassive::Replication);
        for (; t.wormReplicaCount < kWormReplicaSlots; ++t.wormReplicaCount)
            t.wormReplicas[t.wormReplicaCount] = {false, 99, 99, 0};
        t.mods.arm(ModEffect::Thorns, 7);
        if (copies) t.mods.arm(ModEffect::CopyThorns, 1);
        int cost = -1;
        for (uint32_t seed = 1; seed < 40 && cost < 0; ++seed) {
            Combat c;
            c.begin(a, t, {Combat::Stakes::Safe, seed});
            c.step();
            if (c.lastSwarmed()) cost = c.player().maxHealth - c.player().health;
        }
        return cost;
    };
    CHECK(pricked(false) == 0 && pricked(true) == 7);
}

// What a line's mods put down before anybody has moved, and only for that line.
void test_a_line_mod_sets_out_at_the_bell() {
    const ContentRegistry r = ContentRegistry::embedded();
    const auto opening = [&](const char* line, const char* mod) {
        Combatant p = mkCombatant(r, "P", 300, 10, {"quick_jab"});
        p.setLine(r, line);
        fitCopiedMod(p, *r.mod(mod));
        Combat c;
        c.begin(p, mkCombatant(r, "E", 300, 10, {"checksum_guard"}), {Combat::Stakes::Safe, 1});
        return c.player();
    };
    CHECK(opening("trojan", "autorun_stub").trojanTrapCount == 1);
    CHECK(opening("worm", "autorun_stub").trojanTrapCount == 0);
    const Combatant worm = opening("worm", "mass_mailer");
    CHECK(worm.wormReplicaCount == 1 && !worm.wormReplicas[0].defender && worm.swarmRow);
    CHECK(worm.wormReplicas[0].attack == wormAttackerDamage(worm, 8, 60));
    CHECK(opening("trojan", "mass_mailer").wormReplicaCount == 0);
    CHECK(opening("phishing", "lure_page").bubbleSooner == 1);
    CHECK(opening("worm", "lure_page").bubbleSooner == 0);
    CHECK(opening("phishing", "phishing_rod").mods.mag(ModEffect::HandoverMaxHealthPct) > 0);

    // Entropy Seed teaches out of the hand this fight dealt, and each lesson pays.
    const auto morph = [&](bool seed) {
        Combatant p = mkCombatant(r, "P", 300, 10, {"instruction_swap"});
        p.creature = r.creature("cuttlefork");
        p.setLine(r, "metamorphic");
        p.stage = Stage::Script;
        buildWildPools(r, p, p.stage);
        if (seed) fitCopiedMod(p, *r.mod("entropy_seed"));
        Combat c;
        c.begin(p, mkCombatant(r, "E", 300, 10, {"checksum_guard"}), {Combat::Stakes::Safe, 1});
        return c.player();
    };
    const Combatant seeded = morph(true);
    CHECK(morph(false).absorbedCount == 0 && seeded.absorbedCount > 1);
    for (int i = 0; i < seeded.absorbedCount; ++i) {
        const WildPool& pool = seeded.wildPools[0];
        CHECK(!seeded.absorbed[i]->line);
        CHECK(std::find(pool.rows.begin(), pool.rows.begin() + pool.hand, seeded.absorbed[i]) !=
              pool.rows.begin() + pool.hand);
    }
}

// Ransom Locker: a second trick goes with the first, and there is always a move left to make.
void test_a_ransom_can_lock_two_tricks() {
    static const MoveDef honest = attack(10), rot = attack(10).rots(1, 1), sap = attack(10).strips(1);
    const auto locked = [](std::vector<const MoveDef*> kit, int more) {
        Combatant holder = fighter(kIdle, 100), rival = fighter(honest, 100);
        holder.linePassives = linePassives(LinePassive::RansomNote);
        holder.stage = Stage::BootSector;
        holder.ransomArmed = true;
        if (more) holder.mods.arm(ModEffect::MoreLockedTricks, more);
        rival.chainFollow.assign(kit.size(), nullptr);
        rival.moves = std::move(kit);
        Combat c;
        c.begin(rival, holder, {Combat::Stakes::Safe, 5});
        c.step();
        CHECK(c.lastProvoked().happened && !c.lastProvoked().held[1] == (c.player().heldCount() < 2));
        return c;
    };
    CHECK(locked({&honest, &rot, &sap}, 0).player().heldCount() == 1);
    CHECK(locked({&honest, &rot, &sap}, 1).player().heldMoves == 6u);
    CHECK(locked({&honest, &rot, &honest}, 1).player().heldCount() == 1);
    CHECK(locked({&rot, &sap}, 1).player().heldCount() == 1);
    Combat c = locked({&honest, &rot, &sap}, 1);
    while (c.enemy().ransomPool > 0) c.step();
    CHECK(c.player().heldCount() == 0);
}

// What the line's moves do with the copies already standing.
void test_a_cast_can_work_the_swarm() {
    // Two attackers, one of them hurt, and a wounded defender.
    const Setup three = [](Combatant& a, Combatant&) {
        a.linePassives = linePassives(LinePassive::Replication);
        a.wormReplicas[a.wormReplicaCount++] = {false, 10, 10, 0};
        a.wormReplicas[a.wormReplicaCount++] = {false, 4, 10, 0};
        a.wormReplicas[a.wormReplicaCount++] = {true, 10, 40, 0};
    };
    // More for each copy of either kind, and nothing extra with none.
    CHECK(swing(attack(10).hitsPerCopy(3)).enemy().health == kBody - 10);
    CHECK(swing(attack(10).hitsPerCopy(3), three).enemy().health == kBody - 19);
    CHECK(swing(attack(0).rots(3, 6).rotsPerCopy(1)).enemy().dotPerTurn == 3);
    CHECK(swing(attack(0).rots(3, 6).rotsPerCopy(1), three).enemy().dotPerTurn == 6);

    // A share of each one's own Health, and never past it.
    const Combat mended = swing(defend(0).mendsCopies(50), three);
    CHECK(mended.player().wormReplicas[0].health == 10 && mended.player().wormReplicas[1].health == 9);
    CHECK(mended.player().wormReplicas[2].health == 30);

    // Home as defenders with a defender's body, their wounds still on them.
    MoveDef call = defend(0).callsCopiesHome();
    call.replicaHealthPct = 2;
    const Combat home = swing(call, three);
    const int body = wormReplicaHealth(home.player(), 2);
    CHECK(body > 10 && wormReplicaCount(home.player(), ReplicaRole::Defender) == 3);
    CHECK(wormReplicaDamage(home.player()) == 0 && home.enemy().clogPct == 0);
    CHECK(home.player().wormReplicas[0].health == body &&
          home.player().wormReplicas[1].health == body - 6);
    CHECK(home.player().wormReplicas[2].health == 10 && home.player().wormReplicas[2].maxHealth == 40);
}

// A heavy copy slows the rival more, and a swarm of them still leaves it over half its turns.
void test_a_heavy_copy_clogs_harder() {
    const MoveDef heavy = attack(10).spawnsAttacker(50).clogs(13);
    Combatant w = fighter(heavy, 100);
    w.linePassives = linePassives(LinePassive::Replication);
    spawnReplica(w, heavy);
    CHECK(wormClog(w) == 13);
    spawnReplica(w, attack(10).spawnsAttacker(50));
    CHECK(wormClog(w) == 13 + kWormClogPct);
    while (wormHasRoom(w)) spawnReplica(w, heavy);
    CHECK(wormClog(w) == kWormClogMaxPct && kWormClogMaxPct < 50);
}

// A tempo refund shortens the wait, whatever kind of move gives it, and never hands over a turn.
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
    CHECK(playerTurns(attack(1), 50) == playerTurns(kIdle, 50));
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

namespace {

// A pet of `line`, a Daemon wearing `ids`.
Combatant wearer(const ContentRegistry& r, const char* creature, std::vector<const char*> ids) {
    ModSlots worn;
    for (size_t i = 0; i < ids.size(); ++i) worn.setEquipped(static_cast<int>(i), ids[i]);
    return makePlayerCombatant(r, *r.creature(creature), MoveLoadout{}, worn);
}

Combat belled(const Combatant& a, const Combatant& b) {
    Combat c;
    c.begin(a, b, {Combat::Stakes::Safe, 5});
    return c;
}

}  // namespace

// The arena's mods read what the OTHER pet brought, so each is worth nothing against a malbeast.
void test_arena_mods_read_the_other_pet() {
    const ContentRegistry r = ContentRegistry::embedded();
    const Combatant bare = wearer(r, "bruinforce", {});
    const Combatant kitted = wearer(r, "bruinforce", {"tpm_chip", "solid_state_cache"});
    const Combatant wild = makeEnemyCombatant(r, simDummy(0));

    // Dongle Reader: paid per mod they wear.
    const Combatant reader = wearer(r, "bruinforce", {"dongle_reader"});
    const int per = r.mod("dongle_reader")->magnitude;
    CHECK(belled(reader, wild).player().powerMultPct == bare.powerMultPct);
    CHECK(belled(reader, kitted).player().powerMultPct ==
          bare.powerMultPct * (100 + 2 * per) / 100);

    // Modchip: a copy of each, the Health standing, and two of them never copy a copy.
    const Combatant chip = wearer(r, "bruinforce", {"modchip"});
    const Combat copied = belled(chip, kitted);
    CHECK(copied.player().defense == kitted.defense);
    CHECK(copied.player().maxHealth == kitted.maxHealth);
    CHECK(copied.player().health == copied.player().maxHealth);
    CHECK(copied.enemy().maxHealth == kitted.maxHealth);      // and they keep theirs
    CHECK(belled(chip, wild).player().maxHealth == bare.maxHealth);
    CHECK(belled(chip, chip).player().maxHealth == bare.maxHealth);
    // One built for another line is left where it is, and a cap already resolved is not redone.
    CHECK(belled(chip, wearer(r, "bruinforce", {"phishing_rod"}))
              .player().mods.mag(ModEffect::StealAmplifyPct) == 0);
    const Combatant capped = wearer(r, "bruinforce", {"modchip", "ecc_memory"});
    CHECK(belled(capped, capped).player().mods.mag(ModEffect::MaxHitCapPct) ==
          capped.mods.mag(ModEffect::MaxHitCapPct));

    // Signal Jammer: the passive sleeps through exactly its turns, then comes back whole.
    const Combatant jammer = wearer(r, "bruinforce", {"signal_jammer"});
    Combat jammed = belled(kitted, jammer);
    CHECK(kitted.linePassives != 0 && jammed.player().linePassives == 0);
    const int turns = r.mod("signal_jammer")->magnitude;
    Combatant holder = fighter(kIdle, 1000);
    holder.linePassives = kitted.linePassives;
    Combat clock;
    clock.begin(holder, jammer, {Combat::Stakes::Safe, 5});
    for (int i = 0; i < turns; ++i) {
        clock.step();
        CHECK(clock.player().linePassives == 0);
    }
    clock.step();
    CHECK(clock.player().linePassives == kitted.linePassives);
}

// Copy Protection cuts every kind of steal, and a full guard would stop one whole.
void test_steal_guard_cuts_every_steal() {
    const auto lost = [](void (*steals)(MoveDef&), int guard) {
        MoveDef mv = attack(10);
        steals(mv);
        Combatant a = fighter(mv, 1000), t = fighter(kIdle, 100);
        a.shieldHp = 50;
        t.defense = 100;
        if (guard) t.mods.arm(ModEffect::StealGuardPct, guard);
        Combat c;
        c.begin(a, t, {Combat::Stakes::Safe, 5});
        c.step();
        const Combatant& e = c.enemy();
        return std::vector<float>{static_cast<float>(e.powerMultPct),
                                  static_cast<float>(e.defense),
                                  static_cast<float>(e.maxHealth)};
    };
    void (*const kinds[])(MoveDef&) = {
        [](MoveDef& m) { m.stealPowerPct = 40; },     [](MoveDef& m) { m.stealDefensePct = 40; },
        [](MoveDef& m) { m.stealMaxHpPct = 40; },
    };
    const std::vector<float> untouched = lost([](MoveDef&) {}, 0);
    for (int i = 0; i < 3; ++i) {
        CHECK(lost(kinds[i], 0)[i] < lost(kinds[i], 75)[i]);
        CHECK(lost(kinds[i], 75)[i] < untouched[i]);
        CHECK(lost(kinds[i], 100) == untouched);
    }
}

// Takedown Notice: what the rival built comes down before the hit, so the hit meets what is left.
void test_a_takedown_undoes_what_was_built() {
    MoveDef mv = attack(0);
    mv.tearDownPct = 60;
    static const MoveDef trap = kIdle;
    const Setup built = [](Combatant&, Combatant& t) {
        t.shieldHp = 100;
        t.stackDefenseBonus = 50;
        t.trojanTraps[0] = t.trojanTraps[1] = &trap;
        t.trojanTrapCount = 2;
        t.linePassives = linePassives(LinePassive::Backdoor);
        t.mods.arm(ModEffect::BackdoorFoothold, 2);
        t.wormReplicas[0].health = t.wormReplicas[1].health = 30;
        t.wormReplicaCount = 2;
    };
    const Combat c = swing(mv, built);
    CHECK(c.enemy().shieldHp == 40 && c.enemy().stackDefenseBonus == 20);
    CHECK(c.enemy().backdoorMarks == 1);
    CHECK(c.enemy().trojanTrapCount == 1 && c.enemy().wormReplicaCount == 1);
    CHECK(c.enemy().health == kBody);
    // Net Neutrality holds the wall and not the rest.
    CHECK(swing(mv, [](Combatant&, Combatant& t) {
        t.stackDefenseBonus = 50;
        t.crewExploit.kind = CrewExploitKind::ResetStatsAndFloor;
    }).enemy().stackDefenseBonus == 50);
}

// Replay Attack casts what the rival last landed. With nothing to repeat it is its own hit.
void test_a_replay_casts_their_last_move() {
    MoveDef replay = attack(7);
    replay.replays = true;
    const auto against = [&](const MoveDef* last) {
        Combatant a = fighter(replay, 1000), t = fighter(kIdle, 1);
        t.lastCast = last;
        Combat c;
        c.begin(a, t, {Combat::Stakes::Safe, 5});
        c.step();
        return c;
    };
    CHECK(against(nullptr).enemy().health == kBody - 7);
    MoveDef big = attack(90);
    CHECK(against(&big).enemy().health == kBody - 90);
    CHECK(against(&big).player().lastCast == &big);
    const MoveDef wall = defend(25);
    CHECK(against(&wall).player().guard == 25);
    // Neither another replay nor a wind-up is something to repeat.
    MoveDef charged = attack(90);
    charged.channelTurns = 2;
    CHECK(against(&charged).enemy().health == kBody - 7);
    MoveDef echo = attack(90);
    echo.replays = true;
    CHECK(against(&echo).enemy().health == kBody - 7);
    // A landed cast is what gets remembered.
    CHECK(swing(big).player().lastCast == &big);
}
