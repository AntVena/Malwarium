// darkweb_crawl/area.h: the measured numbers on kDarkWebCrawl (../endless_zone.h), the terminal
// zone, reached through THE SILK LODE's ZERO DAY SHRINE.
// What makes it more than a harder Dive is that its picker is scrambled for the whole fight, so the
// Cant is the entry ticket.
#pragma once

namespace mal {

// Added to the pet's level: parity on the first fight, as in the Dive.
extern const int kDarkWebEnemyLevelOffset;

// Bonus effective levels per floorLog2(depth + 1). No foothold: a pet that has cleared the whole
// ladder does not need a flat stretch.
extern const int kDarkWebDepthLevelPerLog2;

// The stat spread, a percentage of the pet's SURPLUS over kEndlessParLevel, and the linear term
// that ends a run. The Dive's own spread; what is harsher is having no foothold, and a linear term
// twice as fast.
//
// Measured as the Dive's table is (deepweb_dive/area.h), with the picker SCRAMBLED and no sigils:
//
//   run length from depth 0        5    10    20    40    60    80
//   Daemon lv45   even            81%   55%   22%    8%    4%    0%
//   Daemon lv60   even            82%   61%   31%   11%    3%    0%
//   Daemon lv60   all-Defence     12%    6%    1%    0%    0%    0%
//   Daemon lv60   Power-heavy     86%   66%   34%   16%    6%    3%
//
// WHAT THE CANT IS WORTH: the same lv60 even build with a READABLE picker runs 89% / 75% / 46% /
// 10%, about half again as deep, and Power-heavy goes from 34% to 66% at twenty.
extern const int kDarkWebBudgetPct;
extern const int kDarkWebDepthPointsPerN;

// One win's XP, as a percentage of kWildWinXpReward, with the level-difference curve on top as
// everywhere.
// Set so each zone moves the pet IT OPENS FOR at one rate, about half a level a run: the Dive's
// level 18 Script, and the Crawl's level 45 Daemon, whose next level costs thirteen times as much
// (kLevelXpGrowthPct) and whose runs reach a third as deep. At 100 the end of the map would pay
// LESS per run than the mid-game farm. For a maxed pet it is about 8x the Dive per fight and 3x per
// run.
// A ceiling too: higher, and the last zone levels a pet faster than the farm does.
extern const int kDarkWebXpPct;

// Percent per floorLog2(depth + 1), and its cap. Above the Dive's, since this zone takes the
// override away.
extern const int kDarkWebDepthBitsPctPerLog2;
extern const int kDarkWebDepthBitsMaxPct;

// A guardian comes on every this many Wi-Fi events that find no network, against
// kNetDiscoveryEmptyGuardianStrikes elsewhere: its speakers gather here. A sigil still costs a
// shake.
extern const int kDarkWebGuardianEvery;

// The chance a win drops the zone's own gear. Above kDeepWebGearDropPct because a crawl is about a
// third as long.
extern const int kDarkWebGearDropPct;

}  // namespace mal
