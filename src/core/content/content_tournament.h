// content_tournament.h (ROCK THE DOCK): the operator bracket held in The Pirate Bayou. The one
// place the pet fights PETWARE: a creature off the roster the player hatches from, with a real kit,
// mods, stat points and an Exploit. What it pays is for fighting pets and found nowhere else, so
// the arena is a road of its own and not a shortcut on EXPLORE's.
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
// The WEIGHT CLASS a bracket is held in, by the pet's level as it is drawn. Wide on purpose: a rival
// is somebody else's pet and not a match for yours. A class rules out only the hopeless pairing.
struct WeightClassDef {
    const char* name;
    int minLevel, maxLevel;
};
constexpr WeightClassDef kWeightClasses[] = {
    {"LIGHT", 1, 14},
    {"MIDDLE", 15, 34},
    {"HEAVY", 35, 60},
};
constexpr int kWeightClassCount =
    static_cast<int>(sizeof(kWeightClasses) / sizeof(kWeightClasses[0]));

// A pet past the last band fights in it.
constexpr int weightClassFor(int level) {
    int cls = 0;
    while (cls + 1 < kWeightClassCount && level > kWeightClasses[cls].maxLevel) ++cls;
    return cls;
}

// UNIFORM over the class, and the bracket does the sorting: the first match is an average opponent,
// the second the better of two, the final the best of four.
constexpr int kTourneyMinLevel = kWeightClasses[0].minLevel;
constexpr int kTourneyMaxLevel = kWeightClasses[kWeightClassCount - 1].maxLevel;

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
// The title pays Bits, XP and one mod out of the arena's own pool. Reaching the final teaches one of
// its moves, so a run that falls short of the title can still bring something home.
constexpr int kTourneyWinBits = 2048;
constexpr int kTourneyWinXp = 400;

// Found nowhere else: no area pool, cache or malbeast has one (arenaOnlyMod). A mod's rarity is its
// draw weight. Each asks something of a rival's KIT, which is what keeps them out of EXPLORE.
extern const char* const kTourneyModPool[];
extern const int kTourneyModCount;
extern const char* const kTourneyMovePool[];
extern const int kTourneyMoveCount;
bool arenaOnlyMod(const char* id);

// The kAreaList rung the arena is held on, The Pirate Bayou. Reaching it opens the arena, and its
// tier is the prize mods' own.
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
