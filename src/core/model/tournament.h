// tournament.h: ROCK THE DOCK, the pure half: a seed in, a bracket out.
//
// A run is one 32-bit SEED and a survivor bitmask. Every entrant is DERIVED from (seed, slot), so a
// bracket costs four bytes to persist and reloads the same after a reboot.
//
// The matches the operator never watches are fought by the real engine headlessly
// (tourneyResolveMatch), so the bracket they climb was won by the fighters in it.
#pragma once

#include <cstdint>

#include "core/content/content_tournament.h"
#include "core/model/combat.h"
#include "core/net/pvp_link.h"   // PvpFighter: the fighter RECIPE both this and a duel build from

namespace mal {

class ContentRegistry;

// What the bracket list shows without the registry. Off the same stream as the full fighter, so the
// two agree.
struct TourneyCard {
    const char* handle = "";
    int level = 0;
};

// `spec` is the DUEL's recipe, so an arena opponent and a real operator's pet are built by the same
// code (makePvpCombatant).
struct TourneyFighter {
    PvpFighter spec;
    CrewExploit exploit;   // fired on its own, when `cue` says
    ExploitCue cue;
};

// --- Deriving the bracket ----------------------------------------------------

int tourneyPlayerSlot(uint32_t seed);

// The kWeightClasses row a bracket is held in. Read off the seed, like everything else about it, so
// a pet that levels between bouts is still in the bracket it entered.
int tourneyClass(uint32_t seed);
// The seed nearest `seed` whose bracket is of class `cls`.
uint32_t tourneySeedFor(uint32_t seed, int cls);

// Cheap: the bracket screen walks this every repaint.
TourneyCard tourneyCard(uint32_t seed, int slot);

// Allocates, so build one when a match needs it and not per frame.
TourneyFighter tourneyEntrant(const ContentRegistry& reg, uint32_t seed, int slot);

// The shared duel build plus the Exploit it fires itself, for the operator's live opponent and a
// headless match alike.
Combatant makeTourneyCombatant(const ContentRegistry& reg, const TourneyFighter& f);

// --- Resolving matches -------------------------------------------------------

// Whether `a` won, with nobody at the buttons and each side firing its own Exploit. It always ends:
// kCombatTurnCap calls a stalemate on Health. A dead tie goes to `a`, since the bracket owes the
// operator an opponent.
bool tourneyResolveMatch(const ContentRegistry& reg, const TourneyFighter& a,
                         const TourneyFighter& b, uint32_t seed);

// --- The bracket tree ---
// Round r pairs the survivors within each block of 2^(r+1) slots, with one alive in each half, so a
// block names a match and no pairing is stored.

inline int tourneyBlockSize(int round) { return 1 << (round + 1); }

// The first slot of the block `slot` is in.
inline int tourneyBlockStart(int slot, int round) {
    const int n = tourneyBlockSize(round);
    return (slot / n) * n;
}

// -1 when its block holds no other survivor.
int tourneyOpponentSlot(uint8_t alive, int slot, int round);

uint32_t tourneyMatchSeed(uint32_t seed, int round, int blockStart);

// Fights every match of `round` but the operator's own and clears each loser's bit. Called as a
// round opens, so the list shows who is still standing.
void tourneyResolveRound(const ContentRegistry& reg, uint32_t seed, int round,
                         int playerSlot, uint8_t& alive);

int tourneyAliveCount(uint8_t alive);

}  // namespace mal
