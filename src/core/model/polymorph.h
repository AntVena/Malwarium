// polymorph.h: Metamorphic's absorb game: which moves and effect kinds a fighter has cast
// this fight, and what a new one pays.
#pragma once

#include <cstdint>

#include "core/content/defs.h"

namespace mal {

struct Combatant;

// Has `c` already cast `m` this fight? The whole of what the passive asks, and the reason
// `absorbed` is a list rather than a counter.
bool polymorphHasAbsorbed(const Combatant& c, const MoveDef* m);

// Record `m` as cast and pay for it, if it is new to `c` and `c` plays this game at all. True when
// it paid, which the combat screen's popup reads.
//
// It moves the live stats, and the stat panel draws those against what the fight started with,
// which is what makes an absorbed stack visible.
bool polymorphAbsorb(Combatant& c, const MoveDef* m);

// Pass for the line `m` came from, whose flags are `line`, and put one more on the shared pips. The
// count a pet had as something else comes with it: Trust, clones, Backdoor marks, or turns off the
// next ransom. What the old disguise had built goes.
void wearLine(Combatant& c, LinePassives line, const MoveDef& m);

// The odds of `m` coming out as Chimera Splice, 0 for a move it has yet to try.
int chimeraPct(const Combatant& c, const MoveDef& m);

// Pay `points` stat points' worth in `kind`'s currency: Attack buys Power and Speed,
// Defend buys Defense, brace magnitude and max-Health. The one place Polymorph and its
// amplifier spend, so a mod that adds to the passive cannot drift from what the passive
// itself pays.
void polymorphPay(Combatant& c, MoveKind kind, int points);

// Which EFFECT KINDS `m` carries, a bit per rider a row can declare, off the fields it already has.
// What Mutation Engine pays on, and not what Polymorph counts: a kit of plain swings feeds the
// passive and nothing of the mod. The steal track spends a bit per STAT.
uint32_t moveEffectMask(const MoveDef& m);

// How many effect kinds a moveEffectMask names.
int effectKindCount(uint32_t mask);

} // namespace mal
