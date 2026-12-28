// deepweb_dive/area.h: the measured numbers on kDeepWebDive (../endless_zone.h). The mid-game farm,
// opened by REACHING Net-Sea Crossing; the DARKWEB CRAWL is the terminal zone.
#pragma once


namespace mal {

// Added to the pet's level. At 0 a win at depth 0 pays full base XP.
extern const int kDeepWebEnemyLevelOffset;
// Health a budget point buys. The other three stats cost what the pet's own points do, so the enemy
// is a peer built the player's way.
extern const int kDeepWebHealthPerLevel;

// Bonus effective levels per floorLog2(depth + 1), counted from the end of kDeepWebRampFreeDepth.
// Logarithmic, so deep streaks flatten out.
extern const int kDeepWebDepthLevelPerLog2;

// Wins before EITHER depth term starts. An arriving pet is a Script with three move slots, and the
// log curve is steepest early.
extern const int kDeepWebRampFreeDepth;

// The enemy's stat spread, as a PERCENTAGE of the pet's SURPLUS over kEndlessParLevel. Not of its
// whole level: that crushed the arriving pet and bored the maxed one.
//
// Measured over the five lines, 60 seeds each (300 runs a cell, so read the shape), line kits only,
// no mods, the A+C Exploit spent on the pet's best attack. A RUN from depth 0, because one loss
// ends a dive:
//
//   run length from depth 0        5    10    20    40    60    80
//   Script lv18   even            92%   84%   31%    0%    0%    0%
//   Script lv30   even            85%   74%   26%    0%    0%    0%
//   Daemon lv45   even           100%  100%  100%   87%    5%    1%
//   Daemon lv60   even           100%  100%  100%   96%   10%    2%
//   Daemon lv60   all-Defence     59%   45%   30%   17%    3%    0%
//   Daemon lv60   Power-heavy    100%  100%  100%   94%   12%    3%
//
// Tuned to hold three things: an arriving pet clears its first ten more often than not and is
// finished well before 40; a maxed pet fails somewhere deep but REACHABLE; and past par, level does
// not matter, so the streak is the score.
extern const int kDeepWebBudgetPct;

// The Bits half: percent per floorLog2(depth + 1), up to the cap (endlessBitsPct,
// combat_rewards.h). XP needs none, since it already rises with the enemy's level.
extern const int kDeepWebDepthBitsPctPerLog2;
extern const int kDeepWebDepthBitsMaxPct;  // cap the bonus (endless-zone guard)

// The STAT half: one more point in the spread per this many depth past the foothold. LINEAR, and so
// the term that ends a run: the logarithmic one flattens into a fight a good build wins forever.
// Bigger is gentler.
extern const int kDeepWebDepthPointsPerN;

// The depth at which the boss pool opens (deepWebMoveIds, enemy_scaling.h). A boss is meant to be
// the first place its move is seen, and by here the player has met them all.
// Shallower rungs hand back what the ladder taught, and the deep ones lean on ARMOR PIERCE and DOT,
// which are the answer to a stacked wall.
extern const int kDeepWebBossMoveDepth;

// The ModDef::powerTier the dive's own mod pool is authored at. Stated and not derived, or a new
// area would re-rank it.
extern const int kDeepWebModTier;

// The chance a win drops the zone's own gear, found nowhere else. A long dive finds three or four,
// against the two a run can spend.
extern const int kDeepWebGearDropPct;

extern const char* const* const kDeepWebMoveRungs[];  // rung -> that rung's id list
extern const int kDeepWebMoveRungCounts[];            // ...and its length
extern const int kDeepWebMoveRungDepths[];            // ...and the depth it opens at
extern const int kDeepWebMoveRungTotal;               // how many rungs exist
extern const char* const kDeepWebMovesBoss[];         // the deep pool (see the gate above)
extern const int kDeepWebMovesBossCount;

}  // namespace mal
