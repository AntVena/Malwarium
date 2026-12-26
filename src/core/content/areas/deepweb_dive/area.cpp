#include "core/content/areas/deepweb_dive/area.h"

#include "core/content/areas/area_defs.h"

namespace mal {

const int kDeepWebEnemyLevelOffset = 0;
const int kDeepWebHealthPerLevel = 6;
const int kDeepWebDepthLevelPerLog2 = 2;
const int kDeepWebRampFreeDepth = 16;
const int kDeepWebBudgetPct = 100;
const int kDeepWebDepthBitsPctPerLog2 = 32;
const int kDeepWebDepthBitsMaxPct = 512;
const int kDeepWebDepthPointsPerN = 1;
const int kDeepWebBossMoveDepth = 256;
const int kDeepWebModTier = 5;
const int kDeepWebGearDropPct = 8;

// The dive's move rungs. Each is what an enemy may KNOW from that depth on, drawn from
// (not added to) the pool: the rung replaces the roster kit rather than extending it, so
// a deep enemy fights like the depth it was found at and not like a tier-3 wild carrying
// souvenirs.
//
// The shape of the ramp is a widening answer to defence. Rung 0 is the roster's own kit.
// Rung 1 adds the plain heavy hitters, which a wall still absorbs. Rung 2 introduces
// PIERCE, the first thing that cares about the wall's size. Rung 3 introduces DOT, which
// does not care at all. Past that it is all three at once, which is where a build that
// answered only one of them stops working.
//
// Rungs are indexed by an authored DEPTH THRESHOLD each, not by the log curve the zone's
// level and Bits ramps share. Measured, not assumed: on the log curve the stun-and-rot
// rung landed at depth 7, and a rung that takes the pet's turns away is worth far more
// than the handful of stat points depth 7 also buys. A good build went from winning most
// dives to winning almost none across a single step. What a rung does to a fight is not
// proportional to what a stat point does, so it gets its own pacing.
const char* const kDeepWebMovesR0[] = {"packet_storm", "fork_bomb"};
const char* const kDeepWebMovesR1[] = {"packet_storm", "fork_bomb", "buffer_overflow",
                                       "rootkit_strike"};
const char* const kDeepWebMovesR2[] = {"buffer_overflow", "rootkit_strike", "fork_bomb",
                                       "system_hang", "decoy_download"};
const char* const kDeepWebMovesR3[] = {"buffer_overflow", "rootkit_strike", "system_hang",
                                       "data_rot", "nag_screen"};
const char* const kDeepWebMovesR4[] = {"rootkit_strike", "data_rot", "nag_screen",
                                       "system_hang", "decoy_download"};
// From kDeepWebBossMoveDepth on: everything the ladder's bosses teach, which is where the
// dive stops being a harder version of the same fight. Pierce that ignores the wall
// outright, rot that never touched it, control, and the two wind-up nukes.
const char* const kDeepWebMovesBoss[] = {
    "crack_the_keys", "backdoor_knock", "wild_card",      "domain_flux",
    "mail_merge",     "runaway_fork",   "mail_storm",     "attachment_bait",
    "popup_storm",    "admin_reversal", "false_positive", "nuked_release",
};

const char* const* const kDeepWebMoveRungs[] = {
    kDeepWebMovesR0, kDeepWebMovesR1, kDeepWebMovesR2, kDeepWebMovesR3, kDeepWebMovesR4,
};
// The depth each rung opens at. Rung 0 from the first dive; the rest spaced so a run has
// room to settle into one answer before the next thing it doesn't answer shows up.
//
// What this pacing buys, measured at pet level 60 over 400 seeded fights a cell (five
// lines, 80 seeds each); per-fight win rate by build, which is the shape the zone is FOR:
//
//            depth      0    32    64   128   256   700  1200  2400
//   all-Defence        82%   43%   17%   15%   15%   15%   13%   14%
//   even spread       100%   99%   48%   17%   16%   14%   12%   11%
//   spread + boss kit 100%  100%   68%   18%    4%    0%    0%    0%
//
// Two things that had to be true: the turtle is the WORST of the three rather than the
// best, and the LOADOUT outweighs the stat spread, which is what the rung pacing below
// is justified by, since a rung is a thing to answer with a move.
//
// The floor the first two rows settle on is one line's passive and not the curve: a Worm
// replica eats a hit WHOLE (Combat's replication branch), so it is a count of hits and not
// a quantity of mitigation, and an arithmetic ramp cannot outgrow a count. The third row
// spends its slots on the boss kit instead of the line's own replication moves, which is
// why only it ends at zero. A RUN still ends everywhere: surviving 160 straight fights at
// those rates is zero to three digits in every column.
const int kDeepWebMoveRungDepths[] = {0, 12, 40, 100, 180};
const int kDeepWebMoveRungCounts[] = {
    arrLen(kDeepWebMovesR0), arrLen(kDeepWebMovesR1), arrLen(kDeepWebMovesR2),
    arrLen(kDeepWebMovesR3), arrLen(kDeepWebMovesR4),
};
const int kDeepWebMoveRungTotal = arrLen(kDeepWebMoveRungs);
const int kDeepWebMovesBossCount = arrLen(kDeepWebMovesBoss);

// The dive's own wild pair (area.h). Exit Node strips armor and Onion Layer is the
// deepest brace anywhere: the terminal zone's answer to "what is down here that is not
// down there", handed out by the most ordinary thing in it.
const char* const kDeepWebWildAttackMoveId = "exit_node";
const char* const kDeepWebWildDefendMoveId = "onion_layer";
const int kDeepWebWildDefendDepth = 12;

// The Dive's CHAPTERS (core/content/story.h), wire 25. Only the arrival can fire: an
// endless zone has no gauntlet to open or close. The Dive opens as the ladder reaches the
// Net-Sea, so it picks up the cable that chapter follows along the sea floor.
namespace {
const StoryPanelDef kDiveIntroPanels[] = {
    {"THE DROP",
     "Halfway across the Net-Sea, the cable you are following runs off a shelf in the sea "
     "floor and straight down, into water too deep for any buoy. Through the link you can "
     "follow it."},
    {"THE DEEP WEB",
     "Down there is the deep web: every page and file nobody links to any more, sunk out "
     "of sight. Nothing indexes it, so nothing down there has been cleaned up in years."},
    {"NO FLOOR",
     "The malbeasts grow older and stronger the further down you go, and the cable never "
     "reaches a floor. However deep your pet gets, there is always more of it below."},
};

// The dive's mod pool: earned from milestone wins in the endless zone, the
// defensive/build-around endgame Epics.
const char* const kModPool[] = {
    "deadman_switch", "raid_mirror",  "ecc_memory",       "load_balancer",
    // One hard-gated line build-around per line: the dive is where they all live, so
    // reaching it is what opens the deep end of every line at once.
    "phishing_rod",    "extortion_ledger", "ring_zero_shim", "replication_bus",
    "mutation_engine",
    "backup_uplink",
};

// What lives down here: the two the 'Pedia knows, and a pile of things nobody has indexed.
// Sea things only, since this is a dive. The arrivals are spaced inside the depths the
// run-length table (area.h) says a grown pet reaches, so the last of them is a deep dive and
// still one a pet can make. Every body costs what the tier-3 frame does (kWildBodyFrame*),
// so a new one changes what a fight is like more than how hard it is.
const char* const kWildIds[] = {"buffer_wyrm", "kernel_leviathan"};
const EndlessBody kBodies[] = {
    // noun, sheet, from depth, Health, speed, power%, DEF
    {"Drifter", "SPR_MALBEAST_STINGARRAY", 0, 64, 16, 100, 0},
    {"Ammonite", "SPR_MALBEAST_NULLTILUS", 0, 82, 12, 96, 14},
    {"Phantom", "SPR_MALBEAST_PHANTOM", 0, 88, 11, 104, 0},
    {"Lancer", "SPR_MALBEAST_LANCER", 3, 64, 15, 104, 0},
    {"Lurker", "SPR_MALBEAST_DANGLERFISH", 5, 76, 11, 112, 0},
    {"Prowler", "SPR_MALBEAST_PROWLER", 8, 76, 15, 96, 0},
    {"Serpent", "SPR_MALBEAST_MEMORAY", 12, 94, 12, 96, 0},
    {"Spineback", "SPR_MALBEAST_SPINEBACK", 16, 82, 10, 100, 21},
    {"Dreadclaw", "SPR_MALBEAST_CRONTACEAN", 20, 82, 10, 104, 14},
    {"Grasper", "SPR_MALBEAST_GRASPER", 25, 88, 12, 100, 0},
    {"Behemoth", "SPR_MALBEAST_COBOLACANTH", 30, 106, 10, 96, 0},
    {"Titan", "SPR_MALBEAST_TITAN", 40, 112, 9, 96, 0},
};
const char* const kWords[] = {"Socket", "Packet", "Legacy", "Binary", "Server", "Kernel"};
const char* const kStrayIds[] = {
    "out_of_bounds", "null_deref", "dangling_pointer",
    "memory_leak", "cron_job", "legacy_code",
    "hull_breach", "backpressure",
    "crash_dive", "deep_freeze",
};

// The dive's WILD-win drop table. Same staple set every area's row carries, plus the
// dive's own Merge Hub ingredient.
//
// The five unbuyable USBs used to hang off the end of this list, on the reasoning that no
// counter sells the ability to overrule how a pet was raised, so the price of one was a
// trip to the end of the map and however deep you could hold on the way back. They went
// with that slot when the dive gave it up: the dive now opens at Net-Sea, and a mid-game
// farm handing out the one item class that rewrites a pet's raising would be selling
// exactly what that reasoning says nothing may sell. They are the DARKWEB CRAWL's now
// (darkweb_crawl/area.cpp), which is the end of the map.
const LootEntry kWildLoot[] = {
    {"dyno_nuggets"}, {"tortilla_chip"}, {"backup_drive"}, {"disk_scrubber"},
    {"pwnzu_sauce"},
};
const LootEntry kGearLoot[] = {
    {"backdoor_bell"}, {"rootkit_bell"}, {"kernel_bell"}, {"zeroday_bell"},
    {"deep_learning_module"}, {"deep_learning_core"},
};
}  // namespace

const EndlessZoneDef kDeepWebDive = {
    "DEEPWEB DIVE",
    /*badge=*/"DEEPWEB",
    "ICON_SECTOR_DEEPWEB_DIVE",
    SceneId::DeepWebDive,
    {"> DIVE", "DIVING", "A ZONE  B DIVE  C BACK", "BEST DEPTH %d",
     "NO DIVE YET"},
    {"DIVE", "BELL", "DEVICE", "AUTO-REDIVE"},
    // Net-Sea Crossing rather than somewhere deeper because the dive is where a pet goes
    // to grow, and a zone that scales to the pet needs no rung of its own to sit behind.
    // Reaching the third area is the point a player has a pet worth diving with. A gate on
    // the whole ladder would move further away with every area added.
    "net_sea_crossing",
    /*opensOnClear=*/false,
    kWildIds,
    arrLen(kWildIds),
    kBodies,
    arrLen(kBodies),
    kWords,
    arrLen(kWords),
    kStrayIds,
    arrLen(kStrayIds),
    {kDeepWebEnemyLevelOffset, kDeepWebDepthLevelPerLog2, kDeepWebRampFreeDepth,
     kDeepWebBudgetPct, kDeepWebDepthPointsPerN, /*kitDepth=*/0},
    {/*xpPct=*/100, kDeepWebDepthBitsPctPerLog2, kDeepWebDepthBitsMaxPct},
    kNetDiscoveryEmptyGuardianStrikes,
    /*scrambled=*/false,
    kModPool,
    arrLen(kModPool),
    kWildLoot,
    arrLen(kWildLoot),
    kGearLoot,
    arrLen(kGearLoot),
    kDeepWebGearDropPct,
    {{{/*wire=*/25, "THE DIVE: THE DROP", kDiveIntroPanels, arrLen(kDiveIntroPanels)}}},
};

}  // namespace mal
