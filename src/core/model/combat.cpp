#include "core/model/combat.h"
#include "core/model/level_curves.h"

#include <cstdio>
#include <cstring>
#include <utility>

#include "tunables.h"
#include "core/model/lcg.h"
#include "core/render/ascii.h"

namespace mal {

uint32_t Combat::rng() {
    return lcgAdvance(rng_) >> 16;
}

void Combat::begin(const Combatant& player, const Combatant& enemy, Stakes stakes,
                   uint32_t seed, Opener opener, int carryPlayerHealth,
                   int exploitUses) {
    player_ = player;
    enemy_ = enemy;
    // Full Health unless a gauntlet carries a wounded fighter in, since rounds do not heal.
    if (carryPlayerHealth >= 0) {
        player_.health = carryPlayerHealth < player_.maxHealth ? carryPlayerHealth
                                                               : player_.maxHealth;
        if (player_.health < 1) player_.health = 1;
    } else {
        player_.health = player_.maxHealth;
    }
    enemy_.health = enemy_.maxHealth;
    // The frenzy ratchet is "the most bubble this pet has held", so a carried-in shield
    // arms the lean on the same terms a cast would.
    if (player_.phishShieldPeak < player_.shieldHp)
        player_.phishShieldPeak = player_.shieldHp;
    if (enemy_.phishShieldPeak < enemy_.shieldHp)
        enemy_.phishShieldPeak = enemy_.shieldHp;
    stakes_ = stakes;
    outcome_ = Outcome::Ongoing;
    rng_ = seed ? seed : 1u;
    // Race Condition (mod): rolled here rather than in makePlayerCombatant because it
    // needs the fight's seeded RNG. Both sides, player first: in PVE the enemy's
    // magnitude is 0 and its branch draws nothing, but a linked duel
    // (core/model/pvp_battle.h) has a real pet in the enemy_ slot.
    auto rollGamble = [this](Combatant& c) {
        const int pct = c.mods.mag(ModEffect::GambleBattlePowerPct);
        if (pct > 0 && static_cast<int>(rng() % 100) < pct)
            c.powerMultPct += c.mods.mag2(ModEffect::GambleBattlePowerPct);
    };
    rollGamble(player_);
    rollGamble(enemy_);
    // Ransom Note (Ransomware): the window is armed from the opening bell, not from the
    // ransomer's first turn. `||` so a caller-supplied armed window is never rolled away.
    player_.ransomArmed = player_.ransomArmed || ransomArmRolls(player_);
    enemy_.ransomArmed = enemy_.ransomArmed || ransomArmRolls(enemy_);
    // The three stat baselines the combat screen shows deltas against, and that Net
    // Neutrality resets to. Captured after the one-time gamble and after syncWormSpeed()
    // so only genuine mid-fight movement reads as a delta.
    player_.basePowerMultPct = player_.powerMultPct;
    enemy_.basePowerMultPct = enemy_.powerMultPct;
    // Speed T2 (the underdog rate), the one tier that needs BOTH fighters to resolve.
    // Ahead of syncWormSpeed so a Worm copying its opponent's speed copies the settled
    // number, and ahead of the baseSpeed capture below so the rate reads as this
    // fighter's stat rather than as mid-fight movement the screen should flag.
    applySpeedRivalry(player_, enemy_);
    syncWormSpeed();
    player_.baseSpeed = player_.speed;
    enemy_.baseSpeed = enemy_.speed;
    player_.baseDefense = player_.defense;
    enemy_.baseDefense = enemy_.defense;
    // Empty gauges, then pick the opening actor by speed. Opener::Enemy (a failed
    // pre-fight flee) overrides that once; speed scheduling resumes after.
    plGauge_ = 0;
    enGauge_ = 0;
    firstHitLanded_ = false;    // Speed T1 is waiting for the fight's opening blow
    turnsTaken_ = 0;
    streakCount_ = 0;
    streakIsPlayer_ = true;
    playerTurn_ = opener == Opener::Enemy ? false : pickNextActor();
    playerFirst_ = playerTurn_;
    overrideUsesLeft_ = exploitUses < 0 ? 0 : exploitUses;
    overrideUsesTotal_ = overrideUsesLeft_;
    overrideOpen_ = false;
    overridePick_ = 0;
    forcedMoveIdx_ = -1;
    overrideItems_.clear();
    committedItemId_ = nullptr;
    lastMoveName_ = "";
    lastDamage_ = 0;
    lastByPlayer_ = false;
    lastKind_ = TurnKind::Plain;
    strikeCount_ = 0;
    lastWormKill_ = {};
    lastSeizure_ = {};
}

void Combat::setLast(const char* name, int dmg, Side side, TurnKind kind) {
    lastMoveName_ = name;
    lastDamage_ = dmg;
    lastByPlayer_ = side == Side::Player;
    lastKind_ = kind;
    // Every resolved turn funnels through here, so the strike count lives here rather
    // than at each call site that can swing.
    if (lastWasStrike()) strikeCount_++;
}

// Uniform pick over `self`'s slots. AnyButLast skips lastMoveIdx (no consecutive
// repeat); AnyAttack allows the repeat and skips every Defend slot. Draws exactly one
// rng() when it has a choice.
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

// The frenzy lean (Phishing): contract in combat.h. 0 unless a shield has been pooled
// past max Health, which is also the guard keeping this path from drawing rng() in a
// fight without the track.
int phishFrenzyLeanPct(const Combatant& c) {
    if (c.phishShieldPeak <= c.maxHealth || c.maxHealth <= 0) return 0;
    const int span = c.maxHealth * (kPhishFrenzyLeanFullMult - 1);
    if (span <= 0) return kPhishFrenzyLeanMaxPct;
    const int pct = (c.phishShieldPeak - c.maxHealth) * 100 / span;
    return pct > kPhishFrenzyLeanMaxPct ? kPhishFrenzyLeanMaxPct : pct;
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
    // A wildcard declares none of the fields below but is not a pure brace: what it
    // rolls may be a pool, a trap or a spawn.
    if (moveIsWildcard(m)) return false;
    return m.kind == MoveDef::Kind::Defend && m.stackDefensePct == 0 && m.shieldPool == 0 &&
           m.trapArm == 0 && m.replicaSpawnPct == 0;
}

int ledgerGrudgePct(const Combatant& c) {
    if (c.ransomPool <= 0) return 0;
    const int base = kMaxHealthByStage[stageIndex(c.stage)];
    if (base <= 0) return 0;
    const int pct = c.ransomPool * kLedgerGrudgeFullPct / base;
    return pct > kLedgerGrudgeMaxPct ? kLedgerGrudgeMaxPct : pct;
}

int phishPoolSiphonBonusPct(const Combatant& c) {
    if (c.shieldHp <= 0) return 0;
    // Against the STAGE body, not this pet's levelled maxHealth: earned max-Health points
    // would inflate the denominator while the pool only tracks Defence, so a Health-steered
    // pet would get worse at its own line's mechanic.
    const int base = kMaxHealthByStage[stageIndex(c.stage)];
    if (base <= 0) return 0;
    // Phishing Rod (mod) scales the siphon itself, because the cap is almost never
    // reached.
    int pct = c.shieldHp * kPhishPoolSiphonFullPct / base;
    pct = pct * (100 + c.mods.mag(ModEffect::StealAmplifyPct)) / 100;
    return pct > kPhishPoolSiphonMaxPct ? kPhishPoolSiphonMaxPct : pct;
}

// --- Polymorph, the pure half ---------------------------------------------------------

bool polymorphHasAbsorbed(const Combatant& c, const MoveDef* m) {
    if (!m) return false;
    for (int i = 0; i < c.absorbedCount; ++i)
        if (c.absorbed[i] == m) return true;
    return false;
}

bool polymorphAbsorb(Combatant& c, const MoveDef* m) {
    if (!c.polymorphic || !m) return false;
    if (c.absorbedCount >= kPolymorphAbsorbCap) return false;   // technical bound only
    if (polymorphHasAbsorbed(c, m)) return false;               // a repeat pays nothing
    c.absorbed[c.absorbedCount++] = m;
    polymorphPay(c, m->kind, 1);
    return true;
}

void polymorphPay(Combatant& c, MoveKind kind, int points) {
    if (points <= 0) return;
    // One stat point's worth each, in applyLevelStatPoints' vocabulary. The KIND picks
    // which pair is paid, so a varied kit shapes what the pet becomes.
    //
    // Magnitudes only: this never advances the investment ladder, on purpose. A rung is
    // bought with points a pet earned or was granted and carries between fights; this is
    // a transient payment for a move absorbed mid- fight, and a Metamorphic that could
    // climb to BACKSCATTER by eating enough Defend rows would be buying a
    // permanent-feeling mechanic with something nobody invested.
    if (kind == MoveKind::Attack) {
        c.powerMultPct += kLevelPowerPctPerPoint * points;
        c.speed += static_cast<float>(kLevelSpeedPerPoint * points);
    } else {
        c.defense += kLevelDefensePerPoint * points;
        const int body = healthBody(c);
        int gain = body * kLevelHealthPctPerPoint * points / 100;
        c.defenseMultPct += kLevelDefenseBracePctPerPoint * points;
        // The brace ceiling, which absorb answers to exactly as levelling does: an
        // unbounded absorb is the failure kLevelDefenseBraceCapPct was written for. The
        // cap is the multiplier's BONUS half, so the field's neutral 100 sits under it
        // (tunables.h), and what it refuses becomes Health (capOverflowHealth, combat.h).
        const int braceCeilPct = 100 + kLevelDefenseBraceCapPct;
        if (c.defenseMultPct > braceCeilPct) {
            gain += capOverflowHealth(c.defenseMultPct - braceCeilPct,
                                      kLevelDefenseBracePctPerPoint, body);
            c.defenseMultPct = braceCeilPct;
        }
        // Ceiling and current together, so raising the max gives the fighter that room.
        c.maxHealth += gain;
        c.health += gain;
    }
}

uint32_t moveEffectMask(const MoveDef& m) {
    // One bit per rider, in MoveDef declaration order. Nothing persists this mask, so a
    // new rider just appends a bit here.
    uint32_t mask = 0;
    int bit = 0;
    auto set = [&](bool on) { if (on) mask |= 1u << bit; ++bit; };
    set(m.channelTurns > 1);
    set(m.armorPiercePct > 0);
    set(m.lockTurns > 0);
    set(m.dotDamage > 0 && m.dotTurns > 0);
    set(m.stealPowerPct > 0);
    set(m.stealDefensePct > 0);
    set(m.stealSpeedPct > 0);
    set(m.stealCurrentHpPct > 0);
    set(m.stealMaxHpPct > 0);
    set(m.shieldPool > 0);
    set(m.trapArm > 0);
    set(m.replicaSpawnPct > 0);
    set(m.stackPowerPct > 0);
    set(m.stackDefensePct > 0);
    set(m.chainNextId != nullptr);
    set(m.speedRefundPct > 0);
    set(m.poolRetaliateDot > 0);
    return mask;
}

int polymorphEffectCount(const Combatant& c) {
    int n = 0;
    for (uint32_t m = c.effectsSeen; m; m &= m - 1) ++n;   // popcount, no <bit> needed
    return n;
}

const MoveDef* wildPick(const WildPool& pool, uint32_t roll) {
    if (pool.rows.empty()) return nullptr;
    const int total = static_cast<int>(pool.rows.size());
    const int genericN = pool.genericEnd;
    const int lineAN = pool.lineAEnd - pool.genericEnd;
    const int lineBN = total - pool.lineAEnd;
    // An empty band gives its weight back to generic so a roll never lands in it: a
    // pool naming an unknown line, or a line with no rows of this kind.
    int wGeneric = genericN > 0 ? kWildSourceGenericPct : 0;
    const int wA = lineAN > 0 ? kWildSourceLineAPct : 0;
    const int wB = lineBN > 0 ? kWildSourceLineBPct : 0;
    if (lineAN == 0) wGeneric += kWildSourceLineAPct;
    if (lineBN == 0) wGeneric += kWildSourceLineBPct;
    const int sum = wGeneric + wA + wB;
    if (sum <= 0) return pool.rows[roll % total];   // no weights: fall back to a flat draw
    // ONE draw does both halves: low bits pick the band, high bits the row. A second
    // draw would desync a duel's two devices, which only stay in step on equal draw counts.
    int band = static_cast<int>(roll % static_cast<uint32_t>(sum));
    const uint32_t within = roll / static_cast<uint32_t>(sum);
    if (band < wGeneric && genericN > 0) return pool.rows[within % genericN];
    band -= wGeneric;
    if (band < wA && lineAN > 0) return pool.rows[pool.genericEnd + (within % lineAN)];
    if (lineBN > 0) return pool.rows[pool.lineAEnd + (within % lineBN)];
    if (genericN > 0) return pool.rows[within % genericN];
    return pool.rows[within % total];
}

LinePassives wildBorrowedPassives(const WildPool& pool, const MoveDef* m) {
    if (!m || !m->line) return 0;
    for (int i = pool.genericEnd; i < pool.lineAEnd; ++i)
        if (pool.rows[i]->line && std::strcmp(pool.rows[i]->line, m->line) == 0)
            return pool.passivesA;
    for (size_t i = static_cast<size_t>(pool.lineAEnd); i < pool.rows.size(); ++i)
        if (pool.rows[i]->line && std::strcmp(pool.rows[i]->line, m->line) == 0)
            return pool.passivesB;
    return 0;
}

int Combat::chooseMove(Combatant& self) {
    const int n = static_cast<int>(self.moves.size());
    if (n <= 1) return 0;
    // Uniform over the moves != lastMoveIdx. The attack/defend lean then emerges from the
    // slot mix itself (more attack slots, more attack rolls) with no separate dial.
    int idx = pickSlot(self, SlotPool::AnyButLast);
    if (idx < 0) return 0;
    // Two exceptions re-roll a Defend into an Attack. Both allow a repeat, so a kit with
    // one attack can still act on them; both leave the original standing if no attack
    // qualifies. First: a bubble stacked past max Health has bought more wall than the
    // fight can spend, at a chance ramping with the stack (phishFrenzyLeanPct).
    const int leanPct = phishFrenzyLeanPct(self);
    if (leanPct > 0 && self.moves[idx]->kind != MoveDef::Kind::Attack &&
        static_cast<int>(rng() % 100) < leanPct) {
        const int atk = pickSlot(self, SlotPool::AnyAttack);
        if (atk >= 0) idx = atk;
    }
    // Second: a pure brace re-cast while this fighter's brace is still up buys nothing but
    // overkill. Unconditional: re-bracing is never the better turn.
    if (self.guard > 0 && braceOnlyDefend(*self.moves[idx])) {
        const int atk = pickSlot(self, SlotPool::AnyAttack);
        if (atk >= 0) idx = atk;
    }
    return idx;
}

// Plants a DoT unless the one already running has more damage left in it. Never stacks,
// and never downgrades: a weak plant landing on a strong DoT does not wash it out.
static void plantDot(Combatant& c, int per, int turns) {
    if (per <= 0 || turns <= 0) return;
    if (per * turns < c.dotPerTurn * c.dotTurnsLeft) return;
    c.dotPerTurn = per;
    c.dotTurnsLeft = turns;
}

// A DoT RIDER stacks instead: its per-turn damage adds to whatever is already ticking and
// the clock runs to the longer of the two. An attack slot is scarce, so a DoT move is a
// ramp the caster builds cast by cast, and a recast is never a wasted turn.
static void stackDot(Combatant& c, int per, int turns) {
    if (per <= 0 || turns <= 0) return;
    c.dotPerTurn = (c.dotTurnsLeft > 0 ? c.dotPerTurn : 0) + per;
    if (turns > c.dotTurnsLeft) c.dotTurnsLeft = turns;
}

// Net Neutrality's floor (crew Exploit): whether `c`'s stat LEANS are locked against being
// lowered. Every site that would reduce power / defence / speed / maxHealth asks this
// first. Health is not covered, because it is what the fight is over.
static bool statsFloored(const Combatant& c) {
    return c.crewExploit.holds(CrewExploitKind::ResetStatsAndFloor);
}

// The multiplier one kind of replica takes from the other's count as it spawns. Both kinds
// bank it (wormAttackerDamage / wormDefenderHealth), so it is read once per copy.
static int wormCrossMult(int otherKindCount) {
    return otherKindCount < kWormReplicaMultFloor ? kWormReplicaMultFloor : otherKindCount;
}

// Whether a side replicates: the Worm line's passive family. Several hooks ask, from
// applyEffect down.
static bool replicates(const Combatant& c) {
    return hasLinePassive(c.linePassives, LinePassive::Replication);
}

// THE HIT PIPELINE. An attack is not a choice between effects, it is ONE damage value
// carried through a fixed sequence of stages, most of which are individually optional,
// which is why this is a run of named phases and not a dispatch. Read the attack branch
// below as the running order; each phase's own contract is on its declaration in combat.h.
//
// The ORDER is load-bearing and several phases are only correct in their current slot.
// Those constraints are gates now (test_combat.cpp's hit-pipeline order block), so the
// prose here says what a phase is FOR and the gate says where it has to sit.
void Combat::applyEffect(Combatant& actor, Combatant& target, const MoveDef* mv,
                         Side side, int moveIdx) {
    target.mirrorFired = false;
    target.poolAbsorbedHit = false;
    // Malbeast In The Middle (crew Exploit): while it holds, every SELF-BUFF the OPPOSITE
    // side casts is copied onto the holder as it lands. `side` names who is CASTING
    // (the Trojan hijack passes the opposite side), so `mirror` is always the watching side.
    // Read off whichever side holds it: a tournament opponent arms its own Exploits
    // (Combatant::autoExploit). Self-buffs only: copying a siphon's gain half would refund
    // the holder its own stat rather than copy someone else's advantage.
    Combatant& mirror = seat(opposite(side));
    const bool mitmCopy = mirror.crewExploit.holds(CrewExploitKind::MirrorEnemyBuffs);

    if (mv->armsRansom && hasLinePassive(actor.linePassives, LinePassive::RansomNote)) {
        actor.ransomArmed = true;
        // A pure rider spends the turn the way a brace does, and works the pet up the same.
        if (moveIsPureRider(*mv)) workUp(actor);
    }
    if (mv->kind != MoveDef::Kind::Attack) {
        applyDefend(actor, mirror, *mv, mitmCopy, moveIdx, side);
        return;
    }

    trackFrenzyStreak(actor, *mv);
    // A SEIZED move swung by its captor hits for the wall behind it (kRansomSeizedWallPct).
    // Asked before scaling so the bonus rides the same multipliers. The seized move IS
    // that slot while the ransom runs, so `moveIdx` alone identifies it.
    const bool swingingSeized = actor.ransomSeizure.holding() && moveIdx >= 0 &&
                                moveIdx == actor.ransomSeizure.slot;

    int dmg = swingDamage(actor, *mv, side, swingingSeized);
    // A replica takes the whole hit and the turn ends there: no mitigation, no riders on
    // the worm. The caster's own payout still stands: it dealt damage, just not to Health.
    if (replicaAte(actor, target, *mv, dmg, side)) {
        payCaster(actor, target, mirror, *mv, mitmCopy, dmg, /*reachedHealth=*/false);
        return;
    }

    // Health T2: the pool, spent. A share of this fighter's own max Health rides every
    // damaging hit into the mitigation chain like the rest of the swing, which lets a
    // heavy body get through another heavy body's sustain. A pure rider (power 0) carries
    // none.
    if (actor.ownHealthDamagePct > 0 && mv->power > 0)
        dmg += actor.maxHealth * actor.ownHealthDamagePct / 100;
    const int baseDmg = dmg;          // pre-mitigation: the trap rebound and the floor read it
    int wallAbsorbed = 0;             // what the WALL swallowed; Defence T3 pays out of it
    dmg = mitigate(actor, target, *mv, dmg, baseDmg, wallAbsorbed);
    dmg = capAndSplit(actor, target, dmg, moveIdx);
    const int dealt = dmg;
    dmg = soakShieldPool(actor, target, dmg);
    dmg = springTrojanTrap(actor, target, dmg, baseDmg);
    // The Ransomware pair, last in the chain so the pool holds exactly what would have
    // reached Health: the armed window banks the damage instead of taking it, and a
    // full Cipher wall seizes the move that hit it. `ransomed` is what was banked, owed
    // back to Health below.
    const int ransomed = bankRansomAndSeize(target, *mv, dmg);
    // Health is left UNCLAMPED here and at every site below that spends it:
    // Combat::checkOutcome owns the floor, because how far past 0 a hit buried the pet
    // is what the Backup Drive's death-save weighs before that floor erases it.
    target.health -= dmg - ransomed;

    applyRetaliation(actor, target, dmg, wallAbsorbed);
    payCaster(actor, target, mirror, *mv, mitmCopy, dealt, /*reachedHealth=*/dmg > 0);
    applyDeathBlast(actor, target);
    setLast(mv->displayName, dmg, side,
            ransomed > 0 ? TurnKind::RansomedStrike : TurnKind::Strike);
    applyOnHitRiders(target, *mv);
}

// WORKED UP (kRansomBracePowerPctByStage): a turn spent bracing turns the held pool into
// Power. Read off the pool, never spent from it.
void Combat::workUp(Combatant& actor) {
    if (actor.ransomPool <= 0) return;
    actor.powerMultPct +=
        actor.ransomPool * kRansomBracePowerPctByStage[stageIndex(actor.stage)] / 100;
}

// What a siphon can take from a stat standing at `have`: the share it asks for, or as much
// as there is above the floor. A steal is a transfer, so what the floor keeps back is not
// paid to the thief either.
template <typename T>
static T siphonable(T have, T asked, T floor) {
    const T spare = have > floor ? have - floor : T(0);
    return asked < spare ? asked : spare;
}

// A power siphon: `pct` of the target's Power leaves it, down to kStealPowerFloorPct, and
// the thief gains kStealPowerGainPct of what left. True when anything moved.
bool Combat::siphonPower(Combatant& actor, Combatant& target, int pct) {
    const int stolen = siphonable(target.powerMultPct, target.powerMultPct * pct / 100,
                                  kStealPowerFloorPct);
    if (stolen <= 0) return false;
    actor.powerMultPct += stolen * kStealPowerGainPct / 100;
    target.powerMultPct -= stolen;
    return true;
}

// SELF-BUFFS PAY ON DAMAGE IN ANY FORM. A status rider has to reach Health to land
// (applyOnHitRiders), but the swing's payout to its caster only needs damage dealt to
// something: Health, a bubble, a worm copy, a trap that bounced it back. So a ramping kit
// keeps ramping into a defence that is eating its hits, and eventually out-hits it. `dealt`
// is 0 only for a pure rider or a hit a mirror deleted outright.
void Combat::payCaster(Combatant& actor, Combatant& target, Combatant& mirror,
                       const MoveDef& mv, bool mitmCopy, int dealt, bool reachedHealth) {
    if (dealt <= 0) return;
    if (hasLinePassive(actor.linePassives, LinePassive::Lure) && !statsFloored(target))
        siphonPower(actor, target, kPhishLureSiphonPctByStage[stageIndex(actor.stage)]);
    if (actor.ransomPool > 0)
        actor.defense +=
            actor.ransomPool * kRansomStrikeDefensePctByStage[stageIndex(actor.stage)] / 100;
    applyStealTrack(actor, target, mv, reachedHealth);
    applyCrewOnHit(actor, dealt);
    stackLockoutPower(actor, mirror, mv, mitmCopy);
}

// The feeding-frenzy combo: this actor's run of steal-attack casts made with the bubble up.
// A continuing run permanently banks (run length - 1) flat damage into phishComboBonus,
// paid on every later steal-attack hit this fight; it never decays.
//
// Advancing keys on the field (stealPowerPct), which is why the generic boss pool
// leaves stealPowerPct at zero and shreds Defense instead. Breaking keys on ANY attack
// swung while exposed, so a mixed kit cannot swing generics through the exposed
// stretch with its run intact. A Defend cast leaves the run standing, which is why
// this is only reached on the attack branch.
void Combat::trackFrenzyStreak(Combatant& actor, const MoveDef& mv) {
    if (actor.shieldHp <= 0) {
        actor.phishStreak = 0;    // caught out with the bubble down
    } else if (mv.stealPowerPct > 0) {
        actor.phishStreak++;
        if (actor.phishStreak > 1) actor.phishComboBonus += actor.phishStreak - 1;
    }
}

// What this swing is worth BEFORE anything on the far side has a say: the actor's leans,
// its mods, its banked pools and the fight's opening blow. Nothing here reads the target,
// which is what makes it the first phase rather than part of mitigation.
int Combat::swingDamage(Combatant& actor, const MoveDef& mv, Side side,
                        bool swingingSeized) {
    // Base damage scaled by the actor's branch attack-power lean plus any Lockout-track
    // Power stacked this fight. Meltdown Core (mod) adds a comeback bonus while low.
    int mult = actor.powerMultPct + actor.stackPowerBonus;
    // Extortion Ledger (mod), the POWER half: keyed on an unpaid ransom pool, because
    // most fights never reach a seizure. Scaled by what is owed, so the pool is worth
    // carrying rather than merely worth opening.
    if (actor.ransomPool > 0) {
        const int owed = actor.mods.mag2(ModEffect::ExtortionLedger);
        mult += owed * (100 + ledgerGrudgePct(actor)) / 100;
    }
    const int meltdownPct = actor.mods.mag(ModEffect::LowHealthPowerPct);
    if (meltdownPct > 0 && actor.maxHealth > 0) {
        const int healthPct = actor.health * 100 / actor.maxHealth;
        if (healthPct <= meltdownPct)
            mult += actor.mods.mag2(ModEffect::LowHealthPowerPct);
    }
    int dmg = mv.power * mult / 100;
    if (mv.ransomCashPct > 0) dmg += actor.ransomPool * mv.ransomCashPct / 100;
    // Steal-attacks are deliberately low-power and lean on the min-1 penetration floor,
    // so the banked flat bonus is what makes a sustained frenzy dangerous.
    if (mv.stealPowerPct > 0) dmg += actor.phishComboBonus;
    // The wall, spent. Ransomware's one currency it could never cash in. Paid as the cut
    // the stack alone would make, so the bonus reads in the same % the swing is scaled by.
    if (swingingSeized && actor.stackDefenseBonus > 0)
        dmg = dmg * (100 + defenseCutPct(actor.stackDefenseBonus) * kRansomSeizedWallPct /
                               100) / 100;
    // Worm attacker replicas pile onto the parent's swing before mitigation, so it goes
    // through the target's defence like any other damage. The parent's own attacks are
    // weak, so the line's threat scales with the board rather than the move rolled.
    dmg += wormReplicaDamage(actor);
    // Wild-encounter challenge buff. enemyDamageMultPct is 100 for the player, bosses
    // and Sim dummies, so this is a no-op off the wild path.
    if (side == Side::Enemy) dmg = dmg * actor.enemyDamageMultPct / 100;
    // Speed T1 (first strike): the fight's opening blow, multiplied for whoever lands
    // it. Claimed here (before mitigation, before the replica branch), so the full
    // attack is doubled before any wall, and a hit a replica takes still counts as
    // the fight's first. `firstHitLanded_` is set whether or not this side had the
    // tier: the opening is spent by happening.
    if (dmg > 0 && !firstHitLanded_) {
        firstHitLanded_ = true;
        dmg *= actor.firstStrikeMult;
    }
    return dmg;
}

// Worm replication (target side): the hit picks a victim among the parent and every live
// replica, weighted so a defender draws hardest (wormTargetPick). A replica takes all of
// it (no mitigation, riders or overflow) and dies if overrun. Replication makes the worm
// harder to BE the one hit, not tougher. True when a replica took it and the turn is
// over.
bool Combat::replicaAte(Combatant& actor, Combatant& target, const MoveDef& mv, int dmg,
                        Side side) {
    if (target.wormReplicaCount <= 0) return false;
    // A replica is a BODY: it can stand in front of damage, and there is nothing for it to
    // stand in front of when a cast deals none. A pure rider goes past the swarm to the pet
    // that owns it: the PURE RIDER rule (combat.h). Without this guard a worm three
    // defenders deep is ~93% rider-immune, which would make the whole low-economy answer
    // useless against exactly the line it most needs to reach.
    if (dmg <= 0) return false;
    // One rng() draw, only when replicas are out, so no other line perturbs the stream.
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
    if (r.health <= 0) {   // packed: the last replica fills the freed slot
        // Recorded before the pack erases it, so the screen can show the kill
        // (WormKill).
        lastWormKill_ = {/*happened=*/true, /*onPlayer=*/side == Side::Enemy, r.defender};
        target.wormReplicas[victim] = target.wormReplicas[target.wormReplicaCount - 1];
        target.wormReplicas[--target.wormReplicaCount] = WormReplica{};
    }
    setLast(mv.displayName, dealt, side, TurnKind::Strike);
    return true;
}

// THE MITIGATION CHAIN. The one phase that keeps its locals, because they are the phase:
// the pierce ladder, the brace and the floor are one negotiation over a single value, and
// splitting them further would mean handing the pieces a struct of each other. `wallAbsorbed`
// comes back out because Defence T3 pays out of it and only the wall's own share counts.
int Combat::mitigate(Combatant& actor, Combatant& target, const MoveDef& mv, int dmg,
                     int baseDmg, int& wallAbsorbed) {
    wallAbsorbed = 0;
    const bool crewNegates =
        target.crewExploit.armed(CrewExploitKind::NegateNextHits);
    const bool mirrorArmed = target.mods.armed(ModEffect::RaidMirror);
    if (dmg > 0 && (crewNegates || mirrorArmed)) {
        // A crew Exploit charge or RAID Mirror negates the whole hit, whatever its size.
        dmg = 0;
        if (crewNegates) {
            // Crew charges absorb first: the player spent an Exploit use to arm them,
            // so the passive one-shot stays held for after they run out.
            --target.crewExploit.charges;
        } else {
            target.mods.spend(ModEffect::RaidMirror);
        }
        target.mirrorFired = true;
    } else {
        // Effective rating = passive Defense + stacked Cipher-track Defense, put through
        // the Defence curve (defendedDamage), which never reaches immunity. Pierce (the
        // move's own, then the mod's) is applied multiplicatively, so any stack leaves
        // the defender some defence: two 50% pierces are 75%. It only ever shaves a
        // POSITIVE rating toward zero: shredded armour is already below what pierce
        // would ignore. Defence T1 cuts each pierce back before it lands, so the rating
        // already earned stops being routed around (levelDefensePierceResistPct).
        const auto pierced = [&](int value, int piercePct) {
            if (piercePct <= 0 || value <= 0) return value;
            const int p = piercePct * (100 - target.pierceResistPct) / 100;
            return p > 0 ? value * (100 - p) / 100 : value;
        };
        const int modPierce = actor.mods.mag(ModEffect::ArmorPiercePct);
        int reduce = target.defense + target.stackDefenseBonus;
        reduce = pierced(reduce, mv.armorPiercePct);
        reduce = pierced(reduce, modPierce);
        // Power T2 (ring zero): innate pierce, dealt into the same chain and in the
        // same currency as a move's and a mod's, so it compounds multiplicatively
        // with them (three 50% pierces still leave a defence) and Defence T1 blunts
        // it exactly as it blunts the other two. A stat tier that stacked ADDITIVELY
        // here would be the one pierce the wall could not argue with.
        reduce = pierced(reduce, actor.piercePct);
        dmg = defendedDamage(dmg, reduce);
        // Canary Trap (mod): an extra cut on the first hit, outside the Defence curve and
        // never pierced. Consumed only when a hit actually lands (dmg > 0).
        if (ModState* canary = target.mods.find(ModEffect::FirstHitCutPct);
            dmg > 0 && canary && canary->mag > 0 && canary->pending > 0) {
            dmg = dmg * (100 - canary->mag) / 100;
            if (dmg < 0) dmg = 0;
            --canary->pending;
        }
        // A pure rider has no hit for the brace to spend itself on, so it stays up whole.
        if (target.guard > 0 && baseDmg > 0) {    // a defend brace (one-shot)
            // Pierced by the same pair in the same order: a row that ignores a wall
            // ignores a brace too (defs.h).
            int brace = pierced(target.guard, mv.armorPiercePct);
            brace = pierced(brace, modPierce);
            brace = pierced(brace, actor.piercePct);
            // Power T3 (guard smash): the brace's own rung. Pierce resist does not
            // blunt this, because it is a hit too heavy for the guard. Defence
            // answers it by bracing again. Applied after the pierces so a fighter
            // holding both does not get the same reduction charged twice.
            if (actor.guardSmashPct > 0)
                brace = brace * (100 - actor.guardSmashPct) / 100;
            const int unspent = brace > dmg ? brace - dmg : 0;
            dmg = dmg > brace ? dmg - brace : 0;
            // Defence T2: an over-sized brace's remainder carries over
            // (levelDefenseBraceRetainPct). The wall buys efficiency, not a bigger
            // number. Measured against the pre-pierce remainder, so pierce-resist and
            // retention pay once, not twice.
            target.guard = unspent * target.braceRetainPct / 100;
        }
        // Minimum penetration: an attack always lands at least 1 through pure
        // mitigation, so no pet becomes a wall a weak attacker can never chip. Scoped
        // to this branch so RAID Mirror's deliberate negation still zeroes a hit; the
        // shield pool below still absorbs this 1, being a consumable pool not a wall.
        if (baseDmg > 0 && dmg < 1) dmg = 1;
        wallAbsorbed = baseDmg - dmg > 0 ? baseDmg - dmg : 0;
    }
    return dmg > 0 ? dmg : 0;
}

// The three ceilings that act on a hit AFTER mitigation has had its say, in the order they
// compose: a rank multiplier, then a hard cap, then a split that defers part of what is
// left. Each is a mod, and each is inert on a fighter not carrying it.
int Combat::capAndSplit(Combatant& actor, Combatant& target, int dmg, int moveIdx) {
    // Prowlware (mod): the first landed damaging hit is multiplied by the move's
    // attackPowerRank. Consumed after mitigation, so a mirrored hit doesn't burn it.
    if (dmg > 0 && actor.mods.spend(ModEffect::FirstStrikeRankMult)) {
        const int rank = attackPowerRank(actor.moves, moveIdx);
        if (rank > 1) dmg *= rank;
    }
    // ECC Memory (mod): a last-resort ceiling on any single hit, after all mitigation.
    // Thorns/Deadman below read the capped value.
    const int hitCap = target.mods.mag(ModEffect::MaxHitCapPct);
    if (hitCap > 0 && dmg > hitCap) dmg = hitCap;
    // Load Balancer (mod): a hit at or over the threshold is split; splitPct% deferred
    // to the victim's next turn-start (resolveTurn), the rest lands now. It spreads
    // damage rather than reducing it, buying a turn to heal or land a KO. After the ECC
    // cap so the two compose. Thorns/Deadman read only the immediate portion.
    if (ModState* lb = target.mods.find(ModEffect::LoadBalance);
        lb && lb->mag > 0 && dmg >= lb->mag && lb->mag2 > 0) {
        const int deferred = dmg * lb->mag2 / 100;
        if (deferred > 0) {
            lb->pending += deferred;       // comes due at the victim's next turn-start
            dmg -= deferred;
        }
    }
    return dmg;
}

// The Obfuscation shield pool (Phishing): a second health bar, last in the mitigation
// chain. Only the overflow reaches Health, and a hit the pool covers ENTIRELY also lands
// none of its riders (poolAbsorbedHit, read by applyOnHitRiders). The designed counter is
// a pure rider, which never reaches this phase with damage to soak.
// Popping the pool (not merely chewing it down) releases the frenzy ratchet, so the way
// out of a frenzy is "break the bubble", not "wait".
int Combat::soakShieldPool(Combatant& actor, Combatant& target, int dmg) {
    if (dmg <= 0 || target.shieldHp <= 0) return dmg;
    // Poisoned data (MoveDef::poolRetaliateDot): planted on the attacker before the pool is
    // chewed, so a hit that POPS the bubble still poisons.
    if (target.poolDotDamage > 0 && target.poolDotTurns > 0) {
        const int cut = actor.mods.mag(ModEffect::FaradayCut);
        plantDot(actor, target.poolDotDamage * (100 - cut) / 100, target.poolDotTurns);
    }
    if (target.shieldHp >= dmg) {
        target.shieldHp -= dmg;
        dmg = 0;
        // Nothing reached Health, so the impact was stopped: the concussive riders go
        // with it (applyOnHitRiders). A pool that only PARTLY covers the hit stops none
        // of them: some of it landed, and a rider is not a thing you take a share of.
        target.poolAbsorbedHit = true;
    } else { dmg -= target.shieldHp; target.shieldHp = 0; }
    if (target.shieldHp == 0) target.phishShieldPeak = 0;
    return dmg;
}

// Deadman Switch (mod): a hit that KO'd the pet deals a parting blast. A mutual KO resolves
// as a Win (enemy-death priority, checkOutcome). One shot per fight.
void Combat::applyDeathBlast(Combatant& actor, Combatant& target) {
    if (ModState* dead = target.mods.find(ModEffect::DeathBlast);
        target.health <= 0 && dead && dead->mag > 0 && dead->pending > 0) {
        actor.health -= dead->mag;
        --dead->pending;
    }
}

// What a LANDED hit pays its own caster, from the two crew Exploits that read one:
// Escalation banks the hit's final damage as Power for the rest of the fight, and
// Protection Racket rakes part of it back as Health.
void Combat::applyCrewOnHit(Combatant& actor, int dmg) {
    if (dmg <= 0) return;
    // Escalation is charge-metered, so it spends on hits that connected, and unlike the
    // Lockout track it has no cap. Each charge pays for the bigger swing the next one
    // banks.
    if (actor.crewExploit.armed(CrewExploitKind::PowerByDamageDealt)) {
        actor.stackPowerBonus += dmg;
        --actor.crewExploit.charges;
    }
    // Protection Racket: turn-metered rather than charge-metered. The clock is the
    // holder's own turns (tickCrewExploitClock), so a turn that lands nothing still costs
    // one, which is what makes arming it early a decision.
    if (actor.crewExploit.ticking(CrewExploitKind::LeechOnHit)) {
        const int rake = dmg * kCrewRakePct / 100;
        actor.heal(rake > 0 ? rake : 1);   // a hit that landed always pays something
    }
}

// Lockout track: landing the hit stacks the caster's Power for the rest of the fight.
// Additive, never reset, capped per move.
void Combat::stackLockoutPower(Combatant& actor, Combatant& mirror, const MoveDef& mv,
                               bool mitmCopy) {
    if (mv.stackPowerPct <= 0 || actor.stackPowerBonus >= mv.stackPowerCap) return;
    int gain = mv.stackPowerPct;
    if (actor.stackPowerBonus + gain > mv.stackPowerCap)
        gain = mv.stackPowerCap - actor.stackPowerBonus;
    actor.stackPowerBonus += gain;
    // The cap is measured against the caster's own pile, so it bounds what there is to
    // copy rather than what the MITM holder may hold.
    if (mitmCopy) mirror.stackPowerBonus += gain;
}

// The three riders a landed hit plants on its TARGET. None reads the damage (only what
// the move carries and what the target can refuse), so they sit at the end of the
// pipeline. A fully mirrored hit carries none.
void Combat::applyOnHitRiders(Combatant& target, const MoveDef& mv) {
    if (target.mirrorFired) return;          // the hit did not happen at all
    // ECONOMY, not keyword: a rider rides on DAMAGE, so a defence that ate the damage ate
    // the rider with it. A hit an Obfuscation pool swallowed whole lands none of the three.
    // The way through is a turn spent wholly on the effect with no damage (the pure rider
    // rule, combat.h). Such a cast never reaches this guard.
    const bool landed = !target.poolAbsorbedHit;
    if (landed && mv.lockTurns > 0 && target.lockedTurnsLeft == 0) {
        int k = mv.lockTurns;
        const int watchdog = target.mods.mag(ModEffect::WatchdogClamp);
        if (watchdog > 0 && k > watchdog) k = watchdog;
        if (k > 0 && stunLands(target)) {
            target.lockedTurnsLeft = k;
            target.lockResist += k;
        }
    }
    // SCRAMBLE rider: a landed hit reorders and enciphers the target's A+C picker for its
    // next scrambleTurns turns. Refreshes rather than stacks, and never shortens one
    // already running. Crib Sheet (ModEffect::ScrambleWard) refuses the scramble outright,
    // because a list cannot be half scrambled.
    if (landed && mv.scrambleTurns > 0 &&
        target.mods.mag(ModEffect::ScrambleWard) <= 0 &&
        mv.scrambleTurns > target.scrambleTurns) {
        target.scrambleTurns = mv.scrambleTurns;
    }
    // DoT rider (Faraday-pass THREAT): a landed hit plants corruption; dotDamage/turn for
    // dotTurns of the target's upcoming turn-starts. The target's Faraday Cage (mod) cuts
    // the magnitude (100 = immune → nothing planted).
    if (landed && mv.dotDamage > 0 && mv.dotTurns > 0) {
        const int faradayCut = target.mods.mag(ModEffect::FaradayCut);
        stackDot(target, mv.dotDamage * (100 - faradayCut) / 100, mv.dotTurns);
    }
}

// The DEFEND branch, whole. It shares nothing with the attack pipeline above except the
// MITM mirror and the slot a seizure would claim, which is why it is one call up there
// rather than an `else` wrapped round three hundred lines.
void Combat::applyDefend(Combatant& actor, Combatant& mirror, const MoveDef& mv,
                         bool mitmCopy, int moveIdx, Side side) {
    // Defend: brace against the next hit, scaled by the caster's Defense stat
    // (defenseMultPct), symmetric to Power→attack. An Obfuscation row
    // (MoveDef::shieldPool) pools additively into shieldHp instead: a second health
    // bar that recasting stacks. Each gain is also handed to Malbeast In The Middle
    // (mitmCopy), additively on whatever the holder already had.
    const int braced = mv.power * actor.defenseMultPct / 100;
    // Asked before the brace even though the spawn happens after this resolves. A
    // Defend's replicaSpawnPct is 100 on every row that has one, so a free slot is the
    // whole of the question.
    const bool spawnsDefender = mv.replicaSpawnPct > 0 && replicates(actor) &&
                                actor.wormReplicaCount < kWormReplicaSlots;
    if (mv.shieldPool > 0) {
        actor.shieldHp += braced;
        // Poisoned data: a pool row may arm a retaliation against whoever strikes the
        // bubble (the attack path above). Rides the pool rather than the brace, so a
        // defend-heavy pet can hold it without spending its one attack slot.
        if (mv.poolRetaliateDot > 0 && mv.poolRetaliateTurns > 0) {
            actor.poolDotDamage = mv.poolRetaliateDot;
            actor.poolDotTurns = mv.poolRetaliateTurns;
        }
        // Ratchet the frenzy high-water mark (chooseMove reads it), so re-casting onto
        // a live pool is how a pet holds a frenzy open past the hits that would pop it.
        if (actor.shieldHp > actor.phishShieldPeak)
            actor.phishShieldPeak = actor.shieldHp;
        if (mitmCopy) {
            mirror.shieldHp += braced;
            if (mirror.shieldHp > mirror.phishShieldPeak)
                mirror.phishShieldPeak = mirror.shieldHp;
        }
    } else if (spawnsDefender) {
        // A Worm's defend does not brace: the body it puts on the board (rollWormSpawn,
        // after this resolves) IS the move. The row's `power` exists only so the turn
        // still does something when every replication slot is full.
    } else {
        actor.guard += braced;
        if (mitmCopy) mirror.guard += braced;
    }
    workUp(actor);
    if (mv.ransomCashPct > 0) mirror.health -= actor.ransomPool * mv.ransomCashPct / 100;
    // Cipher track: the cast stacks the caster's DEF rating for the fight, capped per
    // move; the Defence curve keeps the total from ever reaching immunity.
    if (mv.stackDefensePct > 0 && actor.stackDefenseBonus < mv.stackDefenseCap) {
        int gain = mv.stackDefensePct;
        if (actor.stackDefenseBonus + gain > mv.stackDefenseCap)
            gain = mv.stackDefenseCap - actor.stackDefenseBonus;
        actor.stackDefenseBonus += gain;
        if (mitmCopy) mirror.stackDefenseBonus += gain;
    }
    // Once that wall is FULL, the next thing to hit it is seized rather than absorbed
    // (RansomSeizure). The full wall is the only condition. The seizure starts the
    // ransom clock itself, so no second event has to coincide. Asked after the stack
    // above so the cast that fills the cap is the one that arms. `moveIdx < 0` is a
    // hijacked cast (Execution-Override), which owns no slot to seize into.
    if (mv.stackDefensePct > 0 && moveIdx >= 0 &&
        actor.stackDefenseBonus >= mv.stackDefenseCap && !actor.ransomSeizure.holding()) {
        actor.ransomSeizure.armed = true;
        actor.ransomSeizure.slot = moveIdx;
    }
    // Trojan trap (Trojan line): a trap move ARMS a trap (its power is 0, so the guard
    // line above is a no-op) that stacks up to kTrojanTrapCap and springs on the enemy's
    // next hit (attack path above). When the pile is full the oldest trap drops.
    if (mv.trapArm > 0) {
        if (actor.trojanTrapCount >= kTrojanTrapCap) {
            for (int i = 1; i < kTrojanTrapCap; ++i)
                actor.trojanTraps[i - 1] = actor.trojanTraps[i];
            actor.trojanTrapCount = kTrojanTrapCap - 1;
        }
        actor.trojanTraps[actor.trojanTrapCount++] = &mv;
    }
    setLast(mv.displayName, 0, side, TurnKind::Plain);
}

// Everything the TARGET deals back for having been hit, in the order a fighter holding all of
// it is answered: the wall's backscatter first, then the two thorns mods. Called once the hit
// has been spent on Health: `dmg` is what landed and `wallAbsorbed` what the mitigation
// chain's wall ate, and a fighter carrying both is paid for each. Every payout chips
// `actor.health` and nothing else; the Deadman Switch is not here because it fires on the KO
// rather than on the hit. Uses no rng().
void Combat::applyRetaliation(Combatant& actor, Combatant& target, int dmg, int wallAbsorbed) {
    // Defence T3 (backscatter): a share of what the wall just ate is dealt back to whoever
    // swung. Out of `wallAbsorbed` rather than out of the attack, so the rung pays for
    // absorbing and cannot pay a fighter nothing reached.
    if (wallAbsorbed > 0 && target.backscatterPct > 0) {
        const int back = wallAbsorbed * target.backscatterPct / 100;
        if (back > 0) actor.health -= back;
    }
    if (dmg <= 0) return;
    // Honeytoken (mod): a landed hit chips the attacker back, a flat number for landing it
    // at all. Mods are player-side, so it only ever reflects onto an enemy that hit the pet.
    const int thorns = target.mods.mag(ModEffect::Thorns);
    if (thorns > 0) {
        actor.health -= thorns;
    }
    // Tripwire (mod): Honeytoken's shape, but only while the pet is critically low. Its own
    // ModEffect kind so it never pools with an always-on Thorns alongside it.
    const int condThorns = target.mods.mag(ModEffect::ConditionalThorns);
    if (condThorns > 0 && target.maxHealth > 0) {
        const int hpPct = target.health * 100 / target.maxHealth;
        if (hpPct <= target.mods.mag2(ModEffect::ConditionalThorns)) {
            actor.health -= condThorns;
        }
    }
}

// A Trojan trap spends itself on an incoming attack: delete trapEvasionPct% of the hit,
// reflect trapReboundPct% of everything the trap avoided through the attacker's CURRENT
// (rotting) defense, then strip trapArmorRot flat % Defense for the rest of the fight, so
// rebound grows as the armor rots. `baseDmg` is the pre-mitigation hit, which is what the
// rebound is measured against; the return is what still reaches the target. Only the top
// trap springs, and a target holding none returns `dmg` untouched. Uses no rng().
int Combat::springTrojanTrap(Combatant& actor, Combatant& target, int dmg, int baseDmg) {
    if (baseDmg <= 0 || target.trojanTrapCount <= 0) return dmg;
    const MoveDef* trap = target.trojanTraps[--target.trojanTrapCount];
    target.trojanTraps[target.trojanTrapCount] = nullptr;
    if (trap->trapEvasionPct > 0) dmg = dmg * (100 - trap->trapEvasionPct) / 100;
    if (dmg < 0) dmg = 0;
    const int mitigated = baseDmg - dmg;          // total the Trojan avoided
    if (trap->trapReboundPct > 0 && mitigated > 0) {
        int rebound = mitigated * trap->trapReboundPct / 100;
        rebound = defendedDamage(rebound, actor.defense);   // through the attacker's defense
        if (rebound > 0) {
            actor.health -= rebound;
        }
    }
    // Rot armor for next time. Flat and unfloored, so it is the only thing that can
    // push a rating below zero, which a deep wall cannot out-invest (tunables.h).
    if (trap->trapArmorRot > 0 && !statsFloored(actor))
        actor.defense -= trap->trapArmorRot;
    return dmg;
}

// The Ransomware line's pair, both keyed on a hit that already got through everything else.
//
// Ransom Note (the passive): with the window armed, `dmg` is banked into ransomPool instead
// of taken and the countdown resets to kRansomHoldTurns. The returned number is what was
// banked, which the caller pays back to Health. Only the number is deferred, so every rider
// still fires on impact and the KO check sees Health that hasn't moved.
//
// The SEIZURE: a full Cipher wall with a live ransom takes the attack that hit it and swings
// it from the brace's own slot until the ransom settles. Only a landed attack, and never an
// unresolved wildcard row: the ransomer has no pool to resolve one with, so it would swing
// an empty slot. The slot written is the target's (the one its own brace armed), independent
// of the caster's index for `mv`. Uses no rng().
int Combat::bankRansomAndSeize(Combatant& target, const MoveDef& mv, int dmg) {
    if (dmg <= 0) return 0;
    int ransomed = 0;
    if (target.ransomArmed) {
        ransomed = dmg;
        target.ransomPool += dmg;
        target.ransomTurnsLeft = kRansomHoldTurns;
        target.ransomArmed = false;   // the window closes on the hit it catches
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
                target.chainFollow[slot] = nullptr;   // the payload, not the toolkit
            // The seizure runs the ransom clock, which is also its release: a pet that
            // keeps diverting hits keeps the move, one that stops hands it back.
            target.ransomTurnsLeft = kRansomHoldTurns;
            lastSeizure_ = {/*happened=*/true, /*onPlayer=*/&target == &player_};
        }
        seize.armed = false;
    }
    return ransomed;
}

// The steal track, and the frenzy heal that hangs off it. Lifted whole out of
// applyEffect so the mitigation chain there reads as one thing: every branch below is
// a landed hit paying out, and the caller has already decided that a hit landed.
// Draws rng() only through Perfect Bite, at the point applyEffect always drew it.
void Combat::applyStealTrack(Combatant& actor, Combatant& target, const MoveDef& mv,
                             bool reachedHealth) {
    // Every non-zero steal* field fires, independently: a move setting more than one
    // steals more than one. stealPowerPct/stealDefensePct are unconditional;
    // stealSpeedPct/stealCurrentHpPct also need the caster's Obfuscation bubble up, so
    // going aggressive with the volatile pair costs bubble uptime. Per-field detail is on
    // MoveDef (defs.h).
    //
    // Every branch is a TRANSFER, so a floored target (Net Neutrality) pays the thief
    // nothing. Checked per-branch, not around the block, because stealCurrentHpPct is in
    // here and Health is not one of the floored leans.
    const bool floored = statsFloored(target);
    bool powerSiphoned = false;
    if (mv.stealPowerPct > 0 && !floored)
        powerSiphoned = siphonPower(actor, target, mv.stealPowerPct);
    if (mv.stealDefensePct > 0 && !floored) {
        // A share of what is THERE: a rating already shredded below zero has nothing to
        // give, and the siphon never pushes one past it.
        const int stolen = target.defense * mv.stealDefensePct / 100;
        if (stolen > 0) {
            actor.defense += stolen;
            target.defense -= stolen;
        }
    }
    // Perfect Bite: rolled once per hit, only when the move carries a bubble-gated
    // field and the bubble is up, so a fight without the track draws no rng(). A
    // move setting both gated fields takes a second roll for which one doubles.
    const bool bubbleUp = actor.shieldHp > 0;
    const bool bubbleGatedMove = mv.stealSpeedPct > 0 || mv.stealCurrentHpPct > 0;
    bool bite = false, biteHitsSpeed = mv.stealSpeedPct > 0;
    if (bubbleUp && bubbleGatedMove) {
        bite = bubbleBiteRolls(actor.stage);
        if (bite && mv.stealSpeedPct > 0 && mv.stealCurrentHpPct > 0)
            biteHitsSpeed = (rng() % 2 == 0);
    }
    // The pool bonus applies to whichever gated steal fires, on top of the base and
    // any Perfect-Bite doubling: the bubble enables these two and sets their size.
    const int poolBonus = phishPoolSiphonBonusPct(actor);
    if (bubbleUp && mv.stealSpeedPct > 0 && !floored) {
        int pct = mv.stealSpeedPct;
        // The Phishing Rod scales only the bite half, the bonus on top of the
        // move's base siphon.
        if (bite && biteHitsSpeed)
            pct += mv.stealSpeedPct *
                   (100 + actor.mods.mag(ModEffect::StealAmplifyPct)) / 100;
        // FLOAT: a percentage of the target's already-siphoned speed truncates to 0
        // in int arithmetic once speed nears the floor, killing repeat steals.
        pct += mv.stealSpeedPct * poolBonus / 100;
        const float stolen = siphonable(target.speed, target.speed * pct / 100.0f,
                                        static_cast<float>(kStealSpeedFloor));
        if (stolen > 0.0f) {
            actor.speed += stolen;
            target.speed -= stolen;
        }
    }
    // The drain is the only steal that takes the target's Health, so like a status rider
    // it needs the hit to reach Health. Otherwise it would drain through a bubble.
    if (bubbleUp && mv.stealCurrentHpPct > 0 && reachedHealth) {
        int pct = mv.stealCurrentHpPct;
        if (bite && !biteHitsSpeed)
            pct += mv.stealCurrentHpPct *
                   (100 + actor.mods.mag(ModEffect::StealAmplifyPct)) / 100;
        pct += mv.stealCurrentHpPct * poolBonus / 100;
        const int stolen = target.health * pct / 100;   // lifesteal: target's
        if (stolen > 0) {                               // CURRENT health drains
            target.health -= stolen;                    // straight to the caster
            actor.heal(stolen);
        }
    }
    if (mv.stealMaxHpPct > 0 && !floored) {
        const int stolen = target.maxHealth * mv.stealMaxHpPct / 100;
        if (stolen > 0 && target.maxHealth - stolen >= 1) {
            target.maxHealth -= stolen;                 // permanent for the fight
            if (target.health > target.maxHealth) target.health = target.maxHealth;
            // The pool MOVES: ceiling and the Health inside it both cross. Combat
            // has no heal to climb into a raised ceiling, so a bare maxHealth gain
            // would read as a pure debuff on the victim and nothing for the caster.
            actor.maxHealth += stolen;
            actor.health += stolen;
        }
    }
    // Feed-frenzy: a landed POWER siphon from inside an Obfuscation bubble
    // devours a sliver of the shield as healing (kFrenzyHealPermille, at least 1),
    // so a stacked shield both tanks and sustains. No shield up -> no heal.
    if (powerSiphoned && actor.shieldHp > 0) {
        int heal = actor.shieldHp * kFrenzyHealPermille / 1000;
        if (heal < 1) heal = 1;
        actor.heal(heal);
    }
}


bool Combat::ransomArmRolls(const Combatant& c) {
    // Scaled by the ransomer's stage. The passive check short-circuits before any rng()
    // draw, so a side without it never perturbs the deterministic stream.
    if (!hasLinePassive(c.linePassives, LinePassive::RansomNote)) return false;
    const int pct = kRansomArmPctByStage[stageIndex(c.stage)];
    if (pct <= 0) return false;
    return static_cast<int>(rng() % 100) < pct;
}

bool Combat::bubbleBiteRolls(Stage stage) {
    // applyEffect has already checked the bubble and the gated field, so this is purely the
    // stage-scaled chance. Short-circuits before the draw at 0% (Boot).
    const int pct = kPhishingBiteChancePctByStage[stageIndex(stage)];
    if (pct <= 0) return false;
    return static_cast<int>(rng() % 100) < pct;
}

int stunLandPct(const Combatant& c) {
    const int rating = (c.lockResist > 0 ? c.lockResist * kLockResistRatingPerPoint : 0) +
                       c.stunResistRating;
    if (rating <= 0) return 100;
    // The curve never reaches zero; the clamp only stops rounding from getting there.
    const int pct = defendedDamage(100, rating);
    return pct < 1 ? 1 : pct;
}

bool Combat::stunLands(const Combatant& target) {
    // No roll needed: a target with no resistance of either kind (banked or standing
    // from max-Health points) is always frozen, and never draws here.
    const int pct = stunLandPct(target);
    if (pct >= 100) return true;
    return static_cast<int>(rng() % 100) < pct;
}

void Combat::syncWormSpeed() {
    // Shared Resources: the worm's speed IS the opponent's, so pickNextActor always deals
    // actions 1:1 and nothing out-actions a worm. Only with exactly one worm. Two are
    // already in lockstep, and matching each to the other would swap forever.
    const bool pw = replicates(player_), ew = replicates(enemy_);
    if (pw == ew) return;
    if (pw) player_.speed = enemy_.speed;
    else    enemy_.speed = player_.speed;
}

void Combat::rollWormSpawn(Combatant& actor, const MoveDef* mv) {
    // Slots are the hard cap; a full board doesn't roll, so it draws no rng.
    if (actor.wormReplicaCount >= kWormReplicaSlots) return;
    // Replication Bus (mod) raises the rate and leaves the cap: the slot check above
    // still runs first, so an equipped mod never changes the rng draw count.
    const int spawnPct = mv->replicaSpawnPct + actor.mods.mag(ModEffect::ReplicaSpawnPct);
    if (static_cast<int>(rng() % 100) >= spawnPct) return;
    WormReplica& r = actor.wormReplicas[actor.wormReplicaCount];
    r = WormReplica{};
    r.defender = mv->kind == MoveDef::Kind::Defend;
    if (r.defender) {
        // A defender is a body: real Health, no swing. Size banked from the attackers
        // already out (wormDefenderHealth), so spawn order is the player's decision.
        r.maxHealth = wormDefenderHealth(actor, mv->replicaHealthPct);
        r.health = r.maxHealth;
    } else {
        // An attacker is thin (one hit takes it), and pays by piling onto the parent's
        // swings (wormReplicaDamage), scaled by the same attack lean the parent uses.
        r.maxHealth = 1;
        r.health = 1;
        r.attack = wormAttackerDamage(actor, mv->power, mv->replicaPowerPct);
    }
    ++actor.wormReplicaCount;
}

int Combat::execOverrideChance(const Combatant& trojan) const {
    // Returns 0 before any rng() draw at the call site, so a pet without the passive never
    // perturbs the stream. Base chance is low; each armed trap adds its
    // trapPassiveBonusPct, so holding all three traps makes the hijack likely.
    if (!hasLinePassive(trojan.linePassives, LinePassive::ExecOverride)) return 0;
    int pct = kExecOverrideBasePct;
    for (int i = 0; i < trojan.trojanTrapCount; ++i)
        if (trojan.trojanTraps[i]) pct += trojan.trojanTraps[i]->trapPassiveBonusPct;
    // Ring-0 Shim (mod) adds to the same sum the traps do, so it rewards a trap build
    // rather than substituting for one.
    pct += trojan.mods.mag(ModEffect::ExecOverridePct);
    return pct;
}

// One fighter's turn, in the order the phases are gated on (test_pipeline_* in
// test_combat.cpp): the turn-start ticks, the stun, the move pick, a hijack, a wind-up,
// the cast, and a FAILOVER repeat. Each phase that can end the turn says so.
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
    // Load Balancer (mod): the deferred half of an earlier big hit comes due at the start of
    // the victim's turn, before anything else, so a fatal debt ends the turn without the
    // actor getting to act; checkOutcome() after step() then reads the KO.
    if (ModState* lb = actor.mods.find(ModEffect::LoadBalance); lb && lb->pending > 0) {
        const int due = lb->pending;
        lb->pending = 0;
        actor.health -= due;
        if (actor.health <= 0) {                          // the debt came due, fatally
            setLast("OVERLOAD", due, side, TurnKind::Plain);
            return true;
        }
    }

    // DoT: corruption an earlier hit planted bites at the start of every one of the
    // victim's turns, independent of any lock. A frozen process still rots. Ticks before
    // the lock burn so a fatal DoT ends the turn even while stunned. Faraday Cage (mod)
    // already cut the magnitude when the DoT was applied (applyEffect).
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
    // Regen (mod): last of the three turn-start ticks, and only on a fighter that survived
    // the other two. A heal running first would cancel the rot before it bites, which only
    // Faraday Cage may do. Coming last, regen cannot undo the tick currently killing the
    // fighter. No popup of its own; the climbing Health bar is the feedback, and this
    // turn's move would overwrite the slot anyway.
    if (const int regen = actor.mods.mag(ModEffect::RegenPerTurn); regen > 0 && actor.health > 0) {
        actor.heal(regen);
    }

    // Health T3 (scrubbing): the stat's own regen, on the same footing and in the same
    // slot as the mod above. Last of the turn-start ticks, and only on a fighter that
    // survived the other two, so it recovers from the fight and never from the tick
    // currently killing you. A share of BASE Health (healthBody) rather than max: a heal
    // that grew with every Health point bought it compounded into a pet nothing could
    // out-damage. Always at least 1 on a fighter that earned it, so a rung never looks
    // broken on a small pet.
    if (actor.scrubPct > 0 && actor.health > 0) {
        const int heal = healthBody(actor) * actor.scrubPct / 100;
        actor.heal(heal > 0 ? heal : 1);
    }
}

bool Combat::settleRansom(Combatant& actor, Side side) {
    // Ransom Note, the WINDOW half. Rolled per TURN rather than per incoming hit, so a
    // linked duel stays in step: the window is fixed by the seed before the turn plays out
    // and can't depend on how the opponent's speed deals actions inside it. An armed window
    // stays open until a hit lands in it (applyEffect closes it), so the chance sets how
    // often a hit is ransomed.
    if (!actor.ransomArmed) actor.ransomArmed = ransomArmRolls(actor);

    // ...and the BILL half. The countdown burns one of the RANSOMER's own turns per tick,
    // not one per incoming action, so a fast opponent buys more hits inside the window
    // rather than a faster payout. At zero the whole pool lands in one blow, which can kill.
    // Paying costs the turn (unlike the ticks above, which fold into it): the pool's point
    // is arriving as one legible blow. Ahead of the stun, so a frozen pet still pays.
    if (actor.ransomTurnsLeft > 0 && --actor.ransomTurnsLeft == 0) {
        // Outside the pool check: a ransom that caught no damage still ends here, and a
        // seizure must not outlive the hold that justified it.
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
    // STUN: a landed hit's lockTurns rider freezes `actor` for a few of its own turns.
    // A pure skip, no delayed fire.
    if (actor.lockedTurnsLeft > 0) {
        actor.lockedTurnsLeft--;
        setLast("STUN LOCK", 0, side, TurnKind::Stunned);
        return true;
    }
    // The scramble is measured in the victim's OWN turns, like the stun above, but it
    // never skips one, so it is shed here, where a turn is taken, and not in the
    // freeze branch that returns early.
    if (actor.scrambleTurns > 0) actor.scrambleTurns--;   // the sentinel never counts down
    // Only a turn spent fighting sheds a resist point (one burned to the lock or a ransom
    // bill returned above), so resistance grows through a chain and drains once it breaks.
    if (actor.lockResist > actor.lockResistFloor) actor.lockResist--;
    return false;
}

Combat::TurnCast Combat::pickCast(Combatant& actor, Side side) {
    TurnCast cast;
    if (side == Side::Player && forcedMoveIdx_ >= 0 &&
        forcedMoveIdx_ < static_cast<int>(actor.moves.size())) {
        // A committed override ignores the lean and the no-consecutive rule, so it can
        // chain the same move twice, and it resets any in-progress channel.
        cast.moveIdx = forcedMoveIdx_;
        forcedMoveIdx_ = -1;
        actor.channelMoveIdx = -1;
        actor.channelLeft = 0;
        actor.chainSlot = -1;    // commanding a move breaks a chain mid-flight
    } else if (actor.channelMoveIdx >= 0) {
        cast.moveIdx = actor.channelMoveIdx;          // committed mid-channel
    } else {
        cast.moveIdx = chooseMove(actor);
    }
    // A chained move's follow-up step, committed by last turn's entry cast. Overrides the
    // roll so the step lands on the very next turn: the entry already spent its turn on a
    // real move, which separates a chain from a wind-up. `moveIdx` stays the ENTRY's slot, so
    // everything keying off the cast slot still points at what was equipped.
    if (actor.chainSlot >= 0 && actor.chainSlot < static_cast<int>(actor.chainFollow.size())) {
        cast.chained = actor.chainFollow[actor.chainSlot];
        if (cast.chained) cast.moveIdx = actor.chainSlot;
        actor.chainSlot = -1;
    }
    cast.mv = cast.chained ? cast.chained : actor.moves[cast.moveIdx];

    // METAMORPHIC: a wildcard row does not cast itself. It rolls one of the moves this pet
    // could have been. One branch, not a loop, so a nested wildcard resolves as an ordinary
    // move; an empty pool leaves `mv` as the row itself. Unreachable from `chained`, which
    // is a payload rather than a slot and has no pool.
    if (!cast.chained && moveIsWildcard(*cast.mv) && cast.moveIdx >= 0 &&
        cast.moveIdx < static_cast<int>(actor.wildPools.size())) {
        cast.wild = &actor.wildPools[cast.moveIdx];
        if (const MoveDef* drawn = wildPick(*cast.wild, rng())) {
            cast.mv = drawn;
            // What the picker's LOCK band offers. Written on the roll, because an
            // operator locks the move they saw come up.
            actor.wildPools[cast.moveIdx].lastRolled = drawn;
        }
    }
    return cast;
}

bool Combat::hijackCast(Combatant& actor, Combatant& target, const TurnCast& cast,
                        Side side) {
    // Execution-Override (Trojan passive): `target`, the side NOT acting, hijacks the
    // actor's freshly-picked move and runs it back at them, consuming their turn.
    // execOverrideChance is 0 for a non-Trojan target, so rng() is only drawn when the
    // passive is live. moveIdx = -1 keeps the hijacked cast out of the Trojan's mod state.
    if (actor.channelMoveIdx >= 0) return false;
    const int hijackPct = execOverrideChance(target);
    if (hijackPct <= 0 || static_cast<int>(rng() % 100) >= hijackPct) return false;
    applyEffect(target, actor, cast.mv, opposite(side), /*moveIdx=*/-1);
    actor.lastMoveIdx = cast.moveIdx;             // the actor still "used" it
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
    // POLYMORPH, and the identity a borrowed row brings with it. Both run BEFORE the cast
    // resolves, so this move swings with the stats absorbing it just paid, and a Worm row
    // spawns on the same turn it grants Replication.
    if (cast.wild) actor.linePassives |= wildBorrowedPassives(*cast.wild, cast.mv);
    polymorphAbsorb(actor, cast.mv);
    // Mutation Engine's axis, recorded on the CAST rather than on whichever riders survived
    // the target's defences: what it reads is the range of things this fighter reached for.
    if (!actor.polymorphic) return;
    const uint32_t before = actor.effectsSeen;
    actor.effectsSeen |= moveEffectMask(*cast.mv);
    // Mutation Engine (mod): a rider KIND this fighter has not reached for before pays the
    // passive's own stat point, the same way an unlearned move does. An amplifier of
    // Polymorph rather than a flat bonus beside it.
    if (const int per = actor.mods.mag(ModEffect::PolymorphEffectPct); per > 0) {
        int fresh = 0;
        for (uint32_t d = actor.effectsSeen & ~before; d; d &= d - 1) ++fresh;
        polymorphPay(actor, cast.mv->kind, per * fresh);
    }
}

void Combat::landCast(Combatant& actor, Combatant& target, const TurnCast& cast,
                      Side side) {
    const MoveDef* mv = cast.mv;
    applyEffect(actor, target, mv, side, cast.moveIdx);
    // Tempo refund (MoveDef::speedRefundPct): part of an action's gauge back to whoever
    // just spent a turn bracing. Here and not in applyEffect, because the refund is the
    // turn, which belongs to `actor`: an Execution-Override hijack calls applyEffect
    // directly and must not pay tempo to a fighter that spent nothing.
    if (mv->kind == MoveDef::Kind::Defend && mv->speedRefundPct > 0) {
        float& gauge = side == Side::Player ? plGauge_ : enGauge_;
        gauge += kSpeedActionThreshold * mv->speedRefundPct / 100.0f;
        // A refund shortens the wait, never grants an action outright.
        if (gauge >= kSpeedActionThreshold) gauge = kSpeedActionThreshold - 1;
    }
    // Hand the slot to this move's follow-up step. Set after the entry RESOLVED, so a cast
    // that killed the target commits nothing. `chained` guards the loop: a step never
    // chains onward, so a pair is two turns and not a track a fighter can't get off.
    if (!cast.chained && cast.moveIdx >= 0 &&
        cast.moveIdx < static_cast<int>(actor.chainFollow.size()) &&
        actor.chainFollow[cast.moveIdx] && outcome_ == Outcome::Ongoing)
        actor.chainSlot = cast.moveIdx;
    // Replication: a cast carrying replicaSpawnPct rolls for a copy once RESOLVED, so a
    // fresh replica joins the next swing rather than the one that spawned it. One site for
    // both kinds: the move's `kind` picks which appears. Guarded on the field AND the
    // line, so no other line draws rng here.
    if (mv->replicaSpawnPct > 0 && replicates(actor)) rollWormSpawn(actor, mv);
    actor.lastMoveIdx = cast.moveIdx;
}

void Combat::repeatOnFailover(Combatant& actor, Combatant& target, const TurnCast& cast,
                              Side side) {
    // FAILOVER (crew Exploit): one charge runs THIS cast a second time against the same
    // target, on the spot. This wraps the cast, not the turn, so the turn-start ticks,
    // the tempo refund and the chain hand-off run once and holding a spare never costs
    // a second DoT tick. What repeats is the swing and the roll hanging off it,
    // rollWormSpawn included.
    //
    // Every early return in resolveTurn (stunned, mid-channel, hijacked) leaves the charge
    // unspent, there having been no cast to stand in for. One extra pass, never a loop.
    if (!actor.crewExploit.armed(CrewExploitKind::SpareFailover) || target.health <= 0 ||
        outcome_ != Outcome::Ongoing)
        return;
    --actor.crewExploit.charges;
    applyEffect(actor, target, cast.mv, side, cast.moveIdx);
    if (cast.mv->replicaSpawnPct > 0 && replicates(actor)) rollWormSpawn(actor, cast.mv);
}

void Combat::checkOutcome() {
    // The one place a pet is judged overwhelmed, and so the one place a death-save runs.
    // Everything that spends Health leaves it unclamped and lands here, so a save reads the
    // pet's STATE rather than the thing that got it there.
    //
    // Backup Plan B (crew Exploit) checks the hole first: the player spent an Exploit use
    // on it, so a granted one-shot stays held for a later hole. It restores TO half of max
    // (the Backup Drive below ADDS half to wherever the pet ended up) and pays the
    // overkill back as Power, multiplied by the turns still on its clock: a bigger blow
    // rallies harder. One shot. Asked of both sides, since a tournament opponent arms its
    // own Exploits.
    auto rallySave = [](Combatant& c) {
        if (c.health > 0 || !c.crewExploit.ticking(CrewExploitKind::DeathSaveRally))
            return;
        const int overkill = -c.health;
        c.health = c.maxHealth / 2;
        if (c.health < 1) c.health = 1;              // a 1-HP fighter still gets back up
        c.stackPowerBonus += overkill * c.crewExploit.turns;
        c.crewExploit = CrewExploitState{};
    };
    rallySave(player_);
    rallySave(enemy_);
    if (player_.health <= 0) player_.restoreFromBackup();
    // ...and the floor, after the save has had its look at how deep the hole is.
    if (player_.health < 0) player_.health = 0;
    if (enemy_.health < 0) enemy_.health = 0;
    if (enemy_.health <= 0) outcome_ = Outcome::Win;        // win takes priority
    else if (player_.health <= 0) outcome_ = Outcome::Lose;
    else if (turnsTaken_ >= kCombatTurnCap) {
        // The turn limit: CALLED on each side's share of its own max Health, cross-
        // multiplied so no rounding decides it, and a Draw only on an exact tie.
        const int64_t pl = int64_t{player_.health} * (enemy_.maxHealth > 0 ? enemy_.maxHealth : 1);
        const int64_t en = int64_t{enemy_.health} * (player_.maxHealth > 0 ? player_.maxHealth : 1);
        outcome_ = pl > en ? Outcome::Win : en > pl ? Outcome::Lose : Outcome::Draw;
    }
}

bool Combat::pickNextActor() {
    // Re-matched at EVERY scheduling tick, so a mid-fight speed change on either side is
    // matched the instant it lands.
    syncWormSpeed();
    // Fill both gauges by live speed (min 1, so a fully-siphoned pet still acts and the
    // loop terminates) until one reaches the threshold; that side acts and spends one
    // threshold's worth, leaving the other's carry to build. Ties go to the player.
    // Actions are therefore dealt in proportion to relative speed. effectiveSpeed, not
    // `speed`: Speed T3 pays on Health already lost, so the bonus is re-read at every
    // scheduling tick, which is also why this function re-matches instead of fixing the
    // order at the start.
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
    if (outcome_ != Outcome::Ongoing || overrideOpen_) return false;
    takeTurn(playerTurn_ ? Side::Player : Side::Enemy);
    playerTurn_ = pickNextActor();   // schedule the next actor by relative speed
    return true;
}

// One whole turn by `side`, scheduled or handed over by a failed escape: everything a turn
// spends or resets happens here, so the two can never differ in what they count.
void Combat::takeTurn(Side side) {
    // One-turn lifetime, like lastDamage_ and friends.
    lastWormKill_ = {};
    lastSeizure_ = {};
    // Feeding-frenzy streak, computed BEFORE resolveTurn so applyEffect's combo bonus sees
    // this hit's own place in the run.
    const bool byPlayer = side == Side::Player;
    if (streakCount_ > 0 && byPlayer == streakIsPlayer_) ++streakCount_;
    else { streakCount_ = 1; streakIsPlayer_ = byPlayer; }
    // An Exploit a side fires itself SPENDS the turn (Combatant::autoExploit), so it is
    // asked before the move roll and short-circuits it. The clocks below still run,
    // and so does step's scheduler: a turn spent arming is still a turn taken.
    Combatant& actor = seat(side);
    if (!fireAutoExploit(actor, side)) resolveTurn(actor, seat(opposite(side)), side);
    ++turnsTaken_;
    checkOutcome();
    // Both sides are offered the turn; each kind takes only the clock it answers to.
    tickCrewExploitClock(seat(side), /*actedThisTurn=*/true);
    tickCrewExploitClock(seat(opposite(side)), /*actedThisTurn=*/false);
}

bool Combat::fireAutoExploit(Combatant& actor, Side side) {
    if (actor.autoExploitFired || !actor.autoExploit.label ||
        actor.autoExploit.kind == CrewExploitKind::None)
        return false;
    // A fraction of this fighter's OWN max, so the wait is the same number of proportional
    // hits whatever its Health pool. A 100% threshold means "open with it".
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

void Combat::tickCrewExploitClock(Combatant& c, bool actedThisTurn) {
    // Two turn-metered kinds on opposite clocks. Backup Plan B is a death-save, so its
    // clock is the INCOMING turns it covers: three turns means the opponent's next three.
    // Protection Racket rides the holder's own swings, so it burns a turn when the holder
    // acts: three of yours is a promise about a number of swings.
    //
    // A turn spent stunned, rotting or paying still counts on either clock: the caller
    // ticks after the whole turn resolved, so resolveTurn's early returns count as swings.
    if (!actedThisTurn && c.crewExploit.ticking(CrewExploitKind::DeathSaveRally))
        --c.crewExploit.turns;
    if (actedThisTurn && c.crewExploit.ticking(CrewExploitKind::LeechOnHit))
        --c.crewExploit.turns;
}

int Combat::overrideMoveCount() const {
    return static_cast<int>(player_.moves.size());
}

int Combat::overrideLockCount() const {
    int n = 0;
    for (const WildPool& p : player_.wildPools)
        if (p.lastRolled) ++n;
    return n;
}

int Combat::overrideLockSlot(int i) const {
    if (i < 0) return -1;
    for (size_t s = 0; s < player_.wildPools.size(); ++s) {
        if (!player_.wildPools[s].lastRolled) continue;
        if (i-- == 0) return static_cast<int>(s);
    }
    return -1;
}

const MoveDef* Combat::overrideLockMove(int i) const {
    const int slot = overrideLockSlot(i);
    return slot < 0 ? nullptr : player_.wildPools[slot].lastRolled;
}

const char* overrideBandName(OverrideBand b) {
    switch (b) {
        case OverrideBand::Move: return "MOVES";
        case OverrideBand::Item: return "ITEMS";
        case OverrideBand::Lock: return "LOCK";
        case OverrideBand::Crew: return "CREW";
    }
    return "";
}

int Combat::overrideBandRows(OverrideBand b) const {
    switch (b) {
        case OverrideBand::Move: return overrideMoveCount();
        case OverrideBand::Item: return static_cast<int>(overrideItems_.size());
        case OverrideBand::Lock: return overrideLockCount();
        case OverrideBand::Crew: return overrideCrewRows();
    }
    return 0;
}

int Combat::overrideBandFirst(OverrideBand b) const {
    int first = 0;
    for (int i = 0; i < static_cast<int>(b); ++i)
        first += overrideBandRows(static_cast<OverrideBand>(i));
    return first;
}

int Combat::overrideBandCount() const {
    int n = 0;
    for (int b = 0; b < kOverrideBands; ++b)
        if (overrideBandRows(static_cast<OverrideBand>(b)) > 0) ++n;
    return n;
}

OverrideBand Combat::overrideBandAt(int i) const {
    for (int b = 0; b < kOverrideBands; ++b) {
        const OverrideBand band = static_cast<OverrideBand>(b);
        if (overrideBandRows(band) <= 0) continue;
        if (i-- == 0) return band;
    }
    return OverrideBand::Move;
}

OverrideBand Combat::overrideBandOf(int flatPick) const {
    int end = 0;
    for (int b = 0; b < kOverrideBands; ++b) {
        end += overrideBandRows(static_cast<OverrideBand>(b));
        if (flatPick < end) return static_cast<OverrideBand>(b);
    }
    return OverrideBand::Move;
}

void Combat::openOverride(std::vector<OverrideItem> items, CrewExploit crew,
                          SigilSet sigils) {
    if (overrideUsesLeft_ <= 0 || outcome_ != Outcome::Ongoing) return;
    overrideItems_ = std::move(items);
    crewExploit_ = crew;
    overrideOpen_ = true;
    overrideBandPick_ = 0;
    overrideSigils_ = sigils;
    buildOverrideOrder();
    // One band is not a choice, so skip the band list rather than spend a press on it.
    overrideAtBands_ = overrideBandCount() > 1;
    overridePick_ = overrideBandFirst(overrideBandAt(0));
    // The first row of a band can be one the pet cannot read, and landing the cursor on a
    // row B will refuse is the one state the picker must never open in.
    if (!overrideAtBands_) overridePick_ = firstLegibleIn(overrideBandAt(0));
}

// Build display -> real for the picker. Identity unless a scramble holds; otherwise a
// Fisher-Yates shuffle WITHIN each band, off the fight's own stream so a replayed seed
// replays the same picker (which is what lets a duel and a test agree).
void Combat::buildOverrideOrder() {
    const int n = overrideRowCount();
    for (int i = 0; i < kOverridePickerMaxRows; ++i) overrideOrder_[i] = static_cast<uint8_t>(i);
    if (!overrideScrambled() || n <= 1) return;
    overrideCipher_.build(overrideSigils_, rng());
    for (int b = 0; b < kOverrideBands; ++b) {
        const OverrideBand band = static_cast<OverrideBand>(b);
        const int first = overrideBandFirst(band), rows = overrideBandRows(band);
        if (first + rows > kOverridePickerMaxRows) continue;   // see the ceiling's comment
        for (int i = rows - 1; i > 0; --i) {
            const int j = static_cast<int>(rng() % static_cast<uint32_t>(i + 1));
            std::swap(overrideOrder_[first + i], overrideOrder_[first + j]);
        }
    }
}

int Combat::overrideRowCount() const {
    int n = 0;
    for (int b = 0; b < kOverrideBands; ++b) n += overrideBandRows(static_cast<OverrideBand>(b));
    return n;
}

int Combat::overrideRealRow(int displayRow) const {
    if (displayRow < 0 || displayRow >= kOverridePickerMaxRows) return displayRow;
    return overrideOrder_[displayRow];
}

int Combat::overrideDisplayRow(int realRow) const {
    for (int i = 0; i < kOverridePickerMaxRows; ++i)
        if (overrideOrder_[i] == realRow) return i;
    return realRow;
}

// The raw (unenciphered) label of a REAL flat row, from whichever band owns it.
const char* Combat::overrideRawLabel(int realRow) const {
    if (realRow < 0) return "";
    const OverrideBand band = overrideBandOf(realRow);
    const int row = realRow - overrideBandFirst(band);
    switch (band) {
        case OverrideBand::Move: {
            const MoveDef* m = row < overrideMoveCount() ? player_.moves[row] : nullptr;
            return m ? m->displayName : "";
        }
        case OverrideBand::Item: return overrideItems_[row].label;
        case OverrideBand::Lock: {
            const MoveDef* m = overrideLockMove(row);
            return m ? m->displayName : "-";
        }
        case OverrideBand::Crew: return crewExploit_.label ? crewExploit_.label : "";
    }
    return "";
}

const char* Combat::overrideRowLabel(int displayRow, char* buf, size_t n) const {
    const char* raw = overrideRawLabel(overrideRealRow(displayRow));
    if (!buf || n == 0) return raw;
    if (!overrideScrambled()) return raw;
    size_t i = 0;
    for (; raw[i] && i + 1 < n; ++i) buf[i] = overrideCipher_.apply(raw[i]);
    buf[i] = '\0';
    return buf;
}

bool Combat::overrideRowLegible(int displayRow) const {
    if (!overrideScrambled()) return true;
    const char* raw = overrideRawLabel(overrideRealRow(displayRow));
    for (const char* p = raw; *p; ++p) {
        const char c = asciiUpper(*p);
        if (c < 'A' || c > 'Z') continue;              // shared with the 'net, never hidden
        if (!(overrideSigils_ & (1u << (c - 'A')))) return false;
    }
    return true;
}

int Combat::overrideRowsHeld() const {
    if (!overrideScrambled()) return 0;
    int held = 0;
    const int n = overrideRowCount();
    for (int i = 0; i < n; ++i) if (!overrideRowLegible(i)) ++held;
    return held;
}

// The REAL row behind the first display row of a band the pet can read, or behind its top
// row when it can read none of them: the cursor has to sit somewhere, and a picker that
// opened on nothing would look like a bug. B still refuses it.
int Combat::firstLegibleIn(OverrideBand band) const {
    const int first = overrideBandFirst(band), rows = overrideBandRows(band);
    for (int i = 0; i < rows; ++i)
        if (overrideRowLegible(first + i)) return overrideRealRow(first + i);
    return overrideRealRow(first);
}

void Combat::cycleOverride() {
    if (!overrideOpen_) return;
    if (overrideAtBands_) {
        const int n = overrideBandCount();
        if (n <= 0) return;
        overrideBandPick_ = (overrideBandPick_ + 1) % n;
        // The flat cursor follows the highlighted band, so a commit target is defined at
        // both levels and descending never has to invent one.
        overridePick_ = overrideBandFirst(overrideBandAt(overrideBandPick_));
        return;
    }
    // Inside a band the walk wraps within it; the band level moves between bands. The
    // step is taken in DISPLAY order, which is the order the operator can see: under a
    // scramble that is not the flat order, and a cursor that walked the flat one would
    // appear to jump about at random.
    const OverrideBand band = overrideBandOf(overridePick_);
    const int first = overrideBandFirst(band);
    const int rows = overrideBandRows(band);
    if (rows <= 0) return;
    int at = overrideDisplayRow(overridePick_);
    // ...and it steps OVER rows the pet cannot read. A scramble that merely greyed them
    // would still let the cursor rest on one, which is a press that does nothing; at zero
    // sigils every row is illegible and the walk falls through to leaving the cursor put,
    // which is the lockout doing exactly what it says.
    for (int i = 0; i < rows; ++i) {
        at = first + (at - first + 1) % rows;
        if (overrideRowLegible(at)) break;
    }
    overridePick_ = overrideRealRow(at);
}

bool Combat::enterOverrideBand() {
    if (!overrideOpen_ || !overrideAtBands_) return false;
    overrideAtBands_ = false;
    overridePick_ = firstLegibleIn(overrideBandAt(overrideBandPick_));
    return true;
}

bool Combat::leaveOverrideBand() {
    if (!overrideOpen_ || overrideAtBands_ || overrideBandCount() <= 1) return false;
    const OverrideBand band = overrideBandOf(overridePick_);
    overrideAtBands_ = true;
    overrideBandPick_ = 0;
    for (int i = 0; i < overrideBandCount(); ++i)
        if (overrideBandAt(i) == band) { overrideBandPick_ = i; break; }
    return true;
}

void Combat::applyCrewExploit() { armCrewExploit(player_, crewExploit_, Side::Player); }

void Combat::armCrewExploit(Combatant& self, const CrewExploit& x, Side side) {
    // Each kind meters itself out of the shared CrewExploitState counters; re-arming
    // the same kind stacks. Adding an ability is a case here plus its crewExploitTag().
    // A fighter carries one Exploit, so `kind` is only ever set to what it already is.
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
            // Snap the three live stat LEANS back to the walk-in values, in both
            // directions (a drained stat is restored, a buffed one is reduced), then
            // statsFloored holds them there. The earned line-stack tracks (Lockout
            // Power, Cipher Defense) are progress, not leans, and nothing erodes them;
            // maxHealth already drunk from by a steal is not given back either.
            self.powerMultPct = self.basePowerMultPct;
            self.speed = self.baseSpeed;
            self.defense = self.baseDefense;
            break;
        case CrewExploitKind::MirrorEnemyBuffs:
            break;      // sticky: being armed IS the effect (applyEffect's mitmCopy)
        case CrewExploitKind::None:
            return;
    }
    // "<TAG> xN" popup: bare "<TAG>" for a sticky kind. dmg=0 keeps the red damage number
    // hidden; the readout rides in the move-name slot. `side` puts it over the right
    // fighter, so an opponent's Exploit announces itself on its own row.
    crewExploitLabel(itemPopup_, sizeof(itemPopup_), x.kind, x.magnitude);
    setLast(itemPopup_, 0, side, TurnKind::Plain);
}

bool Combat::commitOverride() {
    // Inert at the band level: nothing there is a row to spend a use on, and B's
    // meaning at that level is enterOverrideBand.
    if (!overrideOpen_ || overrideAtBands_) return false;
    // A row the pet cannot READ is a row it cannot pick. The cursor already steps over
    // these, so this is the case where every row in the band is held and the cursor had
    // nowhere legible to land. B does nothing and the use is not spent, which is the
    // scramble's floor: at zero sigils the override is simply gone while it holds.
    if (!overrideRowLegible(overrideDisplayRow(overridePick_))) return false;
    const OverrideBand band = overrideBandOf(overridePick_);
    const int row = overridePick_ - overrideBandFirst(band);
    switch (band) {
        case OverrideBand::Move:
            forcedMoveIdx_ = row;         // forces the player's next move
            break;
        case OverrideBand::Item: {
            // Patch transient Health here (combat state); the Game consumes the stack +
            // applies the item's own effect off takeCommittedItem().
            const OverrideItem& it = overrideItems_[row];
            player_.heal(it.heal);
            committedItemId_ = it.id;
            // "PATCH +N" popup. dmg=0 keeps the red damage number hidden. lastMoveName_
            // borrows this member buffer, which is why it lives on the Combat object.
            std::snprintf(itemPopup_, sizeof(itemPopup_), "PATCH +%d", it.heal);
            setLast(itemPopup_, 0, Side::Player, TurnKind::Plain);
            break;
        }
        case OverrideBand::Lock: {
            // The slot stops drawing and keeps what it last rolled. Replacing the row in
            // `moves` rather than flagging it makes the slot ordinary, so every reader sees
            // the committed move with nothing new taught to it. The chain step is not
            // committed: a substituted move hands nothing on, and resolving one would need
            // the registry.
            const int slot = overrideLockSlot(row);
            if (slot >= 0 && slot < static_cast<int>(player_.moves.size())) {
                player_.moves[slot] = player_.wildPools[slot].lastRolled;
                player_.wildPools[slot] = WildPool{};   // drawing stops; nothing left to offer
                player_.chainFollow[slot] = nullptr;
            }
            break;
        }
        case OverrideBand::Crew:
            applyCrewExploit();
            break;
    }
    if (overrideUsesLeft_ > 0) --overrideUsesLeft_;   // spent (a pip greys out)
    overrideOpen_ = false;
    return true;
}

void Combat::cancelOverride() { overrideOpen_ = false; }   // no spend

const char* Combat::takeCommittedItem() {
    const char* id = committedItemId_;
    committedItemId_ = nullptr;
    return id;
}

void Combat::flee() {
    if (outcome_ != Outcome::Ongoing) return;
    if (stakes_ == Stakes::Safe) {                  // Sim-Battle C = quit, always
        outcome_ = Outcome::Fled;
        return;
    }
    // Wild: an escape roll; a fail gives the enemy a free turn (retreat isn't free).
    if (static_cast<int>(rng() % 100) < kFleeChancePct) {
        outcome_ = Outcome::Fled;
    } else {
        takeTurn(Side::Enemy);
    }
}

void Combatant::restoreFromBackup() {
    if (!itemShield) return;
    itemShield = false;
    // Half of max, ADDED to where the pet ended up rather than restored TO a fixed level.
    // A pet buried deeper stays down, and the drive is spent either way, which is the
    // difference the two BackupUse states record.
    health += maxHealth / 2;
    backupUse = health > 0 ? BackupUse::Restored : BackupUse::Overwhelmed;
}

int attackPowerRank(const std::vector<const MoveDef*>& moves, int moveIdx) {
    if (moveIdx < 0 || moveIdx >= kMaxMoveSlots ||
        moveIdx >= static_cast<int>(moves.size()))
        return 0;
    if (moves[moveIdx]->kind != MoveDef::Kind::Attack) return 0;
    // Collect the DISTINCT Attack powers, sort ascending, and report where this move's
    // power lands. Ties share a rank, so a kit with one attack tier is rank 1 throughout.
    int distinctPowers[kMaxMoveSlots];
    int distinctCount = 0;
    for (const MoveDef* cm : moves) {
        if (cm->kind != MoveDef::Kind::Attack) continue;
        bool seen = false;
        for (int k = 0; k < distinctCount; ++k)
            if (distinctPowers[k] == cm->power) { seen = true; break; }
        if (!seen && distinctCount < kMaxMoveSlots) distinctPowers[distinctCount++] = cm->power;
    }
    for (int a = 1; a < distinctCount; ++a) {          // small insertion sort, ascending
        const int key = distinctPowers[a];
        int b = a - 1;
        while (b >= 0 && distinctPowers[b] > key) { distinctPowers[b + 1] = distinctPowers[b]; --b; }
        distinctPowers[b + 1] = key;
    }
    for (int k = 0; k < distinctCount; ++k)
        if (distinctPowers[k] == moves[moveIdx]->power) return k + 1;
    return 0;
}

// --- Worm replication, the pure half (see combat.h for what each one is for) --------

int wormReplicaCount(const Combatant& c, ReplicaRole role) {
    const bool defenders = role == ReplicaRole::Defender;
    int n = 0;
    for (int i = 0; i < c.wormReplicaCount; ++i)
        if (c.wormReplicas[i].defender == defenders) ++n;
    return n;
}

// Replication Bus (mod): what one copy's banked figure is multiplied by. Applied at SPAWN,
// so a bus equipped mid-run never pumps copies already standing.
static int replicaWorthMult(const Combatant& parent) {
    return 100 + parent.mods.mag(ModEffect::ReplicaWorthPct);
}

int wormAttackerDamage(const Combatant& parent, int movePower, int pct) {
    // A share of the move that made it, scaled by the parent's own attack lean and by the
    // defenders standing at this moment. Banked, exactly as a defender's Health is.
    const int mult = wormCrossMult(wormReplicaCount(parent, ReplicaRole::Defender));
    int dmg = movePower * pct / 100 * parent.powerMultPct / 100 * mult;
    dmg = dmg * replicaWorthMult(parent) / 100;
    return dmg < 1 ? 1 : dmg;
}

int wormReplicaDamage(const Combatant& c) {
    int total = 0;
    for (int i = 0; i < c.wormReplicaCount; ++i)
        if (!c.wormReplicas[i].defender) total += c.wormReplicas[i].attack;
    return total;
}

int wormDefenderHealth(const Combatant& parent, int pct) {
    const int mult = wormCrossMult(wormReplicaCount(parent, ReplicaRole::Attacker));
    const int hp = parent.maxHealth * pct / 100 * mult * replicaWorthMult(parent) / 100;
    return hp < 1 ? 1 : hp;   // a defender that spawns with no Health is not a body
}

std::vector<int> wormTargetWeights(const Combatant& c) {
    std::vector<int> w;
    w.reserve(1 + c.wormReplicaCount);
    w.push_back(kWormTargetWeightParent);
    for (int i = 0; i < c.wormReplicaCount; ++i)
        w.push_back(c.wormReplicas[i].defender ? kWormTargetWeightDefender
                                               : kWormTargetWeightAttacker);
    return w;
}

int wormTargetPick(const Combatant& c, uint32_t roll) {
    const std::vector<int> w = wormTargetWeights(c);
    int total = 0;
    for (int x : w) total += x;
    if (total <= 0) return -1;
    int cursor = static_cast<int>(roll % static_cast<uint32_t>(total));
    for (int i = 0; i < static_cast<int>(w.size()); ++i) {
        cursor -= w[i];
        if (cursor < 0) return i - 1;   // index 0 is the parent, so shift down by one
    }
    return -1;
}

int healthBody(const Combatant& c) {
    return c.bodyHealth > 0 ? c.bodyHealth : c.maxHealth;
}

void applySpeedRivalry(Combatant& a, Combatant& b) {
    // Both sides asked, and each judged against the OTHER'S un-adjusted point count: the
    // rung measures investment, so the two answers cannot depend on which side is handled
    // first. Adding a bonus on top of what applyLevelStatPoints already banked, rather
    // than deferring the whole contribution, keeps a Combatant built alone (a Sim dummy,
    // an arena scout sheet) carrying its real speed and makes this exactly a no-op for
    // everyone else.
    const int aBonus = levelSpeedUnderdogBonus(a.speedPoints, b.speedPoints);
    const int bBonus = levelSpeedUnderdogBonus(b.speedPoints, a.speedPoints);
    a.speed += static_cast<float>(aBonus);
    b.speed += static_cast<float>(bBonus);
}

float effectiveSpeed(const Combatant& c) {
    if (c.adrenalinePerStep <= 0 || c.maxHealth <= 0) return c.speed;
    // Health is left unclamped between a hit and checkOutcome's floor, so a fighter buried
    // past 0 would otherwise read as more than 100% missing and be handed initiative it
    // will never spend. Clamped here rather than there: that floor is deliberately late
    // (the Backup Drive weighs the hole before it is erased).
    const int health = c.health > 0 ? c.health : 0;
    const int missingPct = (c.maxHealth - health) * 100 / c.maxHealth;
    const int steps = missingPct / kLevelSpeedAdrenalineStepPct;
    return c.speed + static_cast<float>(steps * c.adrenalinePerStep);
}

} // namespace mal
