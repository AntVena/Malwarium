// combat_readout.h: what a fight says about its two fighters, as DATA: their effective
// vitals, the head-to-head grid and the conditions each is under, with the glyph that names
// each one. Nothing here knows where on the screen it lands; core/ui/combat_screen.h draws it.
#pragma once

#include <cstdint>

#include "core/model/pet_model.h"   // Zone

namespace mal {

struct SpriteData;
struct Combatant;

// How much of its Health a fighter has left, 0..100. Only a fighter that is down reads 0.
int healthPct(const Combatant& c);

// A fighter's Health as a danger zone (vitality polarity): cool, then warn, then hot as it
// empties, the same language as a Critical vital.
Zone healthZone(const Combatant& c);

// The VS page, as DATA: one row per thing a fight can be decided by, carrying each
// fighter's value for it. Separate from the draw so a gate can assert that a live state
// reaches the operator rather than reading it back out of pixels.
//
// A GRID rather than two lists, because almost everything here is a quantity BOTH fighters
// can have and at most one of each: one shield, one rot, one stun, one ransom bill. As two
// lists the same facts cost one row each and overran the box in a loaded fight.
//
// A row appears only when at least one side has it, so an ordinary encounter is the four
// vitals. `local`/`rival` empty means "not in play for that fighter", which the draw
// renders as a dash so it never looks like a value the panel failed to report.
//
// What MOVED a vital is folded onto the vital's own row as a signed delta rather than
// getting a row: a siphon and a Lockout stack both push on Power, and what is needed is
// where Power stands and which way it is going. The effective figure carries the sum, the
// delta carries the movement.
//
// `kind` is the row as a VALUE: the draw turns it into a glyph and a tint (combatVsGlyph,
// theme.h's combatVsColor). `tag` is the same fact in words, the channel that survives
// when the other two cannot be read.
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
    // Every distinct row this grid can build. A fighter cannot hold more than a few of
    // them at once (the line-exclusive mechanics are mutually exclusive by construction),
    // but the cap is the vocabulary's size, not a guess at how many can be live.
    static constexpr int kCap = 12;
    CombatVsRow r[kCap];
    int n = 0;
    void push(CombatVsKind kind, const char* tag, const char* a, const char* b);
    bool has(const char* tag) const;
};

// Only `local` shows the one-shot defend brace: a rival's is spent before the panel could
// be opened on it. Rows come out in DECISION order (the four vitals, then what changes
// what you would do next turn, then what merely happened), so when the box runs out of
// room, the least important rows are cut.
CombatVsGrid combatVsGrid(const Combatant& local, const Combatant& rival);

// What a fighter is UNDER, as a strip of glyphs drawn beneath it, so a condition is
// visible in the fight itself and not only to someone who opened the panel. Countable
// things repeat their glyph rather than printing a number, the same dual-coding the Sealed
// Cache tiers use (assets/README.md).
//
// Which is why the panel does not carry them. What stays there is the things whose VALUE
// is the decision and cannot be counted at a glance: how much rot, for how many turns, how
// big a bill and when it lands. Worm replicas are absent because they are already drawn as
// BODIES on the shelf (ui/worm_replicas.h).
struct CombatStatusStrip {
    static constexpr int kCap = 8;
    CombatVsKind k[kCap] = {};
    int n = 0;
};
// Whether the strip names the one-shot defend brace: only the side whose braces the
// operator is choosing does.
enum class StripBrace : uint8_t { Hidden, Shown };
CombatStatusStrip combatStatusStrip(const Combatant& c, StripBrace brace);

// The 8x8 glyph that names a VS row: one FONT CELL, so it sits in a text row without
// changing the row height. The icon tiers in VISUAL_LANGUAGE.md 3.1 all stand taller than
// the panel's 11px row, so one drawn from them would cost the rows the grid exists to save.
const SpriteData* combatVsGlyph(CombatVsKind kind);

// The four numbers a fight is decided by, EFFECTIVE: after every siphon, stack and clamp
// the attack path applies, so they are what the next exchange will use. The same four a
// pet's levelling spends its points on (kLevelStatCount). Split out from the grid above,
// which FORMATS them, so anything reasoning about a fighter's real Power reads a number
// rather than parsing a string back out.
struct CombatVitals {
    int health = 0, maxHealth = 0;
    int power = 0;     // powerMultPct + stackPowerBonus, the SUM combat multiplies by
    int defense = 0;   // DEF rating + the Cipher stack; may be negative
    int speed = 0;     // rounded to whole ticks (a siphon steals fractions)
};
CombatVitals combatVitals(const Combatant& c);

} // namespace mal
