// test_metamorphic.cpp: native gates for the Metamorphic line: what a wildcard slot casts,
// what Polymorph pays for a move it has not cast before, and Mutation Engine beside it.
#include "fight_bout.h"
#include "test_gates.h"

#include <cmath>
#include <set>

#include "core/model/combat_factory.h"
#include "core/model/polymorph.h"
#include "core/model/wild_pool.h"
#include "core/model/worm_replicas.h"

// Speed from a base of 10, after learning `attacks` moves. It is a sum of fractions, hence the slack.
static bool speedPaidFor(float speed, int attacks) {
    const float owed = attacks * kLevelSpeedPerPoint * kPolymorphSpeedPct / 100.0f;
    return std::fabs(speed - 10.0f - owed) < 0.001f;
}

// POLYMORPH: the distinct rule, and what one absorption pays. Asserted against a
// hand-built Combatant rather than a resolved fight: the passive's whole question is
// "have I cast this before", which is a property of the fighter and not of a battle.
void test_polymorph_pays_once_per_distinct_move() {
    const MoveDef atk{"t_atk", "T Atk", MoveDef::Kind::Attack, 10, 1, "", Stage::BootSector};
    const MoveDef def{"t_def", "T Def", MoveDef::Kind::Defend, 10, 1, "", Stage::BootSector};
    Combatant c;
    c.polymorphic = true;
    c.powerMultPct = 100;
    c.speed = 10;
    c.maxHealth = 40;
    c.health = 40;

    CHECK(!polymorphHasAbsorbed(c, &atk));
    CHECK(polymorphAbsorb(c, &atk));                    // new: pays
    CHECK(polymorphHasAbsorbed(c, &atk));
    CHECK(c.powerMultPct == 100 + kLevelPowerPctPerPoint);
    CHECK(speedPaidFor(c.speed, 1));

    CHECK(!polymorphAbsorb(c, &atk));                   // a repeat pays NOTHING
    CHECK(c.powerMultPct == 100 + kLevelPowerPctPerPoint);
    CHECK(c.absorbedCount == 1);

    // A Defend pays the other pair, and raises the pool it is standing in as well as the
    // ceiling: a fighter must never be left owing Health it was just granted.
    CHECK(polymorphAbsorb(c, &def));
    CHECK(c.maxHealth == 40 + 40 * kLevelHealthPctPerPoint / 100);   // % of its body
    CHECK(c.health == c.maxHealth);
    CHECK(c.defenseMultPct == 100 + kLevelDefenseBracePctPerPoint);

    // A fighter that is not running the passive never absorbs, which is every pet off the
    // line: the gate is the equipped wildcard row, not a line id.
    Combatant plain;
    CHECK(!polymorphAbsorb(plain, &atk));
    CHECK(plain.absorbedCount == 0);
}

// The brace ceiling holds against absorb, not only against levelling: an absorbing pet is
// the case kLevelDefenseBraceCapPct exists for, and the payment it refuses still lands.
void test_polymorph_brace_answers_to_the_cap() {
    Combatant c;
    c.maxHealth = 40;
    c.health = 40;

    // Enough Defend-side points to clear the ceiling outright. Called directly rather than
    // through an absorb: what is under test is the payment, and the absorbed-set bound
    // (kPolymorphAbsorbCap) is not the thing that keeps the brace in range. A Mutation
    // Engine multiplier pays many points for one cast.
    const int points = (kLevelDefenseBraceCapPct / kLevelDefenseBracePctPerPoint) + 10;
    polymorphPay(c, MoveKind::Defend, points);

    CHECK(c.defenseMultPct == 100 + kLevelDefenseBraceCapPct);   // held at the ceiling
    CHECK(c.defense == points * kLevelDefensePerPoint);          // the rating is uncapped

    // What the ceiling refused was paid in Health, at the brace's own rate, so the
    // absorption is still worth something past the cap instead of silently evaporating.
    const int paid = c.maxHealth - 40;
    CHECK(paid > 40 * kLevelHealthPctPerPoint * points / 100);
    CHECK(c.health == c.maxHealth);                              // room under the ceiling

    // A second payment onto a full wall adds no brace and still pays.
    const int before = c.maxHealth;
    polymorphPay(c, MoveKind::Defend, 4);
    CHECK(c.defenseMultPct == 100 + kLevelDefenseBraceCapPct);
    CHECK(c.maxHealth > before);
}

// The memory is a fixed array: it fills to the last entry, and past it a cast pays nothing.
void test_polymorph_memory_fills_to_its_cap() {
    const std::vector<MoveDef> rows(
        kPolymorphAbsorbCap + 1,
        MoveDef{"t", "T", MoveDef::Kind::Attack, 1, 1, "", Stage::BootSector});
    Combatant c;
    c.polymorphic = true;
    for (int i = 0; i < kPolymorphAbsorbCap; ++i)
        CHECK(polymorphAbsorb(c, &rows[static_cast<size_t>(i)]));
    CHECK(!polymorphAbsorb(c, &rows.back()));
    CHECK(c.absorbedCount == kPolymorphAbsorbCap);
}

// The wildcard roll: every band is reachable, the weighting favours generic, and a band
// with no rows hands its share back instead of being drawn into and found empty.
void test_wild_pick_weights_its_bands() {
    const MoveDef g1{"g1", "G1", MoveDef::Kind::Attack, 8, 1, "", Stage::BootSector};
    const MoveDef g2{"g2", "G2", MoveDef::Kind::Attack, 9, 1, "", Stage::BootSector};
    MoveDef a1{"a1", "A1", MoveDef::Kind::Attack, 8, 1, "", Stage::BootSector};
    a1.line = "lineA";
    MoveDef b1{"b1", "B1", MoveDef::Kind::Attack, 8, 1, "", Stage::BootSector};
    b1.line = "lineB";

    WildPool pool;
    pool.rows = {&g1, &g2, &a1, &b1};
    pool.genericEnd = 2;
    pool.lineAEnd = 3;
    pool.passivesA = linePassives(LinePassive::Replication);
    pool.passivesB = linePassives(LinePassive::Backdoor);

    int generic = 0, lineA = 0, lineB = 0;
    for (uint32_t r = 0; r < 4000; ++r) {
        const MoveDef* m = wildPick(pool, r);
        CHECK(m != nullptr);
        if (m == &a1) ++lineA;
        else if (m == &b1) ++lineB;
        else ++generic;
    }
    CHECK(generic > 0 && lineA > 0 && lineB > 0);        // every band is reachable
    CHECK(generic > lineA && generic > lineB);           // ...and generic is the common one
    CHECK(lineA + lineB > generic / 2);                  // a line run is not a rarity

    // A borrowed row carries its own line's flags, and a generic one carries none, which
    // is what stops the shared roster from handing out passives nobody's line owns.
    CHECK(wildBorrowedPassives(pool, &a1) == pool.passivesA);
    CHECK(wildBorrowedPassives(pool, &b1) == pool.passivesB);
    CHECK(wildBorrowedPassives(pool, &g1) == 0);

    // An empty B band: its weight falls back to generic rather than rolling into nothing.
    WildPool noB = pool;
    noB.rows = {&g1, &g2, &a1};
    noB.lineAEnd = 3;
    WildPool noA = pool;
    noA.rows = {&g1, &g2, &b1};
    noA.lineAEnd = 2;
    int stillA = 0, stillB = 0;
    for (uint32_t r = 0; r < 1000; ++r) {
        CHECK(wildPick(noB, r) != nullptr);
        stillA += wildPick(noB, r) == &a1;
        stillB += wildPick(noA, r) == &b1;
    }
    // ...to generic, so the line that is there comes up no oftener for the other's absence.
    CHECK(stillA == kWildSourceLineAPct * 10 && stillB == kWildSourceLineBPct * 10);
    CHECK(wildPick(WildPool{}, 7) == nullptr);           // no pool: the row casts itself
}

// The substitution, end to end: a wildcard row never casts ITSELF while its pool has
// anything in it, the fighter absorbs what it rolls, and the stats it swings with move as
// it does. Built by hand rather than off content rows: Combat::begin takes Combatants, so
// the mechanic is assertable before the metamorphic track exists to author it onto.
void test_wildcard_slot_casts_the_pool_not_itself() {
    static const MoveDef p1{"p1", "Pool One", MoveDef::Kind::Attack, 6, 1, "", Stage::BootSector};
    static const MoveDef p2{"p2", "Pool Two", MoveDef::Kind::Attack, 7, 1, "", Stage::BootSector};
    static const MoveDef p3{"p3", "Pool Three", MoveDef::Kind::Attack, 5, 1, "", Stage::BootSector};
    static MoveDef wild{"wild", "Wildcard", MoveDef::Kind::Attack, 4, 1, "", Stage::BootSector};
    wild.drawLineA = "lineA";                       // marks the row a wildcard

    Combatant pet;
    pet.name = "Pet";
    pet.maxHealth = pet.health = 400;               // long enough to roll many times
    pet.speed = 10;
    pet.powerMultPct = 100;
    pet.moves = {&wild};
    pet.polymorphic = true;
    pet.wildPools.assign(1, WildPool{});
    pet.wildPools[0].rows = {&p1, &p2, &p3};
    pet.wildPools[0].genericEnd = 3;                // all generic: no borrowed passives here
    pet.wildPools[0].lineAEnd = 3;

    Combatant foe;
    foe.name = "Foe";
    foe.maxHealth = foe.health = 400;
    foe.speed = 10;
    foe.moves = {&p1};

    Combat c;
    c.begin(pet, foe, {Combat::Stakes::Safe, /*seed=*/12345u});
    bool sawWildItself = false;
    for (int i = 0; i < 60 && c.outcome() == Combat::Outcome::Ongoing; ++i) {
        c.step();
        if (c.lastByPlayer() && c.lastMoveName() &&
            std::strcmp(c.lastMoveName(), wild.displayName) == 0)
            sawWildItself = true;
    }
    CHECK(!sawWildItself);                          // the row is a roll, never a cast
    // It reached more than one row of its pool, and paid for each new one exactly once.
    CHECK(c.player().absorbedCount >= 2);
    CHECK(c.player().absorbedCount <= 3);           // ...and never more than the pool holds
    CHECK(c.player().powerMultPct ==
          100 + c.player().absorbedCount * kLevelPowerPctPerPoint);
    CHECK(speedPaidFor(c.player().speed, c.player().absorbedCount));

    // Determinism survives it: the same seed replays the same fight, which is what a
    // linked duel rebuilds independently on two devices.
    Combat again;
    again.begin(pet, foe, {Combat::Stakes::Safe, /*seed=*/12345u});
    for (int i = 0; i < 60 && again.outcome() == Combat::Outcome::Ongoing; ++i) again.step();
    CHECK(again.player().absorbedCount == c.player().absorbedCount);
    CHECK(again.player().health == c.player().health);
    CHECK(again.enemy().health == c.enemy().health);
}

// Mutation Engine's axis is NOT Polymorph's. Two plain swings are two absorbed moves and
// zero effect kinds; one loaded row is one absorbed move and several kinds, which is the
// whole reason the mod is worth a slot beside the passive rather than doubling it.
void test_mutation_engine_counts_effects_not_moves() {
    MoveDef plainA{"ma", "Plain A", MoveDef::Kind::Attack, 10, 1, "", Stage::BootSector};
    MoveDef plainB{"mb", "Plain B", MoveDef::Kind::Attack, 11, 1, "", Stage::BootSector};
    CHECK(moveEffectMask(plainA) == 0);                 // damage is not an "effect"
    CHECK(moveEffectMask(plainB) == 0);

    MoveDef loaded{"ml", "Loaded", MoveDef::Kind::Attack, 9, 1, "", Stage::BootSector};
    loaded.armorPiercePct = 30;
    loaded.lockTurns = 1;
    loaded.dotDamage = 4;
    loaded.dotTurns = 2;
    // Every rider a move can carry is one kind, and no two share one.
    MoveDef all = plainA;
    int kinds = 0;
    const auto adds = [&](auto MoveDef::*rider, auto worth) {
        MoveDef one = plainA;
        one.*rider = worth;
        CHECK(effectKindCount(moveEffectMask(one)) == 1);
        all.*rider = worth;
        CHECK(effectKindCount(moveEffectMask(all)) == ++kinds);
    };
    adds(&MoveDef::channelTurns, 2);
    adds(&MoveDef::chainNextId, "ma");
    adds(&MoveDef::doublesCon, true);
    adds(&MoveDef::sleeps, true);
    adds(&MoveDef::copiesGuard, true);
    adds(&MoveDef::stretchesRansom, true);
    for (int MoveDef::*rider :
         {&MoveDef::replicaClogPct, &MoveDef::powerPerCopy, &MoveDef::dotPerCopy,
          &MoveDef::copyMendPct, &MoveDef::ransomRaisePct,
          &MoveDef::armorPiercePct, &MoveDef::lockTurns, &MoveDef::dotDamage,
          &MoveDef::stealPowerPct, &MoveDef::stealDefensePct, &MoveDef::stealMaxHpPct,
          &MoveDef::trustGain, &MoveDef::bubbleMendPct, &MoveDef::bubbleSooner, &MoveDef::bubbleDot,
          &MoveDef::trapArm, &MoveDef::replicaSpawn, &MoveDef::stackPowerPct,
          &MoveDef::hardenCap, &MoveDef::speedRefundPct,
          &MoveDef::stripDefense})
        adds(rider, 1);

    const uint32_t mask = moveEffectMask(loaded);
    CHECK(mask != 0);
    CHECK((mask & moveEffectMask(plainA)) == 0);

    Combatant c;
    c.polymorphic = true;
    c.effectsSeen |= moveEffectMask(plainA);
    c.effectsSeen |= moveEffectMask(plainB);
    CHECK(effectKindCount(c.effectsSeen) == 0);                // two moves, no effects
    c.effectsSeen |= mask;
    CHECK(effectKindCount(c.effectsSeen) == 3);                // pierce + stun + DoT
    c.effectsSeen |= mask;                              // the same row again adds nothing
    CHECK(effectKindCount(c.effectsSeen) == 3);

    // A steal that moves Defense and one that moves max-Health are two kinds, not one:
    // the track spends a bit per stat, which is the reading the mod is named for.
    MoveDef s1{"s1", "Steal Def", MoveDef::Kind::Attack, 5, 1, "", Stage::BootSector};
    s1.stealDefensePct = 10;
    MoveDef s2{"s2", "Steal Max", MoveDef::Kind::Attack, 5, 1, "", Stage::BootSector};
    s2.stealMaxHpPct = 10;
    CHECK(moveEffectMask(s1) != moveEffectMask(s2));
    c.effectsSeen |= moveEffectMask(s1) | moveEffectMask(s2);
    CHECK(effectKindCount(c.effectsSeen) == 5);
}

// A new effect kind pays its points the once, on the cast that first reaches for it.
void test_mutation_engine_pays_for_a_new_effect_once() {
    MoveDef dot{"md", "Dot", MoveDef::Kind::Attack, 1, 1, "", Stage::BootSector};
    dot.dotDamage = 1;
    dot.dotTurns = 1;
    const auto powerAfter = [&dot](int mag, int casts) {
        Combatant pet;
        pet.maxHealth = pet.health = 400;
        pet.speed = 10;
        pet.powerMultPct = 100;
        pet.moves = {&dot};
        pet.polymorphic = true;
        if (mag) pet.mods.arm(ModEffect::PolymorphEffectPct, mag);
        Combatant foe = pet;
        foe.polymorphic = false;
        Combat c;
        c.begin(pet, foe, {Combat::Stakes::Safe, 1});
        for (int cast = 0; cast < casts; c.step()) cast += c.playerTurnNext();
        return c.player().powerMultPct;
    };
    CHECK(powerAfter(2, 1) - powerAfter(0, 1) == 2 * kLevelPowerPctPerPoint);
    CHECK(powerAfter(2, 4) == powerAfter(2, 1));
}

// The content actually wires up: a real metamorphic pet, built through the real factory,
// fields a wildcard row whose pool is banded exactly as authored. The unit tests above
// hand-build a pool; this one proves the authored rows produce one.
void test_metamorphic_content_builds_a_real_pool() {
    ContentRegistry r = ContentRegistry::embedded();

    // The line owns its own track at hatch, stage-gated like every other line's.
    MoveLoadout ml = MoveLoadout::startingForLine(r, "metamorphic");
    CHECK(ml.owns("instruction_swap"));
    CHECK(ml.owns("signature_drift"));

    const CreatureDef* pet = r.creature("morphopus");        // Script: three slots unlocked
    CHECK(pet != nullptr);
    CHECK(pet->line && std::strcmp(pet->line, "metamorphic") == 0);
    ml.equip(0, "instruction_swap");                       // Attack wildcard: ransomware+trojan
    ml.equip(1, "signature_drift");                        // Defend wildcard: ransomware+trojan
    ModSlots mods;
    Combatant c = makePlayerCombatant(r, *pet, ml, mods);

    CHECK(c.polymorphic);                                  // the passive is live
    CHECK(c.wildPools.size() == c.moves.size());
    const WildPool& atk = c.wildPools[0];
    CHECK(!atk.empty());
    CHECK(atk.genericEnd > 0);                             // the shared roster is in there
    CHECK(atk.lineAEnd > atk.genericEnd);                  // ...and both named lines
    CHECK(static_cast<int>(atk.rows.size()) > atk.lineAEnd);
    // Every row matches the wildcard's own KIND and is legal at this pet's stage, which is
    // what makes an equipped slot's typing still mean what it says.
    for (const MoveDef* m : atk.rows) {
        CHECK(m->kind == MoveDef::Kind::Attack);
        CHECK(moveUnlockedAtStage(*m, pet->stage));
        CHECK(!moveIsWildcard(*m));                        // never draws another of its own
    }
    // A borrowed Trojan row hands over the Trojan passive; a generic one hands over nothing.
    const MoveDef* trojanRow = nullptr;
    for (int i = atk.genericEnd; i < static_cast<int>(atk.rows.size()); ++i)
        if (atk.rows[i]->line && std::strcmp(atk.rows[i]->line, "trojan") == 0)
            trojanRow = atk.rows[i];
    CHECK(trojanRow != nullptr);
    CHECK(wildBorrowedPassives(atk, trojanRow) != 0);
    CHECK(wildBorrowedPassives(atk, atk.rows[0]) == 0);

    // The Defend wildcard draws the defend half, which is the thinner one: it must still
    // have found rows, or the line's whole defensive side would silently be Quick Jab.
    const WildPool& def = c.wildPools[1];
    CHECK(!def.empty());
    for (const MoveDef* m : def.rows) CHECK(m->kind == MoveDef::Kind::Defend);

    // A pet on any OTHER line never runs the passive, however its kit is built.
    const CreatureDef* other = r.creature("paypup");
    if (other) {
        MoveLoadout pl = MoveLoadout::startingForLine(r, other->line);
        Combatant pc = makePlayerCombatant(r, *other, pl, mods);
        CHECK(!pc.polymorphic);
        CHECK(pc.wildPools.empty());                       // and allocates nothing for it
    }
}

namespace {

MoveDef row(const char* id, MoveKind kind = MoveKind::Attack) {
    return MoveDef{id, id, kind, 5, 1, "", Stage::BootSector};
}

const LinePassives kAsPhish = linePassives(LinePassive::Lure);
const LinePassives kAsWorm = linePassives(LinePassive::Replication);
const LinePassives kAsTrojan = linePassives(LinePassive::Backdoor);
const LinePassives kAsRansom = linePassives(LinePassive::RansomNote);

Combatant shifter() {
    Combatant c;
    c.maxHealth = c.health = 400;
    c.speed = 10;
    c.powerMultPct = 100;
    c.polymorphic = true;
    c.chimera = *content().chainStep(kChimeraId);
    return c;
}

}  // namespace

// ONE SET OF PIPS. Every line move puts one on, and the line it came from says what they are.
void test_a_disguise_carries_its_pips_over() {
    Combatant c = shifter();
    const MoveDef plain = row("plain");
    MoveDef mailer = row("mailer");
    mailer.spawnsAttacker(50);

    wearLine(c, kAsPhish, plain);
    CHECK(c.trust == 1 && c.linePassives == kAsPhish);
    c.shieldHp = 9;
    wearLine(c, kAsTrojan, plain);
    CHECK(c.backdoorMarks == 2 && c.trust == 0 && c.shieldHp == 0);
    CHECK(c.linePassives == kAsTrojan);                 // one line at a time
    wearLine(c, kAsRansom, plain);
    CHECK(c.ransomPips == 3 && c.backdoorMarks == 0);
    // Three clones, the last of them the cast's own to leave.
    wearLine(c, kAsWorm, mailer);
    CHECK(c.wormReplicaCount == 2 && c.ransomPips == 0);
    spawnReplica(c, mailer);
    CHECK(!wormHasRoom(c));
    // What the rival swats is gone from the count, and the next line starts from what is left.
    c.wormReplicaCount = 1;
    wearLine(c, kAsPhish, plain);
    CHECK(c.trust == 2 && c.wormReplicaCount == 0);
    wearLine(c, kAsPhish, plain);
    wearLine(c, kAsPhish, plain);
    CHECK(c.trust == kDisguisePips);
    // A worm keeps every slot it has.
    Combatant worm;
    worm.linePassives = kAsWorm;
    worm.wormReplicaCount = kDisguisePips;
    CHECK(wormHasRoom(worm));
}

// The pips a pet brings to a ransom come off its wait, and are spent on it. The ransom outlasts the
// disguise it was taken in.
void test_ransom_pips_shorten_the_wait() {
    for (int pips = 0; pips <= kDisguisePips; ++pips) {
        static const MoveDef hit = row("hit");
        static const MoveDef brace = row("brace", MoveKind::Defend);
        Combatant holder = shifter(), foe = shifter();
        holder.moves = {&brace};
        foe.moves = {&hit};
        holder.linePassives = holder.disguise = kAsRansom;
        holder.ransomPips = pips;
        holder.ransomArmed = true;
        Combat c;
        c.begin(holder, foe, {Combat::Stakes::Safe, 1, Combat::Opener::Enemy});
        c.step();
        CHECK(c.player().ransomPool > 0 && c.player().ransomPips == 0);
        CHECK(c.player().ransomTurnsLeft == std::max(1, kRansomHoldTurns - pips));
        Combatant after = c.player();
        wearLine(after, kAsWorm, hit);
        CHECK(after.ransomPool == c.player().ransomPool && !after.ransomArmed);
    }
}

// A pet is dealt a few common moves for the fight, the same few in every slot of a kind.
void test_a_wild_hand_is_dealt_once_a_fight() {
    std::set<const MoveDef*> everDealt;
    for (uint32_t seed = 1; seed <= 20; ++seed) {
        Combatant pet = mkCombatant(content(), "PET", 400, 10,
                                    {"register_rename", "junk_insertion", "signature_drift"});
        buildWildPools(content(), pet, Stage::Daemon);
        Combat c;
        c.begin(pet, mkCombatant(content(), "FOE", 400, 10, {"quick_jab"}),
                {Combat::Stakes::Safe, seed});
        const auto& pools = c.player().wildPools;
        CHECK(pools[0].hand == kWildHandAttacks && pools[1].hand == kWildHandAttacks);
        CHECK(pools[2].hand == kWildHandDefends);
        for (int i = 0; i < kWildHandAttacks; ++i) CHECK(pools[0].rows[i] == pools[1].rows[i]);
        const std::set<const MoveDef*> hand(pools[0].rows.begin(),
                                            pools[0].rows.begin() + kWildHandAttacks);
        CHECK(static_cast<int>(hand.size()) == kWildHandAttacks);
        for (uint32_t r = 0; r < 500; ++r) {
            const MoveDef* m = wildPick(pools[0], r * 7919u);
            CHECK(m->line || hand.count(m));
        }
        everDealt.insert(hand.begin(), hand.end());
    }
    CHECK(everDealt.size() > 30);                       // and another few the next
}

// CHIMERA SPLICE comes out of a common move already tried, never a new one or a line's, and its
// odds climb with what has been learned.
void test_chimera_comes_out_of_practice() {
    Combatant c = shifter();
    const std::vector<MoveDef> rows(100 / kChimeraPctPerMove + 1, row("r"));
    MoveDef lineRow = row("l");
    lineRow.line = "worm";
    CHECK(chimeraPct(c, rows[0]) == 0);
    polymorphAbsorb(c, &rows[0]);
    polymorphAbsorb(c, &lineRow);
    CHECK(chimeraPct(c, rows[0]) == 2 * kChimeraPctPerMove);
    CHECK(chimeraPct(c, rows[1]) == 0 && chimeraPct(c, lineRow) == 0);
    for (const MoveDef& m : rows) polymorphAbsorb(c, &m);
    CHECK(chimeraPct(c, rows[0]) == 100);
    c.polymorphic = false;                              // jammed
    CHECK(chimeraPct(c, rows[0]) == 0);
}

// It carries what each move taught it, once and at one size, and only its Power grows.
void test_chimera_is_everything_learned() {
    Combatant c = shifter();
    const int base = c.chimera.power;
    MoveDef rot = row("rot"), moreRot = row("more"), stun = row("stun");
    rot.rots(9, 9);
    moreRot.rots(1, 1);
    stun.locks(3);
    MoveDef guard = row("guard", MoveKind::Defend);
    guard.refunds(80);
    CHECK(moveEffectMask(c.chimera) == 0);
    polymorphAbsorb(c, &rot);
    const int ticks = c.chimera.dotDamage;
    CHECK(ticks > 0 && c.chimera.lockTurns == 0 && c.chimera.guardOnHit == 0);
    for (const MoveDef* m : {&moreRot, &stun, &guard, &rot}) polymorphAbsorb(c, m);
    CHECK(c.chimera.dotDamage == ticks && c.chimera.lockTurns == 1);
    CHECK(c.chimera.guardOnHit > 0 && c.chimera.speedRefundPct > 0);
    CHECK(c.chimera.power == base + 4 * kChimeraPowerPerMove);

    // Every rider a common move can bring is one it can learn, but a wind-up and a second step.
    MoveDef windUp = row("w"), chained = row("c"), replay = row("p");
    windUp.windsUp(2);
    chained.chainsTo("x");
    replay.replaysLast();
    const uint32_t shapes =
        moveEffectMask(windUp) | moveEffectMask(chained) | moveEffectMask(replay);
    for (const MoveDef* m : content().allMoves()) {
        if (m->line) continue;
        Combatant one = shifter();
        polymorphAbsorb(one, m);
        const uint32_t missed = moveEffectMask(*m) & ~moveEffectMask(one.chimera) & ~shapes;
        if (missed) std::printf("  UNTAUGHT: %s\n", m->id);
        CHECK(missed == 0);
        CHECK((m->scrambleTurns > 0) == (one.chimera.scrambleTurns > 0));
    }
}

// End to end: it fires from either kind of slot, hits, braces, and flares the first time only. It is
// not a move learned, and no rival can replay it.
void test_chimera_fires_in_a_real_fight() {
    bool fromAttack = false, fromDefend = false;
    for (uint32_t seed = 1; seed <= 12; ++seed) {
        Combatant pet = mkCombatant(content(), "PET", 4000, 12,
                                    {"instruction_swap", "signature_drift"});
        buildWildPools(content(), pet, Stage::Daemon);
        Combat c;
        c.begin(pet, mkCombatant(content(), "FOE", 4000, 10, {"quick_jab"}),
                {Combat::Stakes::Safe, seed});
        int born = 0, cast = 0;
        for (int i = 0; i < 120 && c.outcome() == Combat::Outcome::Ongoing; ++i) {
            const int learned = c.player().absorbedCount;
            c.step();
            born += c.lastChimeraBorn().happened;
            if (!c.lastByPlayer() || c.lastMoveName() != c.player().chimera.displayName) continue;
            ++cast;
            CHECK(c.lastDamage() > 0 && c.player().absorbedCount == learned);
            CHECK(c.player().lastCast != &c.player().chimera);
            CHECK(cast > 1 || (c.lastChimeraBorn().happened && c.lastChimeraBorn().onPlayer));
            (c.player().lastMoveIdx == 0 ? fromAttack : fromDefend) = true;
        }
        CHECK(cast > 0 && born == 1);
    }
    CHECK(fromAttack && fromDefend);
}

// What a wildcard starts winding up is what lands, whatever the next draw would have been.
void test_a_wild_wind_up_finishes_what_it_started() {
    static MoveDef slow = row("slow"), quick = row("quick"), wild = row("wild");
    slow.windsUp(2);
    wild.drawLineA = "worm";
    int wound = 0;
    for (uint32_t seed = 1; seed <= 12; ++seed) {
        Combatant pet = shifter(), foe = shifter();
        pet.moves = {&wild};
        pet.speed = 1000;
        foe.moves = {&quick};
        foe.speed = 1;
        WildPool pool;
        pool.rows = {&slow, &quick};
        pool.genericEnd = pool.lineAEnd = 2;
        pet.wildPools = {pool};
        Combat c;
        c.begin(pet, foe, {Combat::Stakes::Safe, seed});
        c.step();
        if (!c.lastWasCharge()) continue;
        ++wound;
        c.step();
        CHECK(std::strcmp(c.lastMoveName(), "slow") == 0 && c.lastDamage() > 0);
        CHECK(c.player().channelMoveIdx < 0);
    }
    CHECK(wound > 0);
}

// The number it is climbing by is on the fight screen, on whichever side is climbing.
void test_fight_shows_what_has_been_learned() {
    for (const bool mine : {true, false}) {
        Bout b;
        Combatant& pet = mine ? b.player : b.enemy;
        pet.polymorphic = true;
        CHECK(!finds(b.draw(), "x17", palColor(Pal::INK_DIM)));
        pet.absorbedCount = 17;
        CHECK(finds(b.draw(), "x17", palColor(Pal::INK_DIM)));
        pet.chimeraSeen = true;
        CHECK(finds(b.draw(), "x17", palColor(Pal::ACCENT)));
    }
}
