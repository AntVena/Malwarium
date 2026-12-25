#include "core/ui/combat_readout.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

#include "core/model/combat.h"
#include "generated/assets.h"

namespace mal {

int healthPct(const Combatant& c) {
    if (c.maxHealth <= 0 || c.health <= 0) return 0;
    return std::max(1, c.health * 100 / c.maxHealth);
}

Zone healthZone(const Combatant& c) {
    const int pct = healthPct(c);
    if (pct <= 20) return Zone::Critical;
    if (pct <= 50) return Zone::Caution;
    return Zone::Ok;
}

CombatStatusStrip combatStatusStrip(const Combatant& c, StripBrace brace) {
    CombatStatusStrip s;
    auto add = [&](CombatVsKind k, int count) {
        for (int i = 0; i < count && s.n < CombatStatusStrip::kCap; ++i) s.k[s.n++] = k;
    };
    // Ordered by how much it changes the next exchange, because the strip is drawn into
    // a fighter's own width and a wide one runs out of room before a narrow one does.
    if (c.lockedTurnsLeft > 0) add(CombatVsKind::Stun, 1);
    if (c.dotTurnsLeft > 0) add(CombatVsKind::Dot, 1);
    if (c.shieldHp > 0) add(CombatVsKind::Shield, 1);
    if (brace == StripBrace::Shown && c.guard > 0) add(CombatVsKind::Guard, 1);
    if (c.ransomPool > 0) add(CombatVsKind::Ransom, 1);
    // The two countable ones. A trap pile and a carried drive are small numbers with a
    // hard ceiling, so repeating the glyph says the count without spending a digit.
    add(CombatVsKind::Trap, c.trojanTrapCount);
    if (c.itemShield) add(CombatVsKind::Backup, 1);
    return s;
}

const SpriteData* combatVsGlyph(CombatVsKind kind) {
    switch (kind) {
        case CombatVsKind::Health:  return &ASSET_ICON_FIGHT_HP;
        case CombatVsKind::Power:   return &ASSET_ICON_FIGHT_PWR;
        case CombatVsKind::Defense: return &ASSET_ICON_FIGHT_DEF;
        case CombatVsKind::Speed:   return &ASSET_ICON_FIGHT_SPD;
        case CombatVsKind::Stun:    return &ASSET_ICON_FIGHT_STUN;
        case CombatVsKind::Dot:     return &ASSET_ICON_FIGHT_DOT;
        case CombatVsKind::Shield:  return &ASSET_ICON_FIGHT_SHLD;
        case CombatVsKind::Guard:   return &ASSET_ICON_FIGHT_GRD;
        case CombatVsKind::Ransom:  return &ASSET_ICON_FIGHT_RNSM;
        case CombatVsKind::Backup:  return &ASSET_ICON_FIGHT_BKUP;
        case CombatVsKind::Trap:    return &ASSET_ICON_FIGHT_TRAP;
        case CombatVsKind::Copy:    return &ASSET_ICON_FIGHT_COPY;
    }
    return nullptr;
}

CombatVitals combatVitals(const Combatant& c) {
    CombatVitals v;
    v.health = c.health > 0 ? c.health : 0;
    v.maxHealth = c.maxHealth;
    // Attack power is the EFFECTIVE figure. Two different mechanics push on the same
    // number from different fields: a siphon shifts powerMultPct while a Lockout stack
    // accumulates in stackPowerBonus, and combat multiplies by the SUM (combat.cpp's
    // applyEffect). Reading only one of them makes a stacked pet look like it is purely
    // losing ground to a drain it is in fact out-earning.
    v.power = c.powerMultPct + c.stackPowerBonus;
    // The DEF rating the attack path mitigates with: the fighter's own plus the Cipher
    // track feeding it. Uncapped, and negative once armour rot has shredded it.
    v.defense = c.defense + c.stackDefenseBonus;
    // Speed is float (a Phishing siphon steals fractional amounts); round to the nearest
    // whole tick: a decimal point would break the tabular-digit convention every other
    // numeric on the device follows.
    v.speed = static_cast<int>(std::lround(c.speed));
    return v;
}

void CombatVsGrid::push(CombatVsKind kind, const char* tag, const char* a,
                        const char* b) {
    if (n >= kCap) return;
    r[n].kind = kind;
    std::snprintf(r[n].tag, sizeof(r[n].tag), "%s", tag);
    std::snprintf(r[n].local, sizeof(r[n].local), "%s", a ? a : "");
    std::snprintf(r[n].rival, sizeof(r[n].rival), "%s", b ? b : "");
    ++n;
}

bool CombatVsGrid::has(const char* tag) const {
    for (int i = 0; i < n; ++i)
        if (std::strcmp(r[i].tag, tag) == 0) return true;
    return false;
}

namespace {

// What one fighter shows in one row. Blank when the row says nothing about it.
struct VsText {
    char s[12] = {};
};
template <typename... Args>
VsText vsText(const char* fmt, Args... args) {
    VsText t;
    std::snprintf(t.s, sizeof(t.s), fmt, args...);
    return t;
}
// A figure with what is pushing on it: which way it is going beside where it has got to.
VsText vsWithDelta(int value, int delta) {
    return delta ? vsText("%d%+d", value, delta) : vsText("%d", value);
}

VsText healthCell(const Combatant& c) {
    const CombatVitals v = combatVitals(c);
    return vsText("%d/%d", v.health, v.maxHealth);
}
// Power's delta is everything pushing on it at once: a Phishing siphon moving powerMultPct
// and a Ransomware Lockout stack accumulating in stackPowerBonus, which combat multiplies by
// the SUM.
VsText powerCell(const Combatant& c) {
    return vsWithDelta(combatVitals(c).power,
                       (c.powerMultPct - c.basePowerMultPct) + c.stackPowerBonus);
}
VsText defenseCell(const Combatant& c) {
    return vsWithDelta(combatVitals(c).defense, c.stackDefenseBonus);
}
VsText speedCell(const Combatant& c) {
    return vsWithDelta(combatVitals(c).speed,
                       static_cast<int>(std::lround(c.speed - c.baseSpeed)));
}
// Frozen: how many turns are left in the lock. Free but still carrying resistance from one:
// the odds the NEXT stun sticks (stunLandPct). Which of the two a fighter needs is exactly
// which one it is showing: the number flips the moment the lock lifts, and a fighter that
// has shaken the whole pile off drops out of the row.
VsText stunCell(const Combatant& c) {
    if (c.lockedTurnsLeft > 0) return vsText("%d", c.lockedTurnsLeft);
    if (stunLandPct(c) < 100) return vsText("%d%%", stunLandPct(c));
    return {};
}
VsText dotCell(const Combatant& c) {
    return c.dotTurnsLeft > 0 ? vsText("%dx%d", c.dotPerTurn, c.dotTurnsLeft) : VsText{};
}
VsText shieldCell(const Combatant& c) {
    return c.shieldHp > 0 ? vsText("%d", c.shieldHp) : VsText{};
}
VsText guardCell(const Combatant& c) {
    return c.guard > 0 ? vsText("%d", c.guard) : VsText{};
}
// The ransom pool and the turns before it lands: the one affliction whose VALUE is the
// decision, since it is how much is about to arrive and when.
VsText ransomCell(const Combatant& c) {
    return c.ransomPool > 0 ? vsText("%d/%d", c.ransomPool, c.ransomTurnsLeft) : VsText{};
}

}  // namespace

CombatVsGrid combatVsGrid(const Combatant& local, const Combatant& rival) {
    CombatVsGrid g;
    // Both cells of a row come from one function, which is what stops one side from being
    // formatted (or forgotten) differently from the other. A row neither fighter has
    // anything to say in is not shown.
    const auto add = [&](CombatVsKind kind, const char* tag, const VsText& a, const VsText& b) {
        if (a.s[0] || b.s[0]) g.push(kind, tag, a.s, b.s);
    };
    const auto both = [&](CombatVsKind kind, const char* tag, VsText (*cell)(const Combatant&)) {
        add(kind, tag, cell(local), cell(rival));
    };

    // The four vitals, always. These are the fight.
    both(CombatVsKind::Health, "HP", healthCell);
    both(CombatVsKind::Power, "PWR", powerCell);
    both(CombatVsKind::Defense, "DEF", defenseCell);
    both(CombatVsKind::Speed, "SPD", speedCell);
    // What changes what you would do NEXT turn.
    both(CombatVsKind::Stun, "STUN", stunCell);
    both(CombatVsKind::Dot, "DOT", dotCell);
    both(CombatVsKind::Shield, "SHLD", shieldCell);
    // The brace is the local pet's alone: a rival's is spent before this could be read.
    add(CombatVsKind::Guard, "GRD", guardCell(local), {});
    both(CombatVsKind::Ransom, "RNSM", ransomCell);

    // A carried drive, a trap pile and the worm copies are NOT rows here. Each is a
    // presence or a small count, which the fighter's own status strip says by showing
    // (and repeating) its glyph, and the copies are bodies on the shelf already. A row
    // would be a second, worse copy of something the screen is not hiding.
    return g;
}

} // namespace mal
