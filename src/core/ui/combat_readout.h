// combat_readout.h: what a fight says about its two fighters, as DATA, so a gate can read a live
// state without parsing pixels. core/ui/combat_screen.h draws it.
#pragma once

#include <cstdint>

#include "core/model/pet_model.h"   // Zone

namespace mal {

struct SpriteData;
struct Combatant;

Zone healthZone(const Combatant& c);

// The VS page: a row per thing the fight can be decided by, with each fighter's value. A grid,
// since almost everything here is one of each at most and two lists overran the box.
//
// A row appears when either side has it, and an empty value means not in play for that one (drawn
// as a dash). What MOVED a vital is a signed delta on the vital's own row.
//
// `kind` picks the glyph and tint, and `tag` says it in words for when those cannot be read.
enum class CombatVsKind : uint8_t {
    Health, Power, Defense, Speed, Stun, Dot, Shield, Guard, Ransom, Backup, Trap, Copy
};

struct CombatVsRow {
    CombatVsKind kind = CombatVsKind::Health;
    char tag[6] = {0};
    char local[12] = {0};
    char rival[12] = {0};
};
struct CombatVsGrid {
    // The vocabulary's size, and not a guess at how many are live at once.
    static constexpr int kCap = 12;
    CombatVsRow r[kCap];
    int n = 0;
    void push(CombatVsKind kind, const char* tag, const char* a, const char* b);
    bool has(const char* tag) const;
};

// In DECISION order, so what the box cuts is the least important. Only `local` shows the one-shot
// brace: a rival's is spent before the panel could be opened on it.
CombatVsGrid combatVsGrid(const Combatant& local, const Combatant& rival);

// What a fighter is UNDER, as glyphs beneath it, repeated and not numbered. The panel keeps what
// must be read as a value, such as a rot or a bill. Worm replicas are bodies on the shelf already
// (ui/worm_replicas.h).
struct CombatStatusStrip {
    static constexpr int kCap = 8;
    CombatVsKind k[kCap] = {};
    int n = 0;
};
// Shown for the side whose braces the operator is choosing.
enum class StripBrace : uint8_t { Hidden, Shown };
CombatStatusStrip combatStatusStrip(const Combatant& c, StripBrace brace);

// One font cell, so it sits in the panel's 11px row.
const SpriteData* combatVsGlyph(CombatVsKind kind);

// The four numbers a fight is decided by, EFFECTIVE: after every siphon, stack and clamp, so what
// the next exchange will use.
struct CombatVitals {
    int health = 0, maxHealth = 0;
    int power = 0;     // powerMultPct + stackPowerBonus, the SUM combat multiplies by
    int defense = 0;   // DEF rating + the Cipher stack; may be negative
    int speed = 0;     // rounded to whole ticks (a siphon steals fractions)
};
CombatVitals combatVitals(const Combatant& c);

} // namespace mal
