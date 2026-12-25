// wild_pool.h: what a wildcard slot can turn into, and which of it this turn's roll picks.
#pragma once

#include <cstdint>
#include <vector>

#include "core/content/defs.h"

namespace mal {

// One wildcard slot's draw pool (MoveDef::drawLineA/B), resolved when the Combatant is
// built so the turn engine never needs a registry.
//
// Three bands in one vector: `rows` holds the generic entries first, then line A's, then
// line B's, cut by the two indices below. Two integers per slot instead of three
// allocations. The roll picks a band by weight, then an index inside it
// (content_passives.h). Each line's passive flags ride along from the same registry read,
// which is what lets a cast GRANT them without Combat looking a line id up. An unknown line
// contributes no rows and its weight falls back to generic.
struct WildPool {
    std::vector<const MoveDef*> rows;
    int genericEnd = 0;              // rows[0, genericEnd):        the shared roster
    int lineAEnd = 0;                // rows[genericEnd, lineAEnd): line A's track
                                      // rows[lineAEnd, size):       line B's track
    LinePassives passivesA = 0;
    LinePassives passivesB = 0;
    // What this slot rolled on its last turn: the move the picker's LOCK band offers.
    // Null until the slot has fired once: an operator locks something they SAW.
    const MoveDef* lastRolled = nullptr;
    bool empty() const { return rows.empty(); }
};

// Which row a wildcard slot casts this turn: `roll` is the caller's own rng draw, taken
// once, and the bands are weighted by content_passives.h's kWildSource*Pct. Returns nullptr
// for an empty pool, which the caller reads as "cast the wildcard row itself". Pure, so
// both devices of a duel drawing the same number land on the same row.
const MoveDef* wildPick(const WildPool& pool, uint32_t roll);

// The passives a cast of `m` grants, given the pool of the slot that cast it: line A's
// flags if `m` belongs to line A, line B's if it belongs to line B, and none otherwise.
// A string compare against two ids rather than a registry lookup, which is what keeps the
// grant on the cast path without Combat learning what a registry is.
LinePassives wildBorrowedPassives(const WildPool& pool, const MoveDef* m);

} // namespace mal
