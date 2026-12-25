#include "core/model/polymorph.h"

#include "core/model/combatant.h"
#include "core/model/level_curves.h"
#include "tunables.h"

namespace mal {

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
        // (tunables.h), and what it refuses becomes Health (capOverflowHealth, level_curves.h).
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

int effectKindCount(uint32_t mask) {
    int n = 0;
    for (; mask; mask &= mask - 1) ++n;   // popcount, no <bit> needed
    return n;
}

} // namespace mal
