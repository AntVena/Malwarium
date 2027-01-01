#include "core/model/polymorph.h"

#include <algorithm>

#include "core/content/content_passives.h"
#include "core/model/combatant.h"
#include "core/model/level_curves.h"
#include "core/model/worm_replicas.h"
#include "tunables.h"

namespace mal {

bool polymorphHasAbsorbed(const Combatant& c, const MoveDef* m) {
    for (int i = 0; i < c.absorbedCount; ++i)
        if (c.absorbed[i] == m) return true;
    return false;
}

namespace {

// What a move can teach Chimera Splice, and what each lesson is worth. Two moves that teach the same
// thing teach it once. Traps, clones, the bubble and the ransom belong to the disguise.
struct Trait {
    int MoveDef::*field;
    int worth;
    int MoveDef::*with = nullptr;   // the rider's other half
    int withWorth = 0;
};
constexpr Trait kTraits[] = {
    {&MoveDef::armorPiercePct, 25},
    {&MoveDef::lockTurns, 1},
    {&MoveDef::scrambleTurns, 1},
    {&MoveDef::dotDamage, 4, &MoveDef::dotTurns, 3},
    {&MoveDef::stealPowerPct, 5},
    {&MoveDef::stealDefensePct, 5},
    {&MoveDef::stealMaxHpPct, 4},
    {&MoveDef::stripDefense, 8},
    {&MoveDef::stackPowerPct, 6, &MoveDef::stackPowerCap, 36},
    {&MoveDef::hardenCap, 60, &MoveDef::hardenOnHit, 6},
    {&MoveDef::tearDownPct, 20},
    {&MoveDef::speedRefundPct, 25},
};
constexpr int kChimeraGuard = 8;

void learnTrait(Combatant& c, const MoveDef& m) {
    if (!c.chimera.id) return;
    c.chimera.power += kChimeraPowerPerMove;
    if (m.kind == MoveKind::Defend) c.chimera.guardOnHit = kChimeraGuard;
    for (const Trait& t : kTraits) {
        if (m.*t.field <= 0) continue;
        c.chimera.*t.field = t.worth;
        if (t.with) c.chimera.*t.with = t.withWorth;
    }
}

// Only the disguise it has on ever holds any.
int sharedPips(const Combatant& c) {
    return std::min(kDisguisePips,
                    c.trust + c.wormReplicaCount + c.backdoorMarks + c.ransomPips);
}

// A ransom it is already holding still comes due.
void dropDisguise(Combatant& c) {
    c.linePassives &= static_cast<LinePassives>(~c.disguise);
    c.trust = c.shieldHp = c.bubbleBackIn = 0;
    c.conCovered = c.conDoubled = false;
    for (WormReplica& r : c.wormReplicas) r = WormReplica{};
    c.wormReplicaCount = 0;
    c.backdoorMarks = 0;
    c.ransomPips = 0;
    c.ransomArmed = false;
    if (c.ransomPool == 0) c.ransomStretched = false;
}

}  // namespace

void wearLine(Combatant& c, LinePassives line, const MoveDef& m) {
    const int pips = std::min(kDisguisePips, sharedPips(c) + 1);
    if (c.disguise != line) {
        dropDisguise(c);
        c.disguise = line;
        c.linePassives |= line;
    }
    // From behind a bubble the cast raises its own Trust as it lands (Combat::setTheHook).
    if (hasLinePassive(line, LinePassive::Lure) && c.shieldHp <= 0) c.trust = pips;
    if (hasLinePassive(line, LinePassive::Backdoor)) c.backdoorMarks = pips;
    if (hasLinePassive(line, LinePassive::RansomNote)) c.ransomPips = pips;
    if (hasLinePassive(line, LinePassive::Replication)) {
        // The cast leaves the last of them itself (Combat::spawnFrom).
        while (c.wormReplicaCount < pips - m.replicaSpawn) spawnReplica(c, m);
    }
}

int chimeraPct(const Combatant& c, const MoveDef& m) {
    if (!c.polymorphic || !c.chimera.id || m.line || !polymorphHasAbsorbed(c, &m)) return 0;
    return std::min(100, kChimeraPctPerMove * c.absorbedCount);
}

bool polymorphAbsorb(Combatant& c, const MoveDef* m) {
    if (!c.polymorphic || !m) return false;
    if (c.absorbedCount >= kPolymorphAbsorbCap) return false;   // technical bound only
    if (polymorphHasAbsorbed(c, m)) return false;               // a repeat pays nothing
    c.absorbed[c.absorbedCount++] = m;
    polymorphPay(c, m->kind, 1);
    learnTrait(c, *m);
    return true;
}

void polymorphPay(Combatant& c, MoveKind kind, int points) {
    // A stat point's worth each, and magnitudes only: the investment ladder is bought with points
    // a pet earned and carries between fights, which nothing it eats in one can climb.
    if (kind == MoveKind::Attack) {
        c.powerMultPct += kLevelPowerPctPerPoint * points;
        c.speed += static_cast<float>(kLevelSpeedPerPoint * points) * kPolymorphSpeedPct / 100;
    } else {
        c.defense += kLevelDefensePerPoint * points;
        const int body = healthBody(c);
        int gain = body * kLevelHealthPctPerPoint * points / 100;
        c.defenseMultPct += kLevelDefenseBracePctPerPoint * points;
        // What the brace ceiling refuses becomes Health, as in levelling (capOverflowHealth).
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
    set(m.dotDamage > 0);
    set(m.stealPowerPct > 0);
    set(m.stealDefensePct > 0);
    set(m.stealMaxHpPct > 0);
    set(m.trustGain > 0);
    set(m.doublesCon);
    set(m.bubbleMendPct > 0);
    set(m.bubbleSooner > 0);
    set(m.bubbleDot > 0);
    set(m.ransomRaisePct > 0);
    set(m.stretchesRansom);
    set(m.trapArm > 0);
    set(m.sleeps);
    set(m.replicaSpawn > 0);
    set(m.replicaClogPct > 0);
    set(m.powerPerCopy > 0);
    set(m.dotPerCopy > 0);
    set(m.copyMendPct > 0);
    set(m.copiesGuard);
    set(m.stackPowerPct > 0);
    set(m.hardenCap > 0);
    set(m.chainNextId != nullptr);
    set(m.speedRefundPct > 0);
    set(m.tearDownPct > 0);
    set(m.replays);
    set(m.stripDefense > 0);
    return mask;
}

int effectKindCount(uint32_t mask) {
    int n = 0;
    for (; mask; mask &= mask - 1) ++n;   // popcount, no <bit> needed
    return n;
}

} // namespace mal
