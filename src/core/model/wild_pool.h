// wild_pool.h: what a wildcard slot can turn into, and which of it this turn's roll picks.
#pragma once

#include <cstdint>
#include <vector>

#include "core/content/defs.h"

namespace mal {

// One wildcard slot's draw pool (MoveDef::drawLineA/B), resolved when the Combatant is built, so
// the turn engine needs no registry.
//
// `rows` holds three bands, generic, line A's, then line B's, cut by the two indices below. The
// roll picks a band by weight, then a row in it (content_passives.h). Each line's passive flags
// ride along, so a cast can GRANT them. An unknown line has no rows, and its weight falls back to
// generic.
struct WildPool {
    std::vector<const MoveDef*> rows;
    int genericEnd = 0;              // rows[0, genericEnd):        the shared roster
    int lineAEnd = 0;                // rows[genericEnd, lineAEnd): line A's track
                                      // rows[lineAEnd, size):       line B's track
    // How many of the generic rows are in play this fight, brought to the front by dealGeneric. 0,
    // before the bell, is all of them.
    int hand = 0;
    LinePassives passivesA = 0;
    LinePassives passivesB = 0;
    // What this slot rolled on its last turn: the move the picker's LOCK band offers.
    // Null until the slot has fired once: an operator locks something they SAW.
    const MoveDef* lastRolled = nullptr;
    bool empty() const { return rows.empty(); }
};

// Bring one more generic row into the hand, off the caller's rng draw. Pools of one kind hold the
// same generic rows, so the same draws deal them the same hand.
void dealGeneric(WildPool& pool, uint32_t roll);

// Which row a wildcard slot casts this turn: `roll` is the caller's own rng draw, taken
// once, and the bands are weighted by content_passives.h's kWildSource*Pct. Returns nullptr
// for an empty pool, which the caller reads as "cast the wildcard row itself". Pure, so
// both devices of a duel drawing the same number land on the same row.
const MoveDef* wildPick(const WildPool& pool, uint32_t roll);

// The passives a cast of `m` grants, given the pool of the slot that cast it: the flags of
// whichever of the two lines `m` belongs to, or none.
LinePassives wildBorrowedPassives(const WildPool& pool, const MoveDef* m);

} // namespace mal
