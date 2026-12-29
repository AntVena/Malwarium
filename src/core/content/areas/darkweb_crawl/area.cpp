#include "core/content/areas/darkweb_crawl/area.h"

#include "core/content/areas/area_defs.h"
#include "core/content/areas/deepweb_dive/area.h"  // kDeepWebBossMoveDepth: its kits' floor

namespace mal {

// One level curve on both zones, with no foothold here and a linear depth term twice as fast.
// Measured against the crawl's OWN population: see area.h.
const int kDarkWebEnemyLevelOffset = 0;
const int kDarkWebDepthLevelPerLog2 = 2;
const int kDarkWebBudgetPct = 100;
const int kDarkWebDepthPointsPerN = 2;
const int kDarkWebXpPct = 700;
const int kDarkWebDepthBitsPctPerLog2 = 48;
const int kDarkWebDepthBitsMaxPct = 768;

const int kDarkWebGuardianEvery = 2;
const int kDarkWebGearDropPct = 12;

// The Crawl's CHAPTERS (core/content/story.h): the arrival only, as the Dive's.
namespace {
const StoryPanelDef kCrawlIntroPanels[] = {
    {"INSIDE",
     "Inside the mainframe the team's program is still running. It never stopped reading, "
     "and every thread it ever followed is still open, leading out of the machine room."},
    {"THE DARK WEB",
     "The threads run through the dark web, the part of the network hidden on purpose. "
     "Your pet can crawl along them one at a time, as far as the program ever went."},
    {"UNREADABLE",
     "Everything along the threads is written in the language the malbeasts spoke. Your "
     "pet's Exploits come out in it too, and unless you can read it, you choose them blind."},
};

// Things that come out at night. They arrive faster than the Dive's, since a run is a third as long
// (area.h).
const char* const kWildIds[] = {"anonymouse", "vulnture"};
const EndlessBody kBodies[] = {
    // noun, sheet, from depth, Health, speed, power%, DEF
    {"Skitterer", "SPR_MALBEAST_CACHEROACH", 0, 82, 13, 92, 14},
    {"Stinger", "SPR_MALBEAST_SCORPWNION", 0, 82, 10, 108, 7},
    {"Flitter", "SPR_MALBEAST_FLITTER", 0, 64, 17, 96, 0},
    {"Viper", "SPR_MALBEAST_VIPER", 2, 64, 14, 108, 0},
    {"Watcher", "SPR_MALBEAST_ESCROWL", 4, 70, 14, 104, 0},
    {"Gazer", "SPR_MALBEAST_GAZER", 6, 76, 11, 112, 0},
    {"Stalker", "SPR_MALBEAST_HIJACKAL", 8, 70, 16, 96, 0},
    {"Reaper", "SPR_MALBEAST_REAPER", 11, 76, 12, 108, 0},
    {"Crawler", "SPR_MALBEAST_CENTIPEER", 14, 94, 12, 96, 0},
    {"Burrower", "SPR_MALBEAST_BURROWER", 17, 82, 11, 100, 14},
    {"Colossus", "SPR_MALBEAST_MINOTOR", 20, 100, 9, 104, 0},
    {"Warden", "SPR_MALBEAST_WARDEN", 26, 94, 10, 104, 0},
};
const char* const kWords[] = {"Cipher", "Onion", "Proxy", "Relay", "Botnet", "Rogue"};
const char* const kStrayIds[] = {
    "persistence", "sidejack", "dead_drop",
    "heap_spray", "peer_to_peer", "hidden_service",
    "skimmer", "data_broker",
    "audit_trail", "exit_scam",
};

// The Lode's rank-6 set and the Dive's line build-arounds: the last zone opens every line's deep
// end at once.
const char* const kModPool[] = {
    "crib_sheet",     "vault_door",       "spoof_relay",    "fork_farm",
    "false_flag",     "recompiler",       "phishing_rod",   "extortion_ledger",
    "ring_zero_shim", "replication_bus",  "mutation_engine",
};

// The staple set, and the five USBs nobody sells, which drop here and nowhere else: the price of
// overruling how a pet was raised is a trip to the end of the map.
const LootEntry kWildLoot[] = {
    {"dyno_nuggets"}, {"tortilla_chip"}, {"backup_drive"}, {"disk_scrubber"},
    {"pwnzu_sauce"},
    {"sandbox_usb"}, {"bad_usb"}, {"signed_usb"}, {"halt_usb"}, {"eject_usb"},
};
const LootEntry kGearLoot[] = {
    {"proxy_spool"}, {"onion_spool"}, {"darknet_spool"}, {"bookmark_spool"},
    {"dual_thread_harness"}, {"hyper_thread_harness"},
};
}  // namespace

const EndlessZoneDef kDarkWebCrawl = {
    "DARKWEB CRAWL",
    /*badge=*/"DARKWEB",
    "ICON_SECTOR_DARKWEB_CRAWL",
    SceneId::DarkWebCrawl,
    {"> CRAWL", "CRAWLING", "A NEXT  B CRAWL  C BACK", "BEST %d - NOTHING IS NAMED",
     "NOTHING DOWN HERE IS NAMED"},
    {"CRAWL", "SPOOL", "HARNESS", "AUTO-RECRAWL"},
    // The portal is behind the shrine's own boss, so clearing the area is what opens it.
    "silk_lode",
    /*opensOnClear=*/true,
    kWildIds,
    arrLen(kWildIds),
    kBodies,
    arrLen(kBodies),
    kWords,
    arrLen(kWords),
    kStrayIds,
    arrLen(kStrayIds),
    // Doxxed bleeds a name out over the turns the player cannot read, and Burner Account is
    // the thickest brace a wild teaches: what the end of the map has to hand out.
    "doxxed",
    "burner_account",
    /*wildDefendDepth=*/0,
    {kDarkWebEnemyLevelOffset, kDarkWebDepthLevelPerLog2, /*foothold=*/0, kDarkWebBudgetPct,
     kDarkWebDepthPointsPerN, /*kitDepth=*/kDeepWebBossMoveDepth},
    {kDarkWebXpPct, kDarkWebDepthBitsPctPerLog2, kDarkWebDepthBitsMaxPct},
    kDarkWebGuardianEvery,
    /*scrambled=*/true,
    kModPool,
    arrLen(kModPool),
    kWildLoot,
    arrLen(kWildLoot),
    kGearLoot,
    arrLen(kGearLoot),
    kDarkWebGearDropPct,
    {{{/*wire=*/26, "THE CRAWL: THE THREADS", kCrawlIntroPanels,
       arrLen(kCrawlIntroPanels)}}},
};

}  // namespace mal
