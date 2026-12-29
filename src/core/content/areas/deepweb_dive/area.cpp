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

// What an enemy may KNOW from each depth on. A rung REPLACES the roster kit, so a deep enemy fights
// like the depth it was found at.
// The ramp is a widening answer to defence: the plain heavies, which a wall absorbs; PIERCE, which
// cares how big the wall is; DOT, which does not care at all; then all three. A build that answered
// only one of them stops working there.
const char* const kDeepWebMovesR0[] = {"packet_storm", "fork_bomb"};
const char* const kDeepWebMovesR1[] = {"packet_storm", "fork_bomb", "buffer_overflow",
                                       "rootkit_strike"};
const char* const kDeepWebMovesR2[] = {"buffer_overflow", "rootkit_strike", "fork_bomb",
                                       "system_hang", "decoy_download"};
const char* const kDeepWebMovesR3[] = {"buffer_overflow", "rootkit_strike", "system_hang",
                                       "data_rot", "nag_screen"};
const char* const kDeepWebMovesR4[] = {"rootkit_strike", "data_rot", "nag_screen",
                                       "system_hang", "decoy_download"};
// From kDeepWebBossMoveDepth on: everything the ladder's bosses teach.
const char* const kDeepWebMovesBoss[] = {
    "crack_the_keys", "backdoor_knock", "wild_card",      "domain_flux",
    "mail_merge",     "runaway_fork",   "mail_storm",     "attachment_bait",
    "popup_storm",    "admin_reversal", "false_positive", "nuked_release",
};

const char* const* const kDeepWebMoveRungs[] = {
    kDeepWebMovesR0, kDeepWebMovesR1, kDeepWebMovesR2, kDeepWebMovesR3, kDeepWebMovesR4,
};
// The depth each rung opens at. Authored, and not the log curve the level and Bits ramps share: a
// rung that takes a pet's turns away is worth far more than a few stat points, and on that curve it
// landed at depth 7 and ended nearly every dive.
// Measured at pet level 60, as the share of fights won over 400 a cell:
//   depth               0    32    64   128   256   700
//   all-Defence        82%   43%   17%   15%   15%   15%
//   even spread       100%   99%   48%   17%   16%   14%
//   spread + boss kit 100%  100%   68%   18%    4%    0%
// The turtle is the WORST opening and the loadout outweighs the stat spread, as they should. The
// first two rows level off on the Worm, whose replicas eat a hit WHOLE whatever its size.
const int kDeepWebMoveRungDepths[] = {0, 12, 40, 100, 180};
const int kDeepWebMoveRungCounts[] = {
    arrLen(kDeepWebMovesR0), arrLen(kDeepWebMovesR1), arrLen(kDeepWebMovesR2),
    arrLen(kDeepWebMovesR3), arrLen(kDeepWebMovesR4),
};
const int kDeepWebMoveRungTotal = arrLen(kDeepWebMoveRungs);
const int kDeepWebMovesBossCount = arrLen(kDeepWebMovesBoss);

// The Dive's CHAPTERS (core/content/story.h). Only the arrival can fire: an endless zone has no
// gauntlet.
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

// The build-around Epics, from milestone wins.
const char* const kModPool[] = {
    "deadman_switch", "raid_mirror",  "ecc_memory",       "load_balancer",
    // One per line, so reaching the dive opens every line's deep end at once.
    "phishing_rod",    "extortion_ledger", "ring_zero_shim", "replication_bus",
    "mutation_engine",
    "backup_uplink",
};

// Sea things only. The arrivals are spaced inside the depths a grown pet reaches (area.h). Every
// body costs what the tier-3 frame does (kWildBodyFrame*), so a new one changes what a fight is
// like more than how hard it is.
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

// The staple set every area carries. The USBs that overrule how a pet was raised are the DARKWEB
// CRAWL's, the end of the map: this zone opens too early to hand them out.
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
    {"> DIVE", "DIVING", "A NEXT  B DIVE  C BACK", "BEST DEPTH %d",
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
    // Exit Node strips armor and Onion Layer outweighs any brace on the ladder: what is down here
    // that is not up there.
    "exit_node",
    "onion_layer",
    /*wildDefendDepth=*/12,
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
