// content_tournament.h (ROCK THE DOCK): the operator bracket held in The Pirate Bayou. The one
// place the pet fights PETWARE: a creature off the roster the player hatches from, with a real kit,
// mods, stat points and an Exploit. An arena for tactics and not progress, so nothing in it drops
// and only the title pays.
//
// The arena's CONTENT. core/model/tournament.h turns a seed into a fighter, and game_tourney.cpp
// runs it.
#pragma once

#include "core/content/content_crews.h"

namespace mal {

// --- The bracket's shape ---
// A fixed binary tree, so a run persists as a survivor BITMASK over these slots.
constexpr int kTourneySlots = 8;
constexpr int kTourneyRounds = 3;   // log2(kTourneySlots): quarter, semi, final
static_assert((1 << kTourneyRounds) == kTourneySlots,
              "the bracket is a binary tree: kTourneySlots must be 2^kTourneyRounds");

// --- What an entrant is rolled as ---
// UNIFORM over the band, and the bracket does the sorting: the first match is an average opponent,
// the second the better of two, the final the best of four.
constexpr int kTourneyMinLevel = 1;
constexpr int kTourneyMaxLevel = 60;

// The stage a rolled level fields: a Process under the first, a Script under the second, else a
// Daemon.
constexpr int kTourneyScriptLevel = 12;
constexpr int kTourneyDaemonLevel = 30;

constexpr int kExploitMidFightPct = 50;
constexpr int kExploitLastStandPct = 33;

// When an entrant fires its Exploit follows from what it is FOR: a ramp opens with it, one that
// changes the shape of the fight goes when either side is at half, and a save waits for its own
// last stand.
constexpr ExploitCue exploitCue(CrewExploitKind k) {
    switch (k) {
        case CrewExploitKind::PowerByDamageDealt:
        case CrewExploitKind::MirrorEnemyBuffs: return {};
        case CrewExploitKind::ResetStatsAndFloor:
        case CrewExploitKind::SpareFailover: return {kExploitMidFightPct, ExploitWatch::Either};
        default: return {kExploitLastStandPct};
    }
}

// --- The purse ---
// Paid only for the whole bracket, with one mod out of the area's pool. A bout pays nothing.
constexpr int kTourneyWinBits = 2048;
constexpr int kTourneyWinXp = 400;

// The kAreaList rung the arena is held on, The Pirate Bayou. Reaching it opens the arena, and its
// mod pool is what the prize mod is rolled from.
constexpr int kTourneyAreaIndex = 1;

// --- What the arena is called, and how it explains itself ---
extern const char* const kTourneyName;

// One section of the BRIEFING the bracket opens on the A+C chord: a heading and its prose, held to
// EffectText::kMaxProse (test_tourney_brief_fits_its_page). The only thing that tells an operator
// what the entrants, stakes and exit rules are.
struct TourneyBriefDef {
    const char* heading;
    const char* text;
};
extern const TourneyBriefDef kTourneyBrief[];
extern const int kTourneyBriefCount;

// --- The entrants' handles ---
// Nicknames, so they follow no creature or area standard. Each fits kHackerTagMax. Drawn WITHOUT
// replacement, so keep the pool well past kTourneySlots.
extern const char* const kTourneyHandles[];
extern const int kTourneyHandleCount;

// "" out of range.
const char* tourneyHandleName(int index);

}  // namespace mal
