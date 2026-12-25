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

// Record `m` as cast and pay for it, if it is new to `c` and `c` plays this game at all.
// Returns true when it actually paid, which the combat screen's popup reads.
//
// The payout MUTATES the fighter's live stats rather than being derived on read: begin()
// captures basePowerMultPct/baseSpeed/baseDefense and the stat panel draws
// live-against-base, so moving the real field is what makes an absorbed stack visible.
// max-Health could not be derived in any case: a pool being chipped cannot be restated.
bool polymorphAbsorb(Combatant& c, const MoveDef* m);

// Pay `points` stat points' worth in `kind`'s currency: Attack buys Power and Speed,
// Defend buys Defense, brace magnitude and max-Health. The one place Polymorph and its
// amplifier spend, so a mod that adds to the passive cannot drift from what the passive
// itself pays.
void polymorphPay(Combatant& c, MoveKind kind, int points);

// Which distinct EFFECT KINDS `m` carries, as a bitmask: one bit per rider a row can
// declare, so two plain-damage moves share a mask of 0 while one loaded row sets several
// bits. The axis Mutation Engine pays on, deliberately not the one Polymorph counts: a kit
// of plain swings feeds the passive and feeds the mod nothing. Derived from fields a row
// already declares, so no table has to be kept in step with the roster. The steal track
// spends a bit per STAT, a Speed siphon and a max-Health siphon being different things.
uint32_t moveEffectMask(const MoveDef& m);

// How many effect kinds a moveEffectMask names.
int effectKindCount(uint32_t mask);

} // namespace mal
