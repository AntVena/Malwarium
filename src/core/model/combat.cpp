#include "core/model/combat.h"
#include "core/model/combat_factory.h"
#include "core/model/level_curves.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <utility>

#include "tunables.h"
#include "core/model/lcg.h"
#include "core/model/polymorph.h"
#include "core/content/content_tables.h"
#include "core/model/worm_replicas.h"

namespace mal {

uint32_t Combat::rng() {
    return lcgAdvance(rng_) >> 16;
}

bool Combat::rolls(int pct) { return pct > 0 && rollsPct(rng_, pct); }

void Combat::begin(const Combatant& player, const Combatant& enemy, const Terms& terms) {
    *this = Combat{};   // nothing of the last fight
    player_ = player;
    enemy_ = enemy;
    for (Combatant* c : {&player_, &enemy_}) c->chainFollow.resize(c->moves.size());
    player_.health = player_.maxHealth;
    if (terms.carryHealth >= 0)
        player_.health = std::max(1, std::min(terms.carryHealth, player_.maxHealth));
    enemy_.health = enemy_.maxHealth;
    stakes_ = terms.stakes;
    rng_ = terms.seed ? terms.seed : 1u;
    exploitsLeft_ = terms.exploitUses;
    exploitsTotal_ = exploitsLeft_;
    settleOpening();
    playerTurn_ = terms.opener == Opener::Enemy ? false : pickNextActor();
    playerFirst_ = playerTurn_;
}

void Combat::callBeforeFirstBlow(Outcome outcome) {
    if (outcome != Outcome::Win) player_.health = 0;
    if (outcome != Outcome::Lose) enemy_.health = 0;
    outcome_ = outcome;
}

// The arena's mods, which read the other pet. Copies first, so a copied stat is part of what
// everything after it measures. Off what each WORE, so two Modchips never copy a copy.
void Combat::readRivalMods() {
    const auto each = [&](auto&& read) {
        read(player_, enemy_);
        read(enemy_, player_);
    };
    each([](Combatant& self, const Combatant& rival) {
        if (!self.wears(ModEffect::CopyRivalMods)) return;
        for (int i = 0; i < rival.wornCount; ++i) fitCopiedMod(self, *rival.worn[i]);
    });
    each([](Combatant& self, const Combatant& rival) {
        self.powerMultPct = self.powerMultPct *
                            (100 + self.wornMag(ModEffect::RivalModPowerPct) * rival.wornCount) /
                            100;
    });
    each([](const Combatant& self, Combatant& rival) {
        const int turns = self.wornMag(ModEffect::PassiveJam);
        if (turns <= 0) return;
        rival.jam = {turns, rival.linePassives, rival.polymorphic};
        rival.linePassives = 0;
        rival.polymorphic = false;
    });
}

// What both fighters settle at the opening bell. Each step runs for the player first, since the
// ones that roll share one rng() stream.
void Combat::settleOpening() {
    Combatant* const both[] = {&player_, &enemy_};
    readRivalMods();
    for (Combatant* c : both) growBubble(*c);
    for (Combatant* c : both) dealWildHand(*c);
    // Race Condition (mod): here, because it needs the fight's seed.
    for (Combatant* c : both) {
        if (rolls(c->mods.mag(ModEffect::GambleBattlePowerPct)))
            c->powerMultPct += c->mods.mag2(ModEffect::GambleBattlePowerPct);
    }
    // Ransom Note: open from the bell. A window the caller opened is never rolled away.
    for (Combatant* c : both) c->ransomArmed = c->ransomArmed || ransomArmRolls(*c);
    for (Combatant* c : both) setOut(*c);
    // Ring-0 Shim (mod). Here, so a copied one counts too.
    for (Combatant* c : both) c->backdoorMarks = c->mods.mag(ModEffect::BackdoorFoothold);
    // Speed T2 needs both fighters. Before the baselines, so it never reads as movement during the
    // fight.
    applySpeedRivalry(player_, enemy_);
    // What the screen shows changes against, and what Net Neutrality resets to.
    for (Combatant* c : both) {
        c->basePowerMultPct = c->powerMultPct;
        c->baseSpeed = c->speed;
        c->baseDefense = c->defense;
    }
}

// What a line's mods put down before the first turn. After every change to Power, which a copy banks.
void Combat::setOut(Combatant& c) {
    for (int i = c.mods.mag(ModEffect::OpeningTraps); i > 0; --i) layTrojanTrap(c, kOpeningTrap);
    for (int i = c.mods.mag(ModEffect::OpeningCopies); i > 0; --i) spawnFrom(c, kOpeningCopy);
    c.bubbleSooner += c.mods.mag2(ModEffect::BubbleNoSpill);
    learnAhead(c, c.mods.mag(ModEffect::OpeningLessons));
}

// Out of the hand it was dealt, a slot at a time, so what it knows is what it will roll.
void Combat::learnAhead(Combatant& c, int lessons) {
    for (int card = 0; card < std::max(kWildHandAttacks, kWildHandDefends); ++card)
        for (const WildPool& pool : c.wildPools)
            if (lessons > 0 && card < pool.hand && polymorphAbsorb(c, pool.rows[card])) --lessons;
}

// The common moves this pet has to try, the same ones in every slot of a kind.
void Combat::dealWildHand(Combatant& c) {
    if (c.wildPools.empty()) return;
    const auto deal = [&](MoveKind kind, int cards) {
        for (int i = 0; i < cards; ++i) {
            const uint32_t roll = rng();
            for (size_t s = 0; s < c.wildPools.size(); ++s)
                if (c.moves[s]->kind == kind) dealGeneric(c.wildPools[s], roll);
        }
    };
    deal(MoveKind::Attack, kWildHandAttacks);
    deal(MoveKind::Defend, kWildHandDefends);
}

void Combat::setLast(const char* name, int dmg, Side side, TurnKind kind) {
    lastMoveName_ = name;
    lastCutOffRun_ = false;
    lastDamage_ = dmg;
    lastByPlayer_ = side == Side::Player;
    lastKind_ = kind;
    if (lastWasStrike()) strikeCount_++;
}

// Uniform over the slots `pool` allows. One rng() when there is a choice, and -1 when none.
int Combat::pickSlot(const Combatant& self, SlotPool pool) {
    const int n = static_cast<int>(self.moves.size());
    auto eligible = [&](int i) {
        if (self.holds(i)) return false;
        if (pool == SlotPool::AnyButLast && i == self.lastMoveIdx) return false;
        if (pool == SlotPool::AnyTrick) return moveIsTrick(*self.moves[i]);
        return pool != SlotPool::AnyAttack || self.moves[i]->kind == MoveDef::Kind::Attack;
    };
    int span = 0;
    for (int i = 0; i < n; ++i)
        if (eligible(i)) ++span;
    if (span <= 0) return -1;
    const int target = static_cast<int>(rng() % static_cast<uint32_t>(span));
    int seen = 0;
    for (int i = 0; i < n; ++i) {
        if (!eligible(i)) continue;
        if (seen == target) return i;
        ++seen;
    }
    return -1;
}

bool braceOnlyDefend(const MoveDef& m) {
    // What a wildcard rolls may be a trap or a spawn.
    if (moveIsWildcard(m)) return false;
    return m.kind == MoveDef::Kind::Defend && m.hardenCap == 0 && !moveWorksOnBubble(m) &&
           m.trapArm == 0 && m.replicaSpawn == 0;
}

int Combat::chooseMove(Combatant& self) {
    const int n = static_cast<int>(self.moves.size());
    if (n <= 1) return 0;
    // How much a pet attacks comes from how many attacks it carries: there is no other dial.
    int idx = pickSlot(self, SlotPool::AnyButLast);
    // Two moves with one held: the other is cast twice running.
    if (idx < 0) idx = pickSlot(self, SlotPool::Any);
    // Bracing again under a brace that still stands is swung for instead, if the kit has any attack,
    // even the last one.
    if (self.guard > 0 && braceOnlyDefend(*self.moves[idx])) {
        const int atk = pickSlot(self, SlotPool::AnyAttack);
        if (atk >= 0) idx = atk;
    }
    return idx;
}

// The stronger of the two DoTs stays, so a poisoned bubble struck every turn stays a small thing.
static void plantDot(Combatant& c, int per, int turns) {
    if (per * turns <= c.dotPerTurn * c.dotTurnsLeft) return;
    c.dotPerTurn = per;
    c.dotTurnsLeft = turns;
}

// A rider's DoT stacks, on the longer clock, so recasting one is never a wasted turn.
static void stackDot(Combatant& c, int per, int turns) {
    if (per <= 0) return;   // a rider cut to nothing buys no extra turns
    c.dotPerTurn = (c.dotTurnsLeft > 0 ? c.dotPerTurn : 0) + per;
    c.dotTurnsLeft = std::max(c.dotTurnsLeft, turns);
}

// Net Neutrality (crew Exploit): this fighter's Power, Defense, Speed and max Health cannot be
// lowered. Every site that would asks. Health itself is not covered.
static bool statsFloored(const Combatant& c) {
    return c.crewExploit.holds(CrewExploitKind::ResetStatsAndFloor);
}

// THE HIT PIPELINE: one damage value carried through named phases, most of them optional. Their
// order is what makes several of them right, and the gates hold it (test_pipeline_* in
// test_combat.cpp).
void Combat::applyEffect(Combatant& actor, Combatant& target, const MoveDef* mv,
                         Side side, int moveIdx) {
    target.mirrorFired = false;
    target.poolAbsorbedHit = false;
    workTheNote(actor, *mv);
    if (mv->kind != MoveDef::Kind::Attack) {
        applyDefend(actor, target, *mv, side);
        return;
    }

    if (mv->tearDownPct > 0) tearDown(target, mv->tearDownPct);

    int dmg = swingDamage(actor, *mv, side);
    lastWasRider_ = dmg <= 0;
    // A replica that takes the hit ends the turn. The caster is still paid: it dealt damage.
    if (replicaAte(actor, target, *mv, dmg, side)) {
        payCaster(actor, target, *mv, /*dealt=*/dmg);
        return;
    }

    // Health T2: a share of its own max Health rides every hit. A pure rider is not one.
    if (mv->power > 0)
        dmg += actor.maxHealth * actor.ownHealthDamagePct / 100;
    const int baseDmg = dmg;   // before mitigation
    if (holdForRansom(actor, target, baseDmg)) {
        stripArmour(actor, target, *mv);
        payCaster(actor, target, *mv, /*dealt=*/baseDmg);
        closeSwing(actor, target, *mv, baseDmg, side, TurnKind::RansomedStrike);
        return;
    }
    int wallAbsorbed = 0;
    dmg = mitigate(actor, target, *mv, dmg, baseDmg, wallAbsorbed);
    dmg = capAndSplit(actor, target, dmg, moveIdx);
    const int dealt = dmg;
    if (dmg > 0 && target.shieldHp > 0)
        plantDot(actor, target.bubbleDot * (100 - actor.mods.mag(ModEffect::FaradayCut)) / 100,
                 target.bubbleDotTurns);
    const bool bubbled = target.shieldHp > 0;
    dmg = soakShieldPool(target, dmg);
    // Here and not in the soak, so a ransom still pays through a bubble. Its riders land.
    if (bubbled && target.mods.mag(ModEffect::BubbleNoSpill) > 0) dmg = 0;
    dmg = springTrojanTrap(actor, target, dmg, baseDmg);
    // Below 0 is allowed, here and wherever Health is spent: a death-save weighs how far
    // (checkOutcome, which owns the floor).
    target.health -= dmg;

    applyRetaliation(actor, target, dmg, wallAbsorbed);
    payCaster(actor, target, *mv, dealt);
    closeSwing(actor, target, *mv, dmg, side, TurnKind::Strike);
}

// How every swing ends, held or landed.
void Combat::closeSwing(Combatant& actor, Combatant& target, const MoveDef& mv, int dmg,
                        Side side, TurnKind kind) {
    if (mv.ransomCashPct > 0 && actor.ransomPool > 0 && target.health > 0) {
        const int paid = collectRansom(actor, target, mv.ransomCashPct);
        if (kind == TurnKind::Strike) dmg += paid;
    }
    applyDeathBlast(actor, target);
    if (mv.sleeps) actor.sleeper = &mv;
    setLast(mv.displayName, dmg, side, kind);
    applyOnHitRiders(actor, target, mv);
}

// The Health inside a bubble and the pet are left alone: this undoes what was BUILT.
void Combat::tearDown(Combatant& target, int pct) {
    drainShield(target, target.shieldHp * pct / 100);
    if (!statsFloored(target)) target.stackDefenseBonus -= target.stackDefenseBonus * pct / 100;
    if (target.trojanTrapCount > 0) --target.trojanTrapCount;
    if (target.backdoorMarks > 0) --target.backdoorMarks;
    for (int down = std::max(1, target.wormReplicaCount * pct / 100);
         down > 0 && target.wormReplicaCount > 0; --down)
        target.wormReplicas[--target.wormReplicaCount] = WormReplica{};
}

// A turn spent bracing turns the held ransom into Power, without spending it.
void Combat::workUp(Combatant& actor) {
    actor.powerMultPct +=
        actor.ransomPool * kRansomBracePowerPctByStage[stageIndex(actor.stage)] / 100;
}

// Malbeast In The Middle (crew Exploit): whoever holds it also gets each buff the other side casts
// on itself. Not a siphon's gain, which would only hand the holder back its own stat.
static bool copiesBuffs(const Combatant& watcher) {
    return watcher.crewExploit.holds(CrewExploitKind::MirrorEnemyBuffs);
}

// What a cast adds to a stack at `held`: its gain, up to the move's own cap.
static int stackRoom(int held, int gain, int cap) {
    return std::max(0, std::min(gain, cap - held));
}

// Hardened DEF, for the fight, up to `cap`.
static void stackDefense(Combatant& actor, Combatant& watcher, int by, int cap) {
    const int gain = stackRoom(actor.stackDefenseBonus, by, cap);
    actor.stackDefenseBonus += gain;
    if (copiesBuffs(watcher)) watcher.stackDefenseBonus += gain;
}

// What a siphon takes from a stat at `have`: what it asked for, or all there is above the floor.
// The thief is paid only what was taken.
//
// Copy Protection (mod) cuts what was asked for.
static int guardedSteal(const Combatant& target, int pct) {
    return pct * (100 - target.mods.mag(ModEffect::StealGuardPct)) / 100;
}
template <typename T>
static T siphonable(T have, T asked, T floor) {
    return std::min(asked, std::max(T(0), have - floor));
}

// The thief gains kStealPowerGainPct of what left.
void Combat::siphonPower(Combatant& actor, Combatant& target, int pct) {
    pct = guardedSteal(target, pct);
    const int stolen = siphonable(target.powerMultPct, target.powerMultPct * pct / 100,
                                  kStealPowerFloorPct);
    actor.powerMultPct += stolen * kStealPowerGainPct / 100;
    target.powerMultPct -= stolen;
}

// What a swing pays its caster. It needs only to have dealt damage to something (Health, a bubble,
// a worm copy, a trap), so a kit that ramps goes on ramping into a wall and in time out-hits it.
void Combat::payCaster(Combatant& actor, Combatant& target, const MoveDef& mv, int dealt) {
    if (dealt <= 0) return;
    actor.defense +=
        actor.ransomPool * kRansomStrikeDefensePctByStage[stageIndex(actor.stage)] / 100;
    applyStealTrack(actor, target, mv);
    // After the steal, so the hit that sets the hook is not one that reels.
    if (hasLinePassive(actor.linePassives, LinePassive::Lure)) setTheHook(actor, target, mv);
    applyCrewOnHit(actor, dealt);
    stackLockoutPower(actor, target, mv);
    if (mv.hardenOnHit > 0)
        stackDefense(actor, target, mv.hardenOnHit * actor.livePower() / 100, mv.hardenCap);
    if (mv.guardOnHit > 0) {
        const int braced = mv.guardOnHit * actor.defenseMultPct / 100;
        actor.guard += braced;
        if (copiesBuffs(target)) target.guard += braced;
    }
}

void Combat::setTheHook(Combatant& actor, Combatant& target, const MoveDef& mv) {
    if (!moveIsLure(mv)) return;
    if (actor.shieldHp > 0) {
        int first = 0;
        if (actor.mods.spend(ModEffect::FirstHookTrust)) {
            first = actor.mods.mag(ModEffect::FirstHookTrust);
            if (!statsFloored(target))
                siphonMaxHealth(actor, target, actor.mods.mag2(ModEffect::FirstHookTrust));
        }
        actor.trust = std::min(kPhishTrustMax, actor.trust + 1 + mv.trustGain + first);
        actor.conDoubled = actor.conDoubled || mv.doublesCon;
        return;
    }
    // Sent with nothing to hide behind, it goes toward the next disguise.
    if (mv.trustGain <= 0 || actor.bubbleBackIn <= 0) return;
    actor.bubbleBackIn -= mv.trustGain;
    if (actor.bubbleBackIn <= 0) regrowBubble(actor);
}

// What the swing is worth before the far side has any say, so nothing here reads the target.
int Combat::swingDamage(Combatant& actor, const MoveDef& mv, Side side) {
    int mult = actor.livePower();
    // Extortion Ledger (mod): more, the more ransom is still owed.
    if (actor.ransomPool > 0) {
        const int owed = actor.mods.mag2(ModEffect::ExtortionLedger);
        mult += owed * (100 + ledgerGrudgePct(actor)) / 100;
    }
    // Meltdown Core (mod): a comeback while low.
    if (healthPct(actor) <= actor.mods.mag(ModEffect::LowHealthPowerPct))
        mult += actor.mods.mag2(ModEffect::LowHealthPowerPct);
    int dmg = (mv.power + mv.powerPerCopy * actor.wormReplicaCount) * mult / 100;
    dmg += wormReplicaDamage(actor);
    if (side == Side::Enemy) dmg = dmg * actor.enemyDamageMultPct / 100;
    // Speed T1. The fight has one opening blow, whoever lands it and whatever it hits.
    if (dmg > 0 && !firstHitLanded_) {
        firstHitLanded_ = true;
        dmg *= actor.firstStrikeMult;
    }
    return dmg;
}

// A worm is harder to BE the one hit, and not tougher: the hit is aimed at the parent or at one of its
// replicas. Aimed at a replica, what that one does not use rolls on through the swarm, so a bigger
// swarm is more to swat. None of it goes on to the parent. True when one was hit.
bool Combat::replicaAte(Combatant& actor, Combatant& target, const MoveDef& mv, int dmg,
                        Side side) {
    if (target.wormReplicaCount <= 0) return false;
    // There is nothing to stand in front of when a cast deals no damage, so a pure rider
    // (move_defs.h) goes past the swarm to the pet that owns it.
    if (dmg <= 0) return false;
    const int victim = wormTargetPick(target, rng());
    if (victim < 0) return false;
    const int n = target.wormReplicaCount;
    int left = dmg, bitten = 0;
    for (int i = 0; i < n && left > 0; ++i) {
        WormReplica& r = target.wormReplicas[(victim + i) % n];
        const int took = std::min(left, r.health);
        r.health -= took;
        left -= took;
        if (r.defender) bitten += took;
    }
    const int bite = defendedDamage(
        bitten * kWormDefenderBitePctByStage[stageIndex(target.stage)] / 100, actor.liveDefense());
    if (bite > 0) lastBacklash_ = {Backlash::From::Swarm, hurt(actor, bite)};
    if (target.mods.mag(ModEffect::CopyThorns) > 0) prick(actor, target);
    buryReplicas(target, side == Side::Enemy);
    setLast(mv.displayName, dmg - left, side, TurnKind::SwarmedStrike);
    return true;
}

// Packs the live ones down in order, which frees the slots of the dead.
void Combat::buryReplicas(Combatant& worm, bool onPlayer) {
    WormKill kill;
    kill.onPlayer = onPlayer;
    int live = 0;
    for (int i = 0; i < worm.wormReplicaCount; ++i) {
        const WormReplica r = worm.wormReplicas[i];
        if (r.health > 0) worm.wormReplicas[live++] = r;
        else ++(r.defender ? kill.defenders : kill.attackers);
    }
    for (int i = live; i < worm.wormReplicaCount; ++i) worm.wormReplicas[i] = WormReplica{};
    worm.wormReplicaCount = live;
    if (kill.happened()) lastWormKill_ = kill;
}

namespace {

// A hit's armour pierce: the move's, the mod's and Power T2's, one after another, so no stack of
// them reaches the whole wall. Only a rating above zero has anything to pierce, and Defence T1 cuts
// each of them back first.
class Pierce {
public:
    Pierce(const Combatant& actor, const Combatant& target, const MoveDef& mv)
        : pct_{mv.armorPiercePct, actor.mods.mag(ModEffect::ArmorPiercePct), actor.piercePct},
          resistPct_(target.pierceResistPct) {}

    int through(int value) const {
        if (value <= 0) return value;
        for (int pct : pct_) value = value * (100 - pct * (100 - resistPct_) / 100) / 100;
        return value;
    }

private:
    int pct_[3];
    int resistPct_;
};

// The crew's charges go before RAID Mirror: those cost an Exploit. False when it has neither.
bool negateHit(Combatant& target) {
    if (target.crewExploit.armed(CrewExploitKind::NegateNextHits)) --target.crewExploit.charges;
    else if (!target.mods.spend(ModEffect::RaidMirror)) return false;
    target.mirrorFired = true;
    return true;
}

// Canary Trap (mod): a cut on the first hit to land, which nothing pierces.
int springCanary(Combatant& target, int dmg) {
    ModState* canary = target.mods.find(ModEffect::FirstHitCutPct);
    if (dmg <= 0 || !canary || canary->pending <= 0) return dmg;
    --canary->pending;
    return std::max(0, dmg * (100 - canary->mag) / 100);
}

// A brace takes one hit. Returns what is left of the hit.
int spendBrace(const Combatant& actor, Combatant& target, const Pierce& pierce, int dmg) {
    int brace = pierce.through(target.guard);
    // Power T3. After the pierces, which Defence can resist and this it cannot.
    brace = brace * (100 - actor.guardSmashPct) / 100;
    // Defence T2: some of what the hit did not use stays up.
    target.guard = std::max(0, brace - dmg) * target.braceRetainPct / 100;
    return std::max(0, dmg - brace);
}

}  // namespace

// The hit negated outright, or put through the rating, the canary, the brace and the floor.
// `wallAbsorbed` is what the wall ate, which Defence T3 pays out of.
int Combat::mitigate(Combatant& actor, Combatant& target, const MoveDef& mv, int dmg,
                     int baseDmg, int& wallAbsorbed) {
    if (dmg > 0 && negateHit(target)) {
        dmg = 0;
    } else {
        stripArmour(actor, target, mv);
        const Pierce pierce(actor, target, mv);
        dmg = defendedDamage(dmg, pierce.through(target.liveDefense()));
        dmg = springCanary(target, dmg);
        // A pure rider has no hit for the brace to spend itself on, so it stays up whole.
        if (target.guard > 0 && baseDmg > 0) dmg = spendBrace(actor, target, pierce, dmg);
        // At least 1 always gets through, so no wall is past chipping.
        if (baseDmg > 0) dmg = std::max(1, dmg);
        wallAbsorbed = std::max(0, baseDmg - dmg);
    }
    return dmg;
}

// Three mods on what mitigation left, in the order they compose.
int Combat::capAndSplit(Combatant& actor, Combatant& target, int dmg, int moveIdx) {
    // Prowlware: the first to land is multiplied by how its move ranks in the kit.
    if (dmg > 0 && actor.mods.spend(ModEffect::FirstStrikeRankMult)) {
        dmg *= std::max(1, attackPowerRank(actor.moves, moveIdx));
    }
    // ECC Memory: a ceiling on any one hit.
    const int hitCap = target.mods.mag(ModEffect::MaxHitCapPct);
    if (hitCap > 0 && dmg > hitCap) dmg = hitCap;
    // Load Balancer: part of a big hit waits for the victim's next turn (payTurnStartDebts).
    if (ModState* lb = target.mods.find(ModEffect::LoadBalance); lb && dmg >= lb->mag) {
        const int deferred = dmg * lb->mag2 / 100;
        lb->pending += deferred;
        dmg -= deferred;
    }
    return dmg;
}

// Broken, it takes the con with it.
void Combat::drainShield(Combatant& c, int by) {
    if (by <= 0) return;
    c.shieldHp -= by;
    if (c.shieldHp > 0) return;
    c.bubbleBackIn = std::max(1, kPhishRegrowTurns - c.bubbleSooner);
    c.conDoubled = false;
    if (c.trust == 0) return;
    lastFoundOut_ = {/*happened=*/true, c.conCovered, /*onPlayer=*/&c == &player_};
    c.trust = c.conCovered ? c.trust - 1 : 0;
    c.conCovered = false;
}

// Counted at the pet's own turns, stunned or not.
void Combat::regrowBubble(Combatant& c) {
    c.shieldHp = c.wholeBubble();
    c.trust = std::min(kPhishTrustMax, c.trust + c.mods.mag(ModEffect::RegrownTrust));
}

void Combat::growBubble(Combatant& c) {
    if (!hasLinePassive(c.linePassives, LinePassive::Lure) || c.shieldHp > 0) return;
    if (c.bubbleBackIn <= 0) c.shieldHp = c.wholeBubble();   // its first
    else if (--c.bubbleBackIn == 0) regrowBubble(c);
}

void Combat::workOnBubble(Combatant& actor, Combatant& target, const MoveDef& mv) {
    const auto upgrade = [](int& have, int by) {
        have = std::min(have + by, by * kPhishUpgradeCap);
    };
    if (mv.bubbleMendPct > 0) {
        upgrade(actor.bubbleThickPct, mv.bubbleThickPct);
        // Past whole is allowed, and pays nothing until it is worn back down (liveTrust).
        const int mend = actor.wholeBubble() * mv.bubbleMendPct / 100;
        if (actor.shieldHp > 0) actor.shieldHp += mend;
        if (copiesBuffs(target)) target.shieldHp += mend;
    }
    if (mv.bubbleSooner > 0) {
        actor.conCovered = true;
        upgrade(actor.bubbleSooner, mv.bubbleSooner);
    }
    if (mv.bubbleDot > 0) {
        upgrade(actor.bubbleDot, mv.bubbleDot);
        actor.bubbleDotTurns = mv.bubbleDotTurns;
    }
}

// The Obfuscation pool (Phishing): a second Health bar. A hit it covers whole lands no riders
// either, and the counter to that is a pure rider, which has no damage to soak.
int Combat::soakShieldPool(Combatant& target, int dmg) {
    if (dmg <= 0 || target.shieldHp <= 0) return dmg;
    const int soaked = std::min(dmg, target.shieldHp);
    target.poolAbsorbedHit = soaked == dmg;
    drainShield(target, soaked);
    return dmg - soaked;
}

// Damage that is not a swing: what comes back at an attacker, or comes due. A bubble soaks it like any
// other. Rot is the exception, and is never sent through here. Returns what reached the Health.
int Combat::hurt(Combatant& c, int dmg) {
    const int landed = soakShieldPool(c, dmg);
    c.health -= landed;
    return landed;
}

// Deadman Switch (mod), once a fight. If both go down it is a Win (checkOutcome).
void Combat::applyDeathBlast(Combatant& actor, Combatant& target) {
    if (target.health <= 0 && target.mods.spend(ModEffect::DeathBlast))
        hurt(actor, target.mods.mag(ModEffect::DeathBlast));
}

void Combat::applyCrewOnHit(Combatant& actor, int dmg) {
    // Escalation: the damage becomes Power, without a cap, a charge for each hit.
    if (actor.crewExploit.armed(CrewExploitKind::PowerByDamageDealt)) {
        actor.stackPowerBonus += dmg;
        --actor.crewExploit.charges;
    }
    // Protection Racket: by the holder's turns and not its hits, so arming it early is a gamble.
    if (actor.crewExploit.ticking(CrewExploitKind::LeechOnHit)) {
        const int rake = dmg * kCrewRakePct / 100;
        actor.heal(rake > 0 ? rake : 1);   // a hit that landed always pays something
    }
}

void Combat::stackLockoutPower(Combatant& actor, Combatant& target, const MoveDef& mv) {
    const int gain = stackRoom(actor.stackPowerBonus, mv.stackPowerPct, mv.stackPowerCap);
    actor.stackPowerBonus += gain;
    if (copiesBuffs(target)) target.stackPowerBonus += gain;
}

// The stun, the scramble and the DoT a hit leaves. A rider rides on damage, so whatever ate all the
// damage ate these too. The way through is a cast that is nothing but the rider (move_defs.h).
void Combat::applyOnHitRiders(const Combatant& by, Combatant& target, const MoveDef& mv) {
    if (target.mirrorFired || target.poolAbsorbedHit) return;
    if (target.lockedTurnsLeft == 0) {
        int k = mv.lockTurns;
        const int watchdog = target.mods.mag(ModEffect::WatchdogClamp);
        if (watchdog > 0 && k > watchdog) k = watchdog;
        if (k > 0 && stunLands(target)) {
            target.lockedTurnsLeft = k;
            target.lockResist += k;
        }
    }
    // It never shortens one already running. Crib Sheet refuses it whole: a list cannot be half
    // scrambled.
    if (target.mods.mag(ModEffect::ScrambleWard) <= 0)
        target.scrambleTurns = std::max(target.scrambleTurns, mv.scrambleTurns);
    const int faradayCut = target.mods.mag(ModEffect::FaradayCut);
    const int rot = mv.dotDamage + mv.dotPerCopy * by.wormReplicaCount;
    stackDot(target, rot * (100 - faradayCut) / 100, mv.dotTurns);
}

// How much a brace holds. A Cipher row goes by POWER, where every other goes by Defense: a point in
// Defense is toughness now, and one in Power is toughness later, for a pet that lives to harden.
static int bracedBy(const Combatant& c, const MoveDef& mv) {
    return mv.power * (mv.hardenCap > 0 ? c.livePower() : c.defenseMultPct) / 100;
}

// The copies already there. The one this cast adds comes after, and whole (spawnFrom).
void Combat::tendSwarm(Combatant& actor, const MoveDef& mv) {
    for (int i = 0; i < actor.wormReplicaCount; ++i) {
        WormReplica& r = actor.wormReplicas[i];
        r.health = std::min(r.maxHealth, r.health + r.maxHealth * mv.copyMendPct / 100);
    }
    if (mv.copiesGuard) callReplicasHome(actor, mv);
}

void Combat::applyDefend(Combatant& actor, Combatant& target, const MoveDef& mv,
                         Side side) {
    workUp(actor);   // first: a Cipher brace is only as thick as its caster is mean
    brace(actor, target, mv);
    if (mv.hardenCap > 0) {
        actor.hardening.amount += bracedBy(actor, mv);
        actor.hardening.cap = mv.hardenCap;
    }
    if (mv.trapArm > 0) layTrojanTrap(actor, mv);
    tendSwarm(actor, mv);
    setLast(mv.displayName, 0, side, TurnKind::Plain);
}

void Combat::brace(Combatant& actor, Combatant& target, const MoveDef& mv) {
    if (moveWorksOnBubble(mv)) {
        workOnBubble(actor, target, mv);
        return;
    }
    const int braced = bracedBy(actor, mv);
    // A Worm's defend is the body it puts on the board (spawnFrom). It braces only when every
    // slot is full, so the turn still does something.
    if (mv.replicaSpawn && wormHasRoom(actor)) return;
    actor.guard += braced;
    if (copiesBuffs(target)) target.guard += braced;
}

// Cipher: the brace nobody used becomes Defense for the rest of the fight, up to the move's cap.
void Combat::hardenBrace(Combatant& actor, Combatant& target) {
    const HardeningBrace brace = actor.hardening;
    actor.hardening = {};
    if (brace.cap <= 0) return;
    const int unused = std::min(brace.amount, actor.guard);
    actor.guard -= unused;
    stackDefense(actor, target, unused, brace.cap);
}

// Over the cap, the oldest drops.
void Combat::layTrojanTrap(Combatant& actor, const MoveDef& mv) {
    if (actor.trojanTrapCount >= kTrojanTrapCap) {
        for (int i = 1; i < kTrojanTrapCap; ++i) actor.trojanTraps[i - 1] = actor.trojanTraps[i];
        actor.trojanTrapCount = kTrojanTrapCap - 1;
    }
    actor.trojanTraps[actor.trojanTrapCount++] = &mv;
}

// What the target deals back for being hit. `dmg` is what landed and `wallAbsorbed` what its wall
// ate, and it is paid for each.
void Combat::applyRetaliation(Combatant& actor, Combatant& target, int dmg, int wallAbsorbed) {
    hurt(actor, wallAbsorbed * target.backscatterPct / 100);   // Defence T3
    if (dmg > 0) prick(actor, target);
}

void Combat::prick(Combatant& actor, const Combatant& target) {
    hurt(actor, target.mods.mag(ModEffect::Thorns));   // Honeytoken
    // Tripwire: the same, while critically low, on top of any Honeytoken.
    if (healthPct(target) <= target.mods.mag2(ModEffect::ConditionalThorns))
        hurt(actor, target.mods.mag(ModEffect::ConditionalThorns));
}

// Before the hit is weighed, so the strike lands on what it just bared. The one thing beside a siphon
// that lowers a rating, and the only one that takes it below zero, so no wall can out-invest it
// (tunables.h).
//
// With nothing left to take off, a Trojan is through: it marks the Backdoor, as a sprung trap does.
void Combat::stripArmour(Combatant& actor, Combatant& target, const MoveDef& mv) {
    if (mv.stripDefense <= 0 || statsFloored(target)) return;
    const bool bare = target.liveDefense() <= 0;
    bareArmour(actor, target, mv);
    if (bare) markBackdoor(actor, 1);
}

void Combat::bareArmour(const Combatant& by, Combatant& target, const MoveDef& mv) {
    if (mv.stripDefense <= 0 || statsFloored(target)) return;
    const int depth = mv.stripDefense + mv.stripPerMark * by.backdoorMarks +
                      by.mods.mag(ModEffect::DeeperStrips);
    target.defense -= std::max(1, depth * by.livePower() / 100);
}

void Combat::markBackdoor(Combatant& trojan, int marks) {
    if (hasLinePassive(trojan.linePassives, LinePassive::Backdoor))
        trojan.backdoorMarks = std::min(kBackdoorMarks, trojan.backdoorMarks + marks);
}

// The top trap spends itself on the hit and throws back what the pet was spared, through the
// attacker's own armour. Returns what is left of the hit.
int Combat::springTrojanTrap(Combatant& actor, Combatant& target, int dmg, int baseDmg) {
    if (baseDmg <= 0 || target.trojanTrapCount <= 0) return dmg;
    const MoveDef* trap = target.trojanTraps[--target.trojanTrapCount];
    dmg = dmg * (100 - trap->trapReflectPct) / 100;
    // First, so what it throws lands on the pet it just bared. The trap's own marks are all it pays.
    bareArmour(target, actor, *trap);
    // Prowlware can leave more than it began with, which nothing stopped.
    const int spared = std::max(0, baseDmg - dmg);
    lastBacklash_ = {Backlash::From::Trap,
                     hurt(actor, defendedDamage(spared, actor.liveDefense()))};
    markBackdoor(target, trap->trapMarks);
    return dmg;
}

// What a cast does to its own pet's ransom, before its brace is measured against the pool. A ransom is
// stretched once, or a pet that stretched it every turn would never have to take it.
void Combat::workTheNote(Combatant& actor, const MoveDef& mv) {
    if (!hasLinePassive(actor.linePassives, LinePassive::RansomNote)) return;
    if (mv.armsRansom) actor.ransomArmed = true;
    actor.ransomPool += actor.ransomPool * mv.ransomRaisePct / 100;
    if (!mv.stretchesRansom || actor.ransomStretched) return;
    actor.ransomStretched = true;
    if (actor.ransomPool > 0) ++actor.ransomTurnsLeft;
}

// Ransom Note, with its window open, holds the hit at full strength for collectRansom. Only the
// number waits: the riders still land. A brace that arms a second hit adds it to the same clock.
bool Combat::holdForRansom(Combatant& actor, Combatant& target, int dmg) {
    if (dmg <= 0 || !target.ransomArmed) return false;
    if (target.ransomPool == 0) {
        lastProvoked_ = {/*happened=*/true, /*onPlayer=*/&target == &player_};
        for (int i = 0; i <= target.mods.mag(ModEffect::MoreLockedTricks); ++i) holdATrick(actor);
    }
    target.ransomPool += dmg;
    if (target.ransomTurnsLeft == 0) {
        target.ransomTurnsLeft =
            std::max(1, kRansomHoldTurns - target.ransomPips) + (target.ransomStretched ? 1 : 0);
        target.ransomPips = 0;
    }
    target.ransomArmed = false;
    return true;
}

// A wind-up or a follow-up already under way still lands: only a new pick is refused.
void Combat::holdATrick(Combatant& owner) {
    const int held = owner.heldCount();
    if (held >= kLockedTricksMax || held + 1 >= static_cast<int>(owner.moves.size())) return;
    const int idx = pickSlot(owner, SlotPool::AnyTrick);
    if (idx < 0) return;
    owner.heldMoves |= 1u << idx;
    lastProvoked_.held[held] = owner.moves[idx];
}

// One side's payment, through what it is WEARING. Not its brace, which answers a swing. Returns
// what it cost.
static int throughArmour(const Combatant& c, int due) {
    const int dmg = std::max(1, defendedDamage(due, c.liveDefense()));
    const int hitCap = c.mods.mag(ModEffect::MaxHitCapPct);
    return hitCap > 0 ? std::min(dmg, hitCap) : dmg;
}

// Both sides take the pool, and the ransomer has had the wait to harden in. What its armour turns
// away the rival pays on top, so Defense is the line's payout as Power is its armour (bracedBy). The
// rival pays first: if that drops it there is nobody left to hold the pet to its half. Returns what
// the rival paid.
int Combat::collectRansom(Combatant& actor, Combatant& target, int pct) {
    const int due = std::max(1, actor.ransomPool * pct / 100);
    actor.ransomPool = 0;
    actor.ransomTurnsLeft = 0;
    actor.ransomStretched = false;
    target.heldMoves = 0;
    const int turnedAway = std::max(0, due - defendedDamage(due, actor.liveDefense()));
    const int paid = soakShieldPool(target, throughArmour(target, due + turnedAway));
    target.health -= paid;
    lastBacklash_.from = Backlash::From::Ransom;
    if (target.health <= 0) return paid;
    lastBacklash_.cost = hurt(actor, throughArmour(actor, due));
    return paid;
}

// What a lure takes. The Phishing Rod wants a hooked rival.
static int reelPct(const Combatant& actor, const MoveDef& mv, int pct) {
    if (!mv.reels) return pct;
    pct = conTakes(actor, pct);
    if (actor.liveTrust() > 0) pct = pct * (100 + actor.mods.mag(ModEffect::StealAmplifyPct)) / 100;
    return std::min(pct, kPhishLureMaxPct);
}

// Every steal* field a move carries pays out by itself. A steal is a transfer, so a floored target
// (statsFloored) pays the thief nothing.
void Combat::applyStealTrack(Combatant& actor, Combatant& target, const MoveDef& mv) {
    if (statsFloored(target)) return;
    siphonPower(actor, target, reelPct(actor, mv, mv.stealPowerPct));
    siphonDefense(actor, target, mv.stealDefensePct);
    siphonMaxHealth(actor, target, reelPct(actor, mv, mv.stealMaxHpPct));
}

// A rating already below zero has nothing to give.
void Combat::siphonDefense(Combatant& actor, Combatant& target, int pct) {
    const int stolen = std::max(0, target.defense * guardedSteal(target, pct) / 100);
    actor.defense += stolen;
    target.defense -= stolen;
}

// The Health inside the ceiling crosses with it, or the thief gains room it cannot fill.
void Combat::siphonMaxHealth(Combatant& actor, Combatant& target, int pct) {
    const int stolen = target.maxHealth * guardedSteal(target, pct) / 100;
    if (stolen >= target.maxHealth) return;
    target.maxHealth -= stolen;
    target.health = std::min(target.health, target.maxHealth);
    actor.maxHealth += stolen;
    actor.health += stolen;
}

bool Combat::ransomArmRolls(const Combatant& c) {
    return hasLinePassive(c.linePassives, LinePassive::RansomNote) &&
           rolls(kRansomArmPctByStage[stageIndex(c.stage)]);
}

bool Combat::stunLands(const Combatant& target) {
    const int pct = stunLandPct(target);
    return pct >= 100 || rolls(pct);   // no resistance, no roll
}

// Shared Resources: a rival crawling with attackers has less left to run on. Derived afresh and not
// taken off the stat, so swatting them gives it back.
void Combat::clogSpeeds() {
    const auto clog = [](Combatant& c, const Combatant& rival) {
        c.clogPct = statsFloored(c) ? 0 : wormClog(rival);
    };
    clog(player_, enemy_);
    clog(enemy_, player_);
}

void Combat::spawnFrom(Combatant& actor, const MoveDef& mv) {
    if (mv.replicaSpawn && wormHasRoom(actor)) spawnReplica(actor, mv);
}

// It needs no cast and no turn, so a stunned worm spreads too. It does need a copy to spread from.
void Combat::growSwarm(Combatant& actor) {
    if (actor.wormReplicaCount > 0 && actor.swarmRow) spawnFrom(actor, *actor.swarmRow);
}

// Paid at the end of a turn the rival really took, so it has always had its swing at the bubble.
void Combat::handOver(Combatant& hooked, Combatant& phisher) {
    if (phisher.liveTrust() <= 0 || !hasLinePassive(phisher.linePassives, LinePassive::Lure)) return;
    const int share = kPhishTrustPowerPctByStage[stageIndex(phisher.stage)];
    const int amplified = 100 + phisher.mods.mag(ModEffect::StealAmplifyPct);
    const int times = phisher.conDoubled ? 2 : 1;
    if (!statsFloored(hooked)) {
        siphonPower(phisher, hooked, conTakes(phisher, times * share) * amplified / 100);
        siphonMaxHealth(phisher, hooked, times * phisher.liveTrust() *
                                             phisher.mods.mag(ModEffect::HandoverMaxHealthPct));
    }
    phisher.conDoubled = false;
}

bool Combat::backdoorOpen(const Combatant& trojan) {
    return hasLinePassive(trojan.linePassives, LinePassive::Backdoor) &&
           trojan.backdoorMarks >= kBackdoorMarks;
}

// Signal Jammer runs out: the passive is back for the turn after its last. What a wildcard lent
// meanwhile stays.
static void wakeJammed(Combatant& c) {
    if (c.jam.turns > 0) {
        --c.jam.turns;
        return;
    }
    c.linePassives |= c.jam.passives;
    c.polymorphic = c.polymorphic || c.jam.polymorphic;
    c.jam = {};
}

// One fighter's turn, in the order the gates hold (test_pipeline_* in test_combat.cpp).
void Combat::resolveTurn(Combatant& actor, Combatant& target, Side side) {
    wakeJammed(actor);
    if (payTurnStartDebts(actor, side)) return;
    healAtTurnStart(actor);
    growSwarm(actor);
    growBubble(actor);
    // Before the ransom, so the last brace of the wait counts toward collecting it.
    hardenBrace(actor, target);
    if (!settleRansom(actor, target, side)) {
        if (spendStun(actor, side)) return;
        takeCast(actor, target, side);
    }
    handOver(actor, target);
    wakeSleeper(actor, target);
}

// A rival too careful to spring a trap has this coming. What would not spring one is no hit here
// either: a wind-up, a brace, a cast with no damage in it.
void Combat::wakeSleeper(Combatant& actor, Combatant& trojan) {
    const bool hit = lastWasStrike() && !lastWasRider_;
    if (!trojan.sleeper || hit || lastKind_ == TurnKind::Backfire) return;
    const MoveDef& mv = *trojan.sleeper;
    trojan.sleeper = nullptr;
    stackDot(actor, mv.dotDamage * (100 - actor.mods.mag(ModEffect::FaradayCut)) / 100, mv.dotTurns);
    markBackdoor(trojan, 1);
    lastSleeperWoke_ = {/*happened=*/true, /*onPlayer=*/&actor == &player_};
}

void Combat::takeCast(Combatant& actor, Combatant& target, Side side) {
    const TurnCast cast = pickCast(actor, side);
    if (windUpChannel(actor, cast, side)) return;
    if (backfire(actor, target, cast, side)) return;
    absorbCast(actor, cast);
    landCast(actor, target, cast, side);
    repeatOnFailover(actor, target, cast, side);
}

bool Combat::payTurnStartDebts(Combatant& actor, Side side) {
    // Load Balancer's share of an earlier hit. A fatal one ends the turn.
    if (ModState* lb = actor.mods.find(ModEffect::LoadBalance); lb && lb->pending > 0) {
        const int due = hurt(actor, lb->pending);
        lb->pending = 0;
        if (actor.health <= 0) {
            setLast("OVERLOAD", due, side, TurnKind::Plain);
            return true;
        }
    }

    // The DoT, stunned or not.
    if (actor.dotTurnsLeft > 0) {
        actor.dotTurnsLeft--;
        actor.health -= actor.dotPerTurn;
        if (actor.health <= 0) {
            setLast("CORRUPTED", actor.dotPerTurn, side, TurnKind::Plain);
            return true;
        }
    }
    return false;
}

void Combat::healAtTurnStart(Combatant& actor) {
    // After the debts, so healing recovers from the fight and never from the tick that kills.
    actor.heal(actor.mods.mag(ModEffect::RegenPerTurn));

    // Health T3. Of base Health: a heal that grew with the Health it bought ran away.
    if (actor.scrubPct > 0) {
        actor.heal(std::max(1, healthBody(actor) * actor.scrubPct / 100));
    }
}

bool Combat::settleRansom(Combatant& actor, Combatant& target, Side side) {
    // The window is rolled by turn and not by hit, so two devices playing one duel agree on it. It
    // stays open until a hit lands.
    if (!actor.ransomArmed && actor.ransomPool == 0) actor.ransomArmed = ransomArmRolls(actor);

    // Collected on the ransomer's own turns, and it is that turn. Ahead of the stun, so a frozen pet
    // still collects.
    if (actor.ransomTurnsLeft > 0 && --actor.ransomTurnsLeft == 0) {
        if (actor.ransomPool > 0) {
            setLast("RANSOM PAID", collectRansom(actor, target, 100), side, TurnKind::Strike);
            applyDeathBlast(actor, target);
            return true;
        }
    }
    return false;
}

bool Combat::spendStun(Combatant& actor, Side side) {
    if (actor.lockedTurnsLeft > 0) {
        actor.lockedTurnsLeft--;
        setLast("STUN LOCK", 0, side, TurnKind::Stunned);
        return true;
    }
    // Past here the turn is really taken, and only those wear a scramble or a resistance down.
    if (actor.scrambleTurns > 0) actor.scrambleTurns--;
    if (actor.lockResist > actor.lockResistFloor) actor.lockResist--;
    return false;
}

Combat::TurnCast Combat::pickCast(Combatant& actor, Side side) {
    TurnCast cast;
    bool charging = false;
    if (side == Side::Player && forcedMoveIdx_ >= 0) {
        // It may repeat the last move, and it breaks a wind-up or a chain.
        cast.moveIdx = forcedMoveIdx_;
        forcedMoveIdx_ = -1;
        actor.channelMoveIdx = -1;
        actor.chainSlot = -1;
    } else if (actor.channelMoveIdx >= 0) {
        cast.moveIdx = actor.channelMoveIdx;          // committed mid-channel
        charging = true;
    } else {
        cast.moveIdx = chooseMove(actor);
    }
    // The step an entry cast left for this turn, whatever was rolled. `moveIdx` is still the
    // entry's slot, so what keys off the slot finds the move that was equipped.
    if (actor.chainSlot >= 0) {
        cast.chained = actor.chainFollow[actor.chainSlot];
        if (cast.chained) cast.moveIdx = actor.chainSlot;
        actor.chainSlot = -1;
    }
    cast.mv = cast.chained ? cast.chained : actor.moves[cast.moveIdx];

    // METAMORPHIC: a wildcard casts one of the moves this pet could have been. Once and not in a
    // loop, so a wildcard drawn by a wildcard is an ordinary move.
    if (!cast.chained && moveIsWildcard(*cast.mv) &&
        cast.moveIdx < static_cast<int>(actor.wildPools.size())) {
        cast.wild = &actor.wildPools[cast.moveIdx];
        // What a wind-up is charging is what it goes on charging.
        const MoveDef* const drawn =
            charging ? cast.wild->lastRolled : wildPick(*cast.wild, rng());
        if (drawn) {
            cast.mv = drawn;
            // The picker's LOCK band offers what the player last saw come up.
            actor.wildPools[cast.moveIdx].lastRolled = drawn;
            if (!charging && rolls(chimeraPct(actor, *drawn))) cast.mv = &actor.chimera;
        }
    }
    if (cast.mv->replays) cast.mv = replayOf(*cast.mv, seat(opposite(side)));
    return cast;
}

// `mv` itself when there is nothing to repeat: nothing cast yet, another replay, or a wind-up,
// which would have to be charged across turns this one does not have.
const MoveDef* Combat::replayOf(const MoveDef& mv, const Combatant& target) const {
    const MoveDef* last = target.lastCast;
    return last && !last->replays && last->channelTurns <= 1 ? last : &mv;
}

// Backdoor (Trojan): the actor swings with its own Power and hits itself, through its own armour, with
// everything the move carries. After the wind-up, so a charged blow is worth waiting for. A cast with
// no hit in it leaves the door open.
bool Combat::backfire(Combatant& actor, Combatant& target, const TurnCast& cast, Side side) {
    const MoveDef& mv = *cast.mv;
    if (!backdoorOpen(target) || mv.kind != MoveDef::Kind::Attack || mv.power <= 0)
        return false;
    target.backdoorMarks = target.mods.mag(ModEffect::BackdoorFoothold);
    actor.poolAbsorbedHit = actor.mirrorFired = false;
    const int dealt = soakShieldPool(actor, throughArmour(actor, swingDamage(actor, mv, side)));
    actor.health -= dealt;
    lastBacklash_ = {Backlash::From::Backdoor, dealt};
    setLast("BACKDOORED", 0, side, TurnKind::Backfire);
    applyDeathBlast(target, actor);
    applyOnHitRiders(actor, actor, mv);
    actor.lastMoveIdx = cast.moveIdx;
    return true;
}

bool Combat::windUpChannel(Combatant& actor, const TurnCast& cast, Side side) {
    if (cast.mv->channelTurns <= 1) return false;
    if (actor.channelMoveIdx != cast.moveIdx) {   // begin the wind-up
        actor.channelMoveIdx = cast.moveIdx;
        actor.channelLeft = cast.mv->channelTurns - 1;
        actor.lastMoveIdx = cast.moveIdx;
        setLast(cast.mv->displayName, 0, side, TurnKind::WindUp);
        return true;
    }
    if (--actor.channelLeft > 0) {                // still charging
        setLast(cast.mv->displayName, 0, side, TurnKind::WindUp);
        return true;
    }
    actor.channelMoveIdx = -1;                    // detonate this turn
    return false;
}

void Combat::absorbCast(Combatant& actor, const TurnCast& cast) {
    if (cast.mv == &actor.chimera) {
        if (!actor.chimeraSeen) lastChimeraBorn_ = {true, /*onPlayer=*/&actor == &player_};
        actor.chimeraSeen = true;
        return;
    }
    // POLYMORPH, before the cast resolves: the move swings with what absorbing it just paid.
    if (const LinePassives line = cast.wild ? wildBorrowedPassives(*cast.wild, cast.mv) : 0)
        wearLine(actor, line, *cast.mv);
    polymorphAbsorb(actor, cast.mv);
    if (!actor.polymorphic) return;
    const uint32_t before = actor.effectsSeen;
    actor.effectsSeen |= moveEffectMask(*cast.mv);
    // Mutation Engine (mod): pays for each kind of rider cast for the first time, landed or not.
    if (const int per = actor.mods.mag(ModEffect::PolymorphEffectPct); per > 0)
        polymorphPay(actor, cast.mv->kind, per * effectKindCount(actor.effectsSeen & ~before));
}

void Combat::landCast(Combatant& actor, Combatant& target, const TurnCast& cast,
                      Side side) {
    const MoveDef* mv = cast.mv;
    applyEffect(actor, target, mv, side, cast.moveIdx);
    // Tempo refund. Not in applyEffect, which Failover runs a second time.
    if (mv->speedRefundPct > 0) {
        float& gauge = side == Side::Player ? plGauge_ : enGauge_;
        gauge += kSpeedActionThreshold * mv->speedRefundPct / 100.0f;
        // It shortens the wait and never grants an action.
        if (gauge >= kSpeedActionThreshold) gauge = kSpeedActionThreshold - 1;
    }
    // Commit the follow-up. A step never chains onward.
    if (!cast.chained && actor.chainFollow[cast.moveIdx]) actor.chainSlot = cast.moveIdx;
    // Once resolved, so a fresh replica joins the next swing and not this one.
    spawnFrom(actor, *mv);
    actor.lastMoveIdx = cast.moveIdx;
    // Nobody can replay a Chimera Splice: it is made of what its own pet has been through.
    if (mv != &actor.chimera) actor.lastCast = mv;
}

void Combat::repeatOnFailover(Combatant& actor, Combatant& target, const TurnCast& cast,
                              Side side) {
    // FAILOVER (crew Exploit): the cast again, and not the turn, so nothing else is paid twice. A
    // turn that never reached its cast keeps the charge.
    if (!actor.crewExploit.armed(CrewExploitKind::SpareFailover) || target.health <= 0)
        return;
    --actor.crewExploit.charges;
    applyEffect(actor, target, cast.mv, side, cast.moveIdx);
    spawnFrom(actor, *cast.mv);
}

void Combat::checkOutcome() {
    // The one place a fighter is judged down, so the one place a death-save runs. Backup Plan B
    // goes before the Backup Drive, since it cost an Exploit. It restores to half, and pays the
    // overkill back as Power, times the turns it had left.
    auto rallySave = [](Combatant& c) {
        if (c.health > 0 || !c.crewExploit.ticking(CrewExploitKind::DeathSaveRally))
            return;
        const int overkill = -c.health;
        c.health = std::max(1, c.maxHealth / 2);
        c.stackPowerBonus += overkill * c.crewExploit.turns;
        c.crewExploit = CrewExploitState{};
    };
    rallySave(player_);
    rallySave(enemy_);
    if (player_.health <= 0) player_.restoreFromBackup();
    player_.health = std::max(0, player_.health);
    enemy_.health = std::max(0, enemy_.health);
    if (enemy_.health <= 0) outcome_ = Outcome::Win;        // win takes priority
    else if (player_.health <= 0) outcome_ = Outcome::Lose;
    else if (turnsTaken_ >= kCombatTurnCap) {
        // Called on each side's share of its own max Health, cross-multiplied so nothing rounds.
        const int64_t pl = int64_t{player_.health} * enemy_.maxHealth;
        const int64_t en = int64_t{enemy_.health} * player_.maxHealth;
        outcome_ = pl > en ? Outcome::Win : en > pl ? Outcome::Lose : Outcome::Draw;
    }
}

bool Combat::pickNextActor() {
    clogSpeeds();
    // Both gauges fill by pace until one crosses, so turns are dealt in proportion to it. Read
    // afresh each time, since Speed T3 grows with Health lost. Ties go to the player.
    const Pace pace = turnPace(player_, enemy_);
    // Twice over, as a clog can hold the faster of two speed-1 fighters under 1.
    for (int i = 0; i <= 2 * kSpeedActionThreshold; ++i) {
        plGauge_ += pace.a;
        enGauge_ += pace.b;
        const bool pr = plGauge_ >= kSpeedActionThreshold;
        const bool er = enGauge_ >= kSpeedActionThreshold;
        if (pr || er) {
            const bool playerActs = pr && plGauge_ >= enGauge_;
            if (playerActs) plGauge_ -= kSpeedActionThreshold;
            else            enGauge_ -= kSpeedActionThreshold;
            return playerActs;
        }
    }
    return true;   // unreachable: the faster's pace is over a half (kWormClogMaxPct)
}

bool Combat::step() {
    if (outcome_ != Outcome::Ongoing || picker_.isOpen()) return false;
    takeTurn(playerTurn_ ? Side::Player : Side::Enemy);
    playerTurn_ = pickNextActor();   // schedule the next actor by relative speed
    return true;
}

// Scheduled, or handed over by a failed escape: either way it counts the same.
void Combat::takeTurn(Side side) {
    lastWormKill_ = {};
    lastProvoked_ = {};
    lastChimeraBorn_ = {};
    lastBacklash_ = {};
    lastSleeperWoke_ = {};
    lastWasRider_ = false;
    lastFoundOut_ = {};
    // How many turns this side has now taken in a row: a longer run plays quicker (fight.h).
    const bool byPlayer = side == Side::Player;
    if (byPlayer == streakIsPlayer_) ++streakCount_;
    else { streakCount_ = 1; streakIsPlayer_ = byPlayer; }
    // Firing an Exploit by itself (Combatant::autoExploit) is a turn taken.
    Combatant& actor = seat(side);
    if (!fireAutoExploit(actor, side)) resolveTurn(actor, seat(opposite(side)), side);
    ++turnsTaken_;
    checkOutcome();
    tickCrewExploitClocks(side);
}

bool Combat::fireAutoExploit(Combatant& actor, Side side) {
    if (actor.autoExploitFired || actor.autoExploit.kind == CrewExploitKind::None) return false;
    const ExploitCue& cue = actor.autoExploitCue;
    const auto reached = [&](const Combatant& c) { return healthPct(c) <= cue.atHealthPct; };
    if (!reached(actor) &&
        !(cue.watch == ExploitWatch::Either && reached(seat(opposite(side)))))
        return false;
    actor.autoExploitFired = true;
    armCrewExploit(actor, actor.autoExploit, side);
    return true;
}

void Combat::tickCrewExploitClocks(Side acted) {
    // Protection Racket is about the holder's own swings and Backup Plan B about the blows it
    // covers, so they tick on opposite turns. A turn lost to a stun or a bill still counts.
    seat(acted).crewExploit.spendTurn(CrewExploitKind::LeechOnHit);
    seat(opposite(acted)).crewExploit.spendTurn(CrewExploitKind::DeathSaveRally);
}

std::vector<ExploitPicker::Row> Combat::pickerRows() const {
    std::vector<ExploitPicker::Row> rows;
    const auto add = [&](ExploitBand band, size_t i, const char* label) {
        rows.push_back({band, static_cast<int>(i), label,
                        /*held=*/band == ExploitBand::Move &&
                            player_.holds(static_cast<int>(i))});
    };
    for (size_t i = 0; i < player_.moves.size(); ++i)
        add(ExploitBand::Move, i, player_.moves[i] ? player_.moves[i]->displayName : "");
    for (size_t i = 0; i < exploitItems_.size(); ++i)
        add(ExploitBand::Item, i, exploitItems_[i].label);
    for (size_t i = 0; i < player_.wildPools.size(); ++i)
        if (const MoveDef* m = player_.wildPools[i].lastRolled)
            add(ExploitBand::Lock, i, m->displayName);
    if (crewExploit_.label) add(ExploitBand::Crew, 0, crewExploit_.label);
    return rows;
}

void Combat::openPicker(std::vector<ExploitItem> items, CrewExploit crew, SigilSet sigils) {
    if (!exploitReady() || outcome_ != Outcome::Ongoing) return;
    exploitItems_ = std::move(items);
    crewExploit_ = crew;
    if (player_.scrambleTurns > 0) picker_.openScrambled(pickerRows(), sigils, rng_);
    else picker_.open(pickerRows());
}

void Combat::armCrewExploit(Combatant& self, const CrewExploit& x, Side side) {
    self.crewExploit.kind = x.kind;
    switch (x.kind) {
        case CrewExploitKind::NegateNextHits:
        case CrewExploitKind::PowerByDamageDealt:
        case CrewExploitKind::SpareFailover:
            self.crewExploit.charges += x.magnitude;
            break;
        case CrewExploitKind::DeathSaveRally:
        case CrewExploitKind::LeechOnHit:
            self.crewExploit.turns += x.magnitude;
            break;
        case CrewExploitKind::ResetStatsAndFloor:
            // Back to how it walked in, up or down. What it stacked by fighting stays.
            self.powerMultPct = self.basePowerMultPct;
            self.speed = self.baseSpeed;
            self.defense = self.baseDefense;
            break;
        case CrewExploitKind::MirrorEnemyBuffs:
            break;      // being armed is the effect (copiesBuffs)
        case CrewExploitKind::None:
            return;
    }
    // Over whoever fired it, in the move's place. No damage, so no number shows.
    crewExploitLabel(itemPopup_, sizeof(itemPopup_), x.kind, x.magnitude);
    setLast(itemPopup_, 0, side, TurnKind::Plain);
}

// The slot becomes an ordinary one holding what it last rolled. The follow-up is not kept.
void Combat::freezeWildSlot(int slot) {
    player_.moves[slot] = player_.wildPools[slot].lastRolled;
    player_.wildPools[slot] = WildPool{};
    player_.chainFollow[slot] = nullptr;
}

bool Combat::commitPick() {
    const ExploitPicker::Row* pick = picker_.choice();
    if (!pick) return false;
    switch (pick->band) {
        case ExploitBand::Move:
            forcedMoveIdx_ = pick->index;
            break;
        case ExploitBand::Item: {
            // The Health is the fight's. The item and the rest of it are the Game's
            // (takeCommittedItem).
            const ExploitItem& it = exploitItem(pick->index);
            player_.heal(it.heal);
            committedItemId_ = it.id;
            std::snprintf(itemPopup_, sizeof(itemPopup_), "PATCH +%d", it.heal);
            setLast(itemPopup_, 0, Side::Player, TurnKind::Plain);
            break;
        }
        case ExploitBand::Lock:
            freezeWildSlot(pick->index);
            break;
        case ExploitBand::Crew:
            armCrewExploit(player_, crewExploit_, Side::Player);
            break;
    }
    --exploitsLeft_;
    picker_.close();
    return true;
}

const char* Combat::takeCommittedItem() {
    const char* id = committedItemId_;
    committedItemId_ = nullptr;
    return id;
}

void Combat::flee() {
    if (outcome_ != Outcome::Ongoing) return;
    if (stakes_ == Stakes::Safe) {
        outcome_ = Outcome::Fled;
        return;
    }
    // Failing to get away costs a turn.
    if (rolls(kFleeChancePct)) {
        outcome_ = Outcome::Fled;
    } else {
        takeTurn(Side::Enemy);
        lastCutOffRun_ = true;
    }
}

} // namespace mal
