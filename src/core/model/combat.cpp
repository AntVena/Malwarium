#include "core/model/combat.h"
#include "core/model/level_curves.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <utility>

#include "tunables.h"
#include "core/model/lcg.h"
#include "core/model/polymorph.h"
#include "core/model/worm_replicas.h"
#include "core/render/ascii.h"

namespace mal {

uint32_t Combat::rng() {
    return lcgAdvance(rng_) >> 16;
}

bool Combat::rolls(int pct) { return pct > 0 && static_cast<int>(rng() % 100) < pct; }

void Combat::begin(const Combatant& player, const Combatant& enemy, const Terms& terms) {
    player_ = player;
    enemy_ = enemy;
    player_.health = player_.maxHealth;
    if (terms.carryHealth >= 0)
        player_.health = std::max(1, std::min(terms.carryHealth, player_.maxHealth));
    enemy_.health = enemy_.maxHealth;
    stakes_ = terms.stakes;
    outcome_ = Outcome::Ongoing;
    rng_ = terms.seed ? terms.seed : 1u;
    resetTurnState();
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

void Combat::resetTurnState() {
    plGauge_ = 0;
    enGauge_ = 0;
    firstHitLanded_ = false;
    streakCount_ = 0;
    streakIsPlayer_ = true;
    picker_.close();
    forcedMoveIdx_ = -1;
    committedItemId_ = nullptr;
    lastMoveName_ = "";
    lastDamage_ = 0;
    lastByPlayer_ = false;
    lastKind_ = TurnKind::Plain;
    strikeCount_ = 0;
    lastWormKill_ = {};
    lastSeizure_ = {};
}

// What both fighters settle at the opening bell. Each step runs for the player first, since the
// ones that roll share one rng() stream.
void Combat::settleOpening() {
    Combatant* const both[] = {&player_, &enemy_};
    // A bubble carried in arms the frenzy lean as a cast would.
    for (Combatant* c : both) c->raiseShield(0);
    // Race Condition (mod): here, because it needs the fight's seed.
    for (Combatant* c : both) {
        if (rolls(c->mods.mag(ModEffect::GambleBattlePowerPct)))
            c->powerMultPct += c->mods.mag2(ModEffect::GambleBattlePowerPct);
    }
    // Ransom Note: open from the bell. A window the caller opened is never rolled away.
    for (Combatant* c : both) c->ransomArmed = c->ransomArmed || ransomArmRolls(*c);
    // Speed T2 needs both fighters. Before the Worm copies its opponent's speed, and before the
    // baselines, so neither it nor the copy reads as movement during the fight.
    applySpeedRivalry(player_, enemy_);
    syncWormSpeed();
    // What the screen shows changes against, and what Net Neutrality resets to.
    for (Combatant* c : both) {
        c->basePowerMultPct = c->powerMultPct;
        c->baseSpeed = c->speed;
        c->baseDefense = c->defense;
    }
}

void Combat::setLast(const char* name, int dmg, Side side, TurnKind kind) {
    lastMoveName_ = name;
    lastDamage_ = dmg;
    lastByPlayer_ = side == Side::Player;
    lastKind_ = kind;
    if (lastWasStrike()) strikeCount_++;
}

// Uniform over the slots `pool` allows. One rng() when there is a choice, and -1 when none.
int Combat::pickSlot(const Combatant& self, SlotPool pool) {
    const int n = static_cast<int>(self.moves.size());
    const bool attacksOnly = pool == SlotPool::AnyAttack;
    const bool excludeLast =
        pool == SlotPool::AnyButLast && self.lastMoveIdx >= 0 && self.lastMoveIdx < n;
    auto eligible = [&](int i) {
        if (excludeLast && i == self.lastMoveIdx) return false;
        return !attacksOnly || self.moves[i]->kind == MoveDef::Kind::Attack;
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

void Combat::releaseRansomSeizure(Combatant& c) {
    RansomSeizure& seize = c.ransomSeizure;
    if (!seize.holding()) return;
    const int slot = seize.slot;
    if (slot >= 0 && slot < static_cast<int>(c.moves.size())) {
        c.moves[slot] = seize.heldMove;
        if (slot < static_cast<int>(c.chainFollow.size()))
            c.chainFollow[slot] = seize.heldFollow;
    }
    seize = RansomSeizure{};
}

bool braceOnlyDefend(const MoveDef& m) {
    // What a wildcard rolls may be a pool, a trap or a spawn.
    if (moveIsWildcard(m)) return false;
    return m.kind == MoveDef::Kind::Defend && m.stackDefensePct == 0 && m.shieldPool == 0 &&
           m.trapArm == 0 && m.replicaSpawnPct == 0;
}

int Combat::chooseMove(Combatant& self) {
    const int n = static_cast<int>(self.moves.size());
    if (n <= 1) return 0;
    // How much a pet attacks comes from how many attacks it carries: there is no other dial.
    int idx = pickSlot(self, SlotPool::AnyButLast);
    if (idx < 0) return 0;
    // Two Defends are swung for instead, if the kit has any attack, even the last one. The first:
    // a bubble past max Health is already more wall than the fight can spend.
    if (self.moves[idx]->kind != MoveDef::Kind::Attack && rolls(phishFrenzyLeanPct(self))) {
        const int atk = pickSlot(self, SlotPool::AnyAttack);
        if (atk >= 0) idx = atk;
    }
    // The second: bracing again under a brace that still stands.
    if (self.guard > 0 && braceOnlyDefend(*self.moves[idx])) {
        const int atk = pickSlot(self, SlotPool::AnyAttack);
        if (atk >= 0) idx = atk;
    }
    return idx;
}

// The stronger of the two DoTs stays: these never stack and never wash each other out.
static void plantDot(Combatant& c, int per, int turns) {
    if (per <= 0 || turns <= 0) return;
    if (per * turns < c.dotPerTurn * c.dotTurnsLeft) return;
    c.dotPerTurn = per;
    c.dotTurnsLeft = turns;
}

// A rider's DoT stacks, on the longer clock, so recasting one is never a wasted turn.
static void stackDot(Combatant& c, int per, int turns) {
    if (per <= 0 || turns <= 0) return;
    c.dotPerTurn = (c.dotTurnsLeft > 0 ? c.dotPerTurn : 0) + per;
    if (turns > c.dotTurnsLeft) c.dotTurnsLeft = turns;
}

// Net Neutrality (crew Exploit): this fighter's Power, Defense, Speed and max Health cannot be
// lowered. Every site that would asks. Health itself is not covered.
static bool statsFloored(const Combatant& c) {
    return c.crewExploit.holds(CrewExploitKind::ResetStatsAndFloor);
}

static bool replicates(const Combatant& c) {
    return hasLinePassive(c.linePassives, LinePassive::Replication);
}

// THE HIT PIPELINE: one damage value carried through named phases, most of them optional. Their
// order is what makes several of them right, and the gates hold it (test_pipeline_* in
// test_combat.cpp).
void Combat::applyEffect(Combatant& actor, Combatant& target, const MoveDef* mv,
                         Side side, int moveIdx) {
    target.mirrorFired = false;
    target.poolAbsorbedHit = false;
    if (mv->armsRansom && hasLinePassive(actor.linePassives, LinePassive::RansomNote)) {
        actor.ransomArmed = true;
        if (moveIsPureRider(*mv)) workUp(actor);
    }
    if (mv->kind != MoveDef::Kind::Attack) {
        applyDefend(actor, target, *mv, moveIdx, side);
        return;
    }

    trackFrenzyStreak(actor, *mv);
    // The captor swinging what it seized: the move is in that slot while the ransom runs.
    const bool swingingSeized = actor.ransomSeizure.holding() && moveIdx >= 0 &&
                                moveIdx == actor.ransomSeizure.slot;

    int dmg = swingDamage(actor, *mv, side, swingingSeized);
    // A replica that takes the hit ends the turn. The caster is still paid: it dealt damage.
    if (replicaAte(actor, target, *mv, dmg, side)) {
        payCaster(actor, target, *mv, {/*dealt=*/dmg, /*reachedHealth=*/false});
        return;
    }

    // Health T2: a share of its own max Health rides every hit. A pure rider is not one.
    if (actor.ownHealthDamagePct > 0 && mv->power > 0)
        dmg += actor.maxHealth * actor.ownHealthDamagePct / 100;
    const int baseDmg = dmg;   // before mitigation
    int wallAbsorbed = 0;
    dmg = mitigate(actor, target, *mv, dmg, baseDmg, wallAbsorbed);
    dmg = capAndSplit(actor, target, dmg, moveIdx);
    const int dealt = dmg;
    dmg = soakShieldPool(actor, target, dmg);
    dmg = springTrojanTrap(actor, target, dmg, baseDmg);
    // Last, so the pool holds exactly what would have reached Health.
    const int ransomed = bankRansomAndSeize(target, *mv, dmg);
    // Below 0 is allowed, here and wherever Health is spent: a death-save weighs how far
    // (checkOutcome, which owns the floor).
    target.health -= dmg - ransomed;

    applyRetaliation(actor, target, dmg, wallAbsorbed);
    payCaster(actor, target, *mv, {dealt, /*reachedHealth=*/dmg > 0});
    applyDeathBlast(actor, target);
    setLast(mv->displayName, dmg, side,
            ransomed > 0 ? TurnKind::RansomedStrike : TurnKind::Strike);
    applyOnHitRiders(target, *mv);
}

// A turn spent bracing turns the held ransom into Power, without spending it.
void Combat::workUp(Combatant& actor) {
    if (actor.ransomPool <= 0) return;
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

// What a siphon takes from a stat at `have`: what it asked for, or all there is above the floor.
// The thief is paid only what was taken.
template <typename T>
static T siphonable(T have, T asked, T floor) {
    const T spare = have > floor ? have - floor : T(0);
    return asked < spare ? asked : spare;
}

// The thief gains kStealPowerGainPct of what left. True when anything moved.
bool Combat::siphonPower(Combatant& actor, Combatant& target, int pct) {
    const int stolen = siphonable(target.powerMultPct, target.powerMultPct * pct / 100,
                                  kStealPowerFloorPct);
    if (stolen <= 0) return false;
    actor.powerMultPct += stolen * kStealPowerGainPct / 100;
    target.powerMultPct -= stolen;
    return true;
}

// What a swing pays its caster. It needs only to have dealt damage to something (Health, a bubble,
// a worm copy, a trap), so a kit that ramps goes on ramping into a wall and in time out-hits it.
void Combat::payCaster(Combatant& actor, Combatant& target, const MoveDef& mv,
                       const SwingResult& swing) {
    if (swing.dealt <= 0) return;
    if (hasLinePassive(actor.linePassives, LinePassive::Lure) && !statsFloored(target))
        siphonPower(actor, target, kPhishLureSiphonPctByStage[stageIndex(actor.stage)]);
    if (actor.ransomPool > 0)
        actor.defense +=
            actor.ransomPool * kRansomStrikeDefensePctByStage[stageIndex(actor.stage)] / 100;
    applyStealTrack(actor, target, mv, swing.reachedHealth);
    applyCrewOnHit(actor, swing.dealt);
    stackLockoutPower(actor, target, mv);
}

// The feeding frenzy: a run of steal-attacks swung with the bubble up. Each after the first banks
// one more flat damage than the last, for the rest of the fight. Any attack swung without the
// bubble breaks the run. A Defend does not.
void Combat::trackFrenzyStreak(Combatant& actor, const MoveDef& mv) {
    if (actor.shieldHp <= 0) {
        actor.phishStreak = 0;
    } else if (mv.stealPowerPct > 0) {
        actor.phishComboBonus += actor.phishStreak;
        actor.phishStreak++;
    }
}

// What the swing is worth before the far side has any say, so nothing here reads the target.
int Combat::swingDamage(Combatant& actor, const MoveDef& mv, Side side,
                        bool swingingSeized) {
    int mult = actor.powerMultPct + actor.stackPowerBonus;
    // Extortion Ledger (mod): more, the more ransom is still owed.
    if (actor.ransomPool > 0) {
        const int owed = actor.mods.mag2(ModEffect::ExtortionLedger);
        mult += owed * (100 + ledgerGrudgePct(actor)) / 100;
    }
    // Meltdown Core (mod): a comeback while low.
    if (actor.maxHealth > 0 && actor.health * 100 / actor.maxHealth <=
                                   actor.mods.mag(ModEffect::LowHealthPowerPct))
        mult += actor.mods.mag2(ModEffect::LowHealthPowerPct);
    int dmg = mv.power * mult / 100;
    if (mv.ransomCashPct > 0) dmg += actor.ransomPool * mv.ransomCashPct / 100;
    // Steal-attacks hit for little, so the bank is what makes a long frenzy dangerous.
    if (mv.stealPowerPct > 0) dmg += actor.phishComboBonus;
    // A seized move swings the wall that took it, by the cut that wall would have made.
    if (swingingSeized && actor.stackDefenseBonus > 0)
        dmg = dmg * (100 + defenseCutPct(actor.stackDefenseBonus) * kRansomSeizedWallPct /
                               100) / 100;
    dmg += wormReplicaDamage(actor);
    if (side == Side::Enemy) dmg = dmg * actor.enemyDamageMultPct / 100;
    // Speed T1. The fight has one opening blow, whoever lands it and whatever it hits.
    if (dmg > 0 && !firstHitLanded_) {
        firstHitLanded_ = true;
        dmg *= actor.firstStrikeMult;
    }
    return dmg;
}

// A worm is harder to BE the one hit, and not tougher: the hit picks among the parent and its
// replicas, defenders drawing hardest, and a replica takes all of it. True when one did.
bool Combat::replicaAte(Combatant& actor, Combatant& target, const MoveDef& mv, int dmg,
                        Side side) {
    if (target.wormReplicaCount <= 0) return false;
    // There is nothing to stand in front of when a cast deals no damage, so a pure rider
    // (defs.h) goes past the swarm to the pet that owns it.
    if (dmg <= 0) return false;
    const int victim = wormTargetPick(target, rng());
    if (victim < 0) return false;
    WormReplica& r = target.wormReplicas[victim];
    const int dealt = dmg < r.health ? dmg : r.health;
    r.health -= dealt;
    if (r.defender) {
        actor.health -= defendedDamage(
            dealt * kWormDefenderBitePctByStage[stageIndex(target.stage)] / 100,
            actor.defense);
    }
    if (r.health <= 0) {   // the last replica fills the freed slot
        lastWormKill_ = {/*happened=*/true, /*onPlayer=*/side == Side::Enemy, r.defender};
        target.wormReplicas[victim] = target.wormReplicas[target.wormReplicaCount - 1];
        target.wormReplicas[--target.wormReplicaCount] = WormReplica{};
    }
    setLast(mv.displayName, dealt, side, TurnKind::Strike);
    return true;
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
        for (int pct : pct_) {
            if (pct <= 0 || value <= 0) continue;
            const int p = pct * (100 - resistPct_) / 100;
            if (p > 0) value = value * (100 - p) / 100;
        }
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
    if (dmg <= 0 || !canary || canary->mag <= 0 || canary->pending <= 0) return dmg;
    --canary->pending;
    return std::max(0, dmg * (100 - canary->mag) / 100);
}

// A brace takes one hit. Returns what is left of the hit.
int spendBrace(const Combatant& actor, Combatant& target, const Pierce& pierce, int dmg) {
    int brace = pierce.through(target.guard);
    // Power T3. After the pierces, which Defence can resist and this it cannot.
    if (actor.guardSmashPct > 0) brace = brace * (100 - actor.guardSmashPct) / 100;
    // Defence T2: some of what the hit did not use stays up.
    target.guard = std::max(0, brace - dmg) * target.braceRetainPct / 100;
    return std::max(0, dmg - brace);
}

}  // namespace

// The hit negated outright, or put through the rating, the canary, the brace and the floor.
// `wallAbsorbed` is what the wall ate, which Defence T3 pays out of.
int Combat::mitigate(Combatant& actor, Combatant& target, const MoveDef& mv, int dmg,
                     int baseDmg, int& wallAbsorbed) {
    wallAbsorbed = 0;
    if (dmg > 0 && negateHit(target)) {
        dmg = 0;
    } else {
        const Pierce pierce(actor, target, mv);
        dmg = defendedDamage(dmg, pierce.through(target.defense + target.stackDefenseBonus));
        dmg = springCanary(target, dmg);
        // A pure rider has no hit for the brace to spend itself on, so it stays up whole.
        if (target.guard > 0 && baseDmg > 0) dmg = spendBrace(actor, target, pierce, dmg);
        // At least 1 always gets through, so no wall is past chipping.
        if (baseDmg > 0 && dmg < 1) dmg = 1;
        wallAbsorbed = std::max(0, baseDmg - dmg);
    }
    return dmg > 0 ? dmg : 0;
}

// Three mods on what mitigation left, in the order they compose.
int Combat::capAndSplit(Combatant& actor, Combatant& target, int dmg, int moveIdx) {
    // Prowlware: the first to land is multiplied by how its move ranks in the kit.
    if (dmg > 0 && actor.mods.spend(ModEffect::FirstStrikeRankMult)) {
        const int rank = attackPowerRank(actor.moves, moveIdx);
        if (rank > 1) dmg *= rank;
    }
    // ECC Memory: a ceiling on any one hit.
    const int hitCap = target.mods.mag(ModEffect::MaxHitCapPct);
    if (hitCap > 0 && dmg > hitCap) dmg = hitCap;
    // Load Balancer: part of a big hit waits for the victim's next turn (payTurnStartDebts).
    if (ModState* lb = target.mods.find(ModEffect::LoadBalance);
        lb && lb->mag > 0 && dmg >= lb->mag && lb->mag2 > 0) {
        const int deferred = dmg * lb->mag2 / 100;
        if (deferred > 0) {
            lb->pending += deferred;
            dmg -= deferred;
        }
    }
    return dmg;
}

// The Obfuscation pool (Phishing): a second Health bar. A hit it covers whole lands no riders
// either, and the counter to that is a pure rider, which has no damage to soak. Popping it ends a
// frenzy.
int Combat::soakShieldPool(Combatant& actor, Combatant& target, int dmg) {
    if (dmg <= 0 || target.shieldHp <= 0) return dmg;
    // Poisoned data, planted first so the hit that pops the bubble is poisoned too.
    if (target.poolDotDamage > 0 && target.poolDotTurns > 0) {
        const int cut = actor.mods.mag(ModEffect::FaradayCut);
        plantDot(actor, target.poolDotDamage * (100 - cut) / 100, target.poolDotTurns);
    }
    if (target.shieldHp >= dmg) {
        target.shieldHp -= dmg;
        dmg = 0;
        target.poolAbsorbedHit = true;
    } else { dmg -= target.shieldHp; target.shieldHp = 0; }
    if (target.shieldHp == 0) target.phishShieldPeak = 0;
    return dmg;
}

// Deadman Switch (mod), once a fight. If both go down it is a Win (checkOutcome).
void Combat::applyDeathBlast(Combatant& actor, Combatant& target) {
    if (ModState* dead = target.mods.find(ModEffect::DeathBlast);
        target.health <= 0 && dead && dead->mag > 0 && dead->pending > 0) {
        actor.health -= dead->mag;
        --dead->pending;
    }
}

void Combat::applyCrewOnHit(Combatant& actor, int dmg) {
    if (dmg <= 0) return;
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
// damage ate these too. The way through is a cast that is nothing but the rider (defs.h).
void Combat::applyOnHitRiders(Combatant& target, const MoveDef& mv) {
    if (target.mirrorFired || target.poolAbsorbedHit) return;
    if (mv.lockTurns > 0 && target.lockedTurnsLeft == 0) {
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
    if (mv.scrambleTurns > 0 &&
        target.mods.mag(ModEffect::ScrambleWard) <= 0 &&
        mv.scrambleTurns > target.scrambleTurns) {
        target.scrambleTurns = mv.scrambleTurns;
    }
    if (mv.dotDamage > 0 && mv.dotTurns > 0) {
        const int faradayCut = target.mods.mag(ModEffect::FaradayCut);
        stackDot(target, mv.dotDamage * (100 - faradayCut) / 100, mv.dotTurns);
    }
}

void Combat::applyDefend(Combatant& actor, Combatant& target, const MoveDef& mv,
                         int moveIdx, Side side) {
    brace(actor, target, mv);
    workUp(actor);
    if (mv.ransomCashPct > 0) target.health -= actor.ransomPool * mv.ransomCashPct / 100;
    if (mv.stackDefensePct > 0) raiseCipherWall(actor, target, mv, moveIdx);
    if (mv.trapArm > 0) layTrojanTrap(actor, mv);
    setLast(mv.displayName, 0, side, TurnKind::Plain);
}

// An Obfuscation row adds to a pool instead, which recasting stacks.
void Combat::brace(Combatant& actor, Combatant& target, const MoveDef& mv) {
    const int braced = mv.power * actor.defenseMultPct / 100;
    if (mv.shieldPool > 0) {
        actor.raiseShield(braced);
        // Poisoned data, against whoever strikes the bubble (soakShieldPool).
        if (mv.poolRetaliateDot > 0 && mv.poolRetaliateTurns > 0) {
            actor.poolDotDamage = mv.poolRetaliateDot;
            actor.poolDotTurns = mv.poolRetaliateTurns;
        }
        if (copiesBuffs(target)) target.raiseShield(braced);
        return;
    }
    // A Worm's defend is the body it puts on the board (rollWormSpawn). It braces only when every
    // slot is full, so the turn still does something.
    if (mv.replicaSpawnPct > 0 && replicates(actor) && actor.wormReplicaCount < kWormReplicaSlots)
        return;
    actor.guard += braced;
    if (copiesBuffs(target)) target.guard += braced;
}

// Cipher: Defense for the rest of the fight, up to the move's cap. Once the wall is full, the next
// attack to hit it is seized (bankRansomAndSeize), starting with the cast that fills it. A hijacked
// cast (moveIdx < 0) has no slot to seize into.
void Combat::raiseCipherWall(Combatant& actor, Combatant& target, const MoveDef& mv, int moveIdx) {
    const int gain = stackRoom(actor.stackDefenseBonus, mv.stackDefensePct, mv.stackDefenseCap);
    actor.stackDefenseBonus += gain;
    if (copiesBuffs(target)) target.stackDefenseBonus += gain;
    if (moveIdx < 0 || actor.stackDefenseBonus < mv.stackDefenseCap ||
        actor.ransomSeizure.holding())
        return;
    actor.ransomSeizure.armed = true;
    actor.ransomSeizure.slot = moveIdx;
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
    // Defence T3 (backscatter).
    if (wallAbsorbed > 0 && target.backscatterPct > 0) {
        const int back = wallAbsorbed * target.backscatterPct / 100;
        if (back > 0) actor.health -= back;
    }
    if (dmg <= 0) return;
    actor.health -= std::max(0, target.mods.mag(ModEffect::Thorns));   // Honeytoken
    // Tripwire: the same, while critically low, on top of any Honeytoken.
    const int condThorns = target.mods.mag(ModEffect::ConditionalThorns);
    if (condThorns > 0 && target.maxHealth > 0) {
        const int hpPct = target.health * 100 / target.maxHealth;
        if (hpPct <= target.mods.mag2(ModEffect::ConditionalThorns)) {
            actor.health -= condThorns;
        }
    }
}

// The top trap spends itself on the hit: some of it is deleted, some of what the pet avoided is
// sent back, and the attacker's Defense rots for the rest of the fight, so the next one sends back
// more. Returns what still reaches the target.
int Combat::springTrojanTrap(Combatant& actor, Combatant& target, int dmg, int baseDmg) {
    if (baseDmg <= 0 || target.trojanTrapCount <= 0) return dmg;
    const MoveDef* trap = target.trojanTraps[--target.trojanTrapCount];
    target.trojanTraps[target.trojanTrapCount] = nullptr;
    if (trap->trapEvasionPct > 0) dmg = dmg * (100 - trap->trapEvasionPct) / 100;
    if (dmg < 0) dmg = 0;
    const int mitigated = baseDmg - dmg;
    if (trap->trapReboundPct > 0 && mitigated > 0) {
        const int rebound = mitigated * trap->trapReboundPct / 100;
        actor.health -= std::max(0, defendedDamage(rebound, actor.defense));
    }
    // The one thing that takes a rating below zero, so no wall can out-invest it (tunables.h).
    if (trap->trapArmorRot > 0 && !statsFloored(actor))
        actor.defense -= trap->trapArmorRot;
    return dmg;
}

// Ransomware's pair, on a hit that got through everything else.
//
// Ransom Note, with its window open, banks the hit's damage to be paid later (settleRansom). Only
// the number waits: the riders still land. A SEIZURE, armed by a full Cipher wall, takes the attack
// itself and swings it from the brace's own slot until the ransom settles. Not a wildcard, which
// the ransomer has no pool to roll. Returns what was banked.
int Combat::bankRansomAndSeize(Combatant& target, const MoveDef& mv, int dmg) {
    if (dmg <= 0) return 0;
    int ransomed = 0;
    if (target.ransomArmed) {
        ransomed = dmg;
        target.ransomPool += dmg;
        target.ransomTurnsLeft = kRansomHoldTurns;
        target.ransomArmed = false;
    }
    if (target.ransomSeizure.armed && mv.kind == MoveDef::Kind::Attack && !moveIsWildcard(mv)) {
        RansomSeizure& seize = target.ransomSeizure;
        const int slot = seize.slot;
        if (slot >= 0 && slot < static_cast<int>(target.moves.size())) {
            seize.heldMove = target.moves[slot];
            seize.heldFollow = slot < static_cast<int>(target.chainFollow.size())
                                   ? target.chainFollow[slot]
                                   : nullptr;
            target.moves[slot] = &mv;
            if (slot < static_cast<int>(target.chainFollow.size()))
                target.chainFollow[slot] = nullptr;
            // Its release is the ransom's clock: a pet that keeps catching hits keeps the move.
            target.ransomTurnsLeft = kRansomHoldTurns;
            lastSeizure_ = {/*happened=*/true, /*onPlayer=*/&target == &player_};
        }
        seize.armed = false;
    }
    return ransomed;
}

// Every steal* field a move carries pays out by itself. Speed and Health need the caster's bubble
// up too. A steal is a transfer, so a floored target (statsFloored) pays the thief nothing.
void Combat::applyStealTrack(Combatant& actor, Combatant& target, const MoveDef& mv,
                             bool reachedHealth) {
    const bool floored = statsFloored(target);
    const bool powerSiphoned =
        mv.stealPowerPct > 0 && !floored && siphonPower(actor, target, mv.stealPowerPct);
    if (mv.stealDefensePct > 0 && !floored) siphonDefense(actor, target, mv.stealDefensePct);
    if (actor.shieldHp > 0) {
        const BubbleSteals steals = rollBubbleSteals(actor, mv);
        if (steals.speedPct > 0 && !floored) siphonSpeed(actor, target, steals.speedPct);
        // Or it would drain through the target's own bubble.
        if (steals.healthPct > 0 && reachedHealth) drainHealth(actor, target, steals.healthPct);
    }
    if (mv.stealMaxHpPct > 0 && !floored) siphonMaxHealth(actor, target, mv.stealMaxHpPct);
    // Feeding frenzy: a sliver of the bubble as healing, for a Power siphon from inside it.
    if (powerSiphoned && actor.shieldHp > 0)
        actor.heal(std::max(1, actor.shieldHp * kFrenzyHealPermille / 1000));
}

// The move's base, more for a bigger bubble, and one of the two doubled on a Perfect Bite, which is
// rolled once a hit.
Combat::BubbleSteals Combat::rollBubbleSteals(const Combatant& actor, const MoveDef& mv) {
    if (mv.stealSpeedPct <= 0 && mv.stealCurrentHpPct <= 0) return {};
    const bool bite = bubbleBiteRolls(actor.stage);
    bool biteHitsSpeed = mv.stealSpeedPct > 0;
    if (bite && mv.stealSpeedPct > 0 && mv.stealCurrentHpPct > 0) biteHitsSpeed = rng() % 2 == 0;
    // The Phishing Rod scales only the bite half.
    const int bitePct = 100 + actor.mods.mag(ModEffect::StealAmplifyPct);
    const int poolBonus = phishPoolSiphonBonusPct(actor);
    const auto size = [&](int base, bool bitten) {
        return base + (bitten ? base * bitePct / 100 : 0) + base * poolBonus / 100;
    };
    return {size(mv.stealSpeedPct, bite && biteHitsSpeed),
            size(mv.stealCurrentHpPct, bite && !biteHitsSpeed)};
}

// A rating already below zero has nothing to give.
void Combat::siphonDefense(Combatant& actor, Combatant& target, int pct) {
    const int stolen = std::max(0, target.defense * pct / 100);
    actor.defense += stolen;
    target.defense -= stolen;
}

// In float: near the floor a percentage of an int speed would truncate to nothing.
void Combat::siphonSpeed(Combatant& actor, Combatant& target, int pct) {
    const float stolen = siphonable(target.speed, target.speed * pct / 100.0f,
                                    static_cast<float>(kStealSpeedFloor));
    if (stolen <= 0.0f) return;
    actor.speed += stolen;
    target.speed -= stolen;
}

void Combat::drainHealth(Combatant& actor, Combatant& target, int pct) {
    const int stolen = target.health * pct / 100;
    if (stolen <= 0) return;
    target.health -= stolen;
    actor.heal(stolen);
}

// The Health inside the ceiling crosses with it, or the thief gains room it cannot fill.
void Combat::siphonMaxHealth(Combatant& actor, Combatant& target, int pct) {
    const int stolen = target.maxHealth * pct / 100;
    if (stolen <= 0 || target.maxHealth - stolen < 1) return;
    target.maxHealth -= stolen;
    target.health = std::min(target.health, target.maxHealth);
    actor.maxHealth += stolen;
    actor.health += stolen;
}

bool Combat::ransomArmRolls(const Combatant& c) {
    return hasLinePassive(c.linePassives, LinePassive::RansomNote) &&
           rolls(kRansomArmPctByStage[stageIndex(c.stage)]);
}

bool Combat::bubbleBiteRolls(Stage stage) {
    return rolls(kPhishingBiteChancePctByStage[stageIndex(stage)]);
}

bool Combat::stunLands(const Combatant& target) {
    const int pct = stunLandPct(target);
    return pct >= 100 || rolls(pct);   // no resistance, no roll
}

void Combat::syncWormSpeed() {
    // Shared Resources: a worm has its opponent's speed, so nothing out-acts it. Two worms are
    // already level, and copying each other would swap forever.
    const bool pw = replicates(player_), ew = replicates(enemy_);
    if (pw == ew) return;
    if (pw) player_.speed = enemy_.speed;
    else    enemy_.speed = player_.speed;
}

void Combat::rollWormSpawn(Combatant& actor, const MoveDef& mv) {
    if (mv.replicaSpawnPct <= 0 || !replicates(actor) ||
        actor.wormReplicaCount >= kWormReplicaSlots)
        return;
    if (rolls(mv.replicaSpawnPct + actor.mods.mag(ModEffect::ReplicaSpawnPct)))
        spawnReplica(actor, mv);
}

int Combat::execOverrideChance(const Combatant& trojan) const {
    // Low by itself, and likely with all three traps armed.
    if (!hasLinePassive(trojan.linePassives, LinePassive::ExecOverride)) return 0;
    int pct = kExecOverrideBasePct;
    for (int i = 0; i < trojan.trojanTrapCount; ++i)
        if (trojan.trojanTraps[i]) pct += trojan.trojanTraps[i]->trapPassiveBonusPct;
    pct += trojan.mods.mag(ModEffect::ExecOverridePct);
    return pct;
}

// One fighter's turn, in the order the gates hold (test_pipeline_* in test_combat.cpp).
void Combat::resolveTurn(Combatant& actor, Combatant& target, Side side) {
    if (payTurnStartDebts(actor, side)) return;
    healAtTurnStart(actor);
    if (settleRansom(actor, side)) return;
    if (spendStun(actor, side)) return;
    const TurnCast cast = pickCast(actor, side);
    if (hijackCast(actor, target, cast, side)) return;
    if (windUpChannel(actor, cast, side)) return;
    absorbCast(actor, cast);
    landCast(actor, target, cast, side);
    repeatOnFailover(actor, target, cast, side);
}

bool Combat::payTurnStartDebts(Combatant& actor, Side side) {
    // Load Balancer's share of an earlier hit. A fatal one ends the turn.
    if (ModState* lb = actor.mods.find(ModEffect::LoadBalance); lb && lb->pending > 0) {
        const int due = lb->pending;
        lb->pending = 0;
        actor.health -= due;
        if (actor.health <= 0) {
            setLast("OVERLOAD", due, side, TurnKind::Plain);
            return true;
        }
    }

    // The DoT, stunned or not.
    if (actor.dotTurnsLeft > 0 && actor.dotPerTurn > 0) {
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
    if (const int regen = actor.mods.mag(ModEffect::RegenPerTurn); regen > 0) {
        actor.heal(regen);
    }

    // Health T3. Of base Health: a heal that grew with the Health it bought ran away.
    if (actor.scrubPct > 0) {
        const int heal = healthBody(actor) * actor.scrubPct / 100;
        actor.heal(heal > 0 ? heal : 1);
    }
}

bool Combat::settleRansom(Combatant& actor, Side side) {
    // The window is rolled by turn and not by hit, so two devices playing one duel agree on it. It
    // stays open until a hit lands.
    if (!actor.ransomArmed) actor.ransomArmed = ransomArmRolls(actor);

    // The bill, on the ransomer's own turns: one blow, which can kill and costs the turn. Ahead
    // of the stun, so a frozen pet still pays.
    if (actor.ransomTurnsLeft > 0 && --actor.ransomTurnsLeft == 0) {
        // Even with nothing banked: a seizure never outlives its ransom.
        releaseRansomSeizure(actor);
        if (actor.ransomPool > 0) {
            const int due = actor.ransomPool;
            actor.ransomPool = 0;
            actor.health -= due;
            setLast("RANSOM DUE", due, side, TurnKind::Plain);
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
    if (actor.scrambleTurns > 0) actor.scrambleTurns--;   // the sentinel never counts down
    if (actor.lockResist > actor.lockResistFloor) actor.lockResist--;
    return false;
}

Combat::TurnCast Combat::pickCast(Combatant& actor, Side side) {
    TurnCast cast;
    if (side == Side::Player && forcedMoveIdx_ >= 0 &&
        forcedMoveIdx_ < static_cast<int>(actor.moves.size())) {
        // It may repeat the last move, and it breaks a wind-up or a chain.
        cast.moveIdx = forcedMoveIdx_;
        forcedMoveIdx_ = -1;
        actor.channelMoveIdx = -1;
        actor.channelLeft = 0;
        actor.chainSlot = -1;
    } else if (actor.channelMoveIdx >= 0) {
        cast.moveIdx = actor.channelMoveIdx;          // committed mid-channel
    } else {
        cast.moveIdx = chooseMove(actor);
    }
    // The step an entry cast left for this turn, whatever was rolled. `moveIdx` is still the
    // entry's slot, so what keys off the slot finds the move that was equipped.
    if (actor.chainSlot >= 0 && actor.chainSlot < static_cast<int>(actor.chainFollow.size())) {
        cast.chained = actor.chainFollow[actor.chainSlot];
        if (cast.chained) cast.moveIdx = actor.chainSlot;
        actor.chainSlot = -1;
    }
    cast.mv = cast.chained ? cast.chained : actor.moves[cast.moveIdx];

    // METAMORPHIC: a wildcard casts one of the moves this pet could have been. Once and not in a
    // loop, so a wildcard drawn by a wildcard is an ordinary move.
    if (!cast.chained && moveIsWildcard(*cast.mv) && cast.moveIdx >= 0 &&
        cast.moveIdx < static_cast<int>(actor.wildPools.size())) {
        cast.wild = &actor.wildPools[cast.moveIdx];
        if (const MoveDef* drawn = wildPick(*cast.wild, rng())) {
            cast.mv = drawn;
            // The picker's LOCK band offers what the player last saw come up.
            actor.wildPools[cast.moveIdx].lastRolled = drawn;
        }
    }
    return cast;
}

bool Combat::hijackCast(Combatant& actor, Combatant& target, const TurnCast& cast,
                        Side side) {
    // Execution-Override (Trojan): the side not acting runs the actor's move back at it. With no
    // slot (-1), so the cast touches none of the Trojan's own.
    if (actor.channelMoveIdx >= 0) return false;
    if (!rolls(execOverrideChance(target))) return false;
    applyEffect(target, actor, cast.mv, opposite(side), /*moveIdx=*/-1);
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
    if (actor.channelLeft > 0) {                  // still charging
        actor.channelLeft--;
        if (actor.channelLeft > 0) {
            setLast(cast.mv->displayName, 0, side, TurnKind::WindUp);
            return true;
        }
    }
    actor.channelMoveIdx = -1;                    // detonate this turn
    return false;
}

void Combat::absorbCast(Combatant& actor, const TurnCast& cast) {
    // POLYMORPH, before the cast resolves: the move swings with what absorbing it just paid.
    if (cast.wild) actor.linePassives |= wildBorrowedPassives(*cast.wild, cast.mv);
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
    // Tempo refund. Not in applyEffect, which a hijack calls for a side that spent no turn.
    if (mv->kind == MoveDef::Kind::Defend && mv->speedRefundPct > 0) {
        float& gauge = side == Side::Player ? plGauge_ : enGauge_;
        gauge += kSpeedActionThreshold * mv->speedRefundPct / 100.0f;
        // It shortens the wait and never grants an action.
        if (gauge >= kSpeedActionThreshold) gauge = kSpeedActionThreshold - 1;
    }
    // Commit the follow-up, unless this cast ended the fight. A step never chains onward.
    if (!cast.chained && cast.moveIdx >= 0 &&
        cast.moveIdx < static_cast<int>(actor.chainFollow.size()) &&
        actor.chainFollow[cast.moveIdx] && outcome_ == Outcome::Ongoing)
        actor.chainSlot = cast.moveIdx;
    // Once resolved, so a fresh replica joins the next swing and not this one.
    rollWormSpawn(actor, *mv);
    actor.lastMoveIdx = cast.moveIdx;
}

void Combat::repeatOnFailover(Combatant& actor, Combatant& target, const TurnCast& cast,
                              Side side) {
    // FAILOVER (crew Exploit): the cast again, and not the turn, so nothing else is paid twice. A
    // turn that never reached its cast keeps the charge.
    if (!actor.crewExploit.armed(CrewExploitKind::SpareFailover) || target.health <= 0 ||
        outcome_ != Outcome::Ongoing)
        return;
    --actor.crewExploit.charges;
    applyEffect(actor, target, cast.mv, side, cast.moveIdx);
    rollWormSpawn(actor, *cast.mv);
}

void Combat::checkOutcome() {
    // The one place a fighter is judged down, so the one place a death-save runs. Backup Plan B
    // goes before the Backup Drive, since it cost an Exploit. It restores to half, and pays the
    // overkill back as Power, times the turns it had left.
    auto rallySave = [](Combatant& c) {
        if (c.health > 0 || !c.crewExploit.ticking(CrewExploitKind::DeathSaveRally))
            return;
        const int overkill = -c.health;
        c.health = c.maxHealth / 2;
        if (c.health < 1) c.health = 1;
        c.stackPowerBonus += overkill * c.crewExploit.turns;
        c.crewExploit = CrewExploitState{};
    };
    rallySave(player_);
    rallySave(enemy_);
    if (player_.health <= 0) player_.restoreFromBackup();
    if (player_.health < 0) player_.health = 0;
    if (enemy_.health < 0) enemy_.health = 0;
    if (enemy_.health <= 0) outcome_ = Outcome::Win;        // win takes priority
    else if (player_.health <= 0) outcome_ = Outcome::Lose;
    else if (turnsTaken_ >= kCombatTurnCap) {
        // Called on each side's share of its own max Health, cross-multiplied so nothing rounds.
        const int64_t pl = int64_t{player_.health} * (enemy_.maxHealth > 0 ? enemy_.maxHealth : 1);
        const int64_t en = int64_t{enemy_.health} * (player_.maxHealth > 0 ? player_.maxHealth : 1);
        outcome_ = pl > en ? Outcome::Win : en > pl ? Outcome::Lose : Outcome::Draw;
    }
}

bool Combat::pickNextActor() {
    syncWormSpeed();
    // Both gauges fill by speed until one crosses, so turns are dealt in proportion to it, and a
    // speed of 1 at least means everyone acts in the end. Speed is read afresh each time, since
    // Speed T3 grows with Health lost. Ties go to the player.
    const float pls = effectiveSpeed(player_);
    const float ens = effectiveSpeed(enemy_);
    const float ps = pls < 1 ? 1 : pls;
    const float es = ens < 1 ? 1 : ens;
    for (int i = 0; i <= kSpeedActionThreshold; ++i) {
        plGauge_ += ps;
        enGauge_ += es;
        const bool pr = plGauge_ >= kSpeedActionThreshold;
        const bool er = enGauge_ >= kSpeedActionThreshold;
        if (pr || er) {
            const bool playerActs = (pr && er) ? plGauge_ >= enGauge_ : pr;
            if (playerActs) plGauge_ -= kSpeedActionThreshold;
            else            enGauge_ -= kSpeedActionThreshold;
            return playerActs;
        }
    }
    return true;   // unreachable: with speed >= 1 a gauge crosses within threshold ticks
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
    lastSeizure_ = {};
    // How many turns this side has now taken in a row: a longer run plays quicker (fight.h).
    const bool byPlayer = side == Side::Player;
    if (streakCount_ > 0 && byPlayer == streakIsPlayer_) ++streakCount_;
    else { streakCount_ = 1; streakIsPlayer_ = byPlayer; }
    // Firing an Exploit by itself (Combatant::autoExploit) is a turn taken.
    Combatant& actor = seat(side);
    if (!fireAutoExploit(actor, side)) resolveTurn(actor, seat(opposite(side)), side);
    ++turnsTaken_;
    checkOutcome();
    tickCrewExploitClocks(side);
}

bool Combat::fireAutoExploit(Combatant& actor, Side side) {
    if (actor.autoExploitFired || !actor.autoExploit.label ||
        actor.autoExploit.kind == CrewExploitKind::None)
        return false;
    // At 100% it opens with it.
    const auto reached = [&](const Combatant& c) {
        const int maxH = c.maxHealth > 0 ? c.maxHealth : 1;
        return c.health * 100 <= actor.autoExploitAtHealthPct * maxH;
    };
    const Combatant& opponent = seat(opposite(side));
    if (!reached(actor) && !(actor.autoExploitEitherSide && reached(opponent))) return false;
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
        rows.push_back({band, static_cast<int>(i), label});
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
    if (player_.scrambleTurns != 0) picker_.openScrambled(pickerRows(), sigils, rng_);
    else picker_.open(pickerRows());
}

void Combat::armCrewExploit(Combatant& self, const CrewExploit& x, Side side) {
    if (x.kind == CrewExploitKind::None) return;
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
    }
}

} // namespace mal
