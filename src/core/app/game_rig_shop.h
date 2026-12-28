#pragma once

// game_rig_shop.h: the Rig Shop, the account upgrades the Hacker face sells. Not the shops a walk
// meets. What an upgrade is made of is rig_upgrade.h's.
// Adding one is a RigRow at the end, its section here and its place in kRigUpgrades. Its numbers
// live in its section, except the ladders something else reads (tunables.h).

#include <cstring>

#include "core/app/rig_upgrade.h"
#include "tunables.h"

namespace mal {

// A row is a single int LEVEL: how often it was bought, or 0/1 for a one-time unlock.
inline constexpr int kMaxRigUpgrades = 24;   // headroom for future rows

// The SHOP list's cursor space and RigAccount::level's index. Saved by position: never reorder, and
// append at the END.
// Recipes are not rows: they are won and never bought (content_recipes.h).
enum RigRow : int {
    kRigRowBandwidth = 0,
    kRigRowFragReduce = 1,
    kRigRowFragTrigger = 2,
    kRigRowItemTabs = 3,
    kRigRowBulkOpen = 4,
    kRigRowRackSlot = 5,
    kRigRowScraping = 6,
    kRigRowDataMining = 7,
    kRigRowMergeHub = 8,
    kRigRowAutoBackup = 9,
    kRigRowContinuousBackup = 10,
    kRigRowDiskMaintenance = 11,
    kRigRowHungerXpRate = 12,
    kRigRowHungerXpWindow = 13,
    kRigRowCombatXpPct = 14,
    kRigRowCombatXpWindow = 15,
    kRigRowItemPicker = 16,
    kRigRowModStorage = 17,
    kRigRowLinkAggregator = 18,
    kRigRowAutoDiveGear = 19,
    kRigRowAutoCrawlGear = 20,
};

// The SHOP list's head slot, which is not a purchase. Negative, so it shares the cursor space with
// the rows.
inline constexpr int kRigSlotServices = -1;

// The first row saved in SaveOperator::rigLevelsExt, at `row - this`. Every earlier one has a field
// of its own.
inline constexpr int kRigRowExtBase = kRigRowAutoBackup;

// --- Increase Bandwidth ------------------------------------------------------
// The one row with no cap. It also pays the step into the LIVE pool, so what was bought can be
// used.
inline constexpr int kBandwidthUpgradeStep = 1;
inline constexpr int kBandwidthUpgradeBaseCost = 128;
inline constexpr int kBandwidthUpgradeCostStep = 64;
inline constexpr RigUpgradeDef kRigBandwidth{
    kRigRowBandwidth, "bandwidth", "INCREASE BANDWIDTH",
    kRigLevelUnlimited, RigCostCurve::kLinear,
    kBandwidthUpgradeBaseCost, kBandwidthUpgradeCostStep, RigEffectKind::GrantBandwidth,
    kBandwidthUpgradeStep, "BOUGHT +BANDWIDTH",
    {{"POOL", RigValueCurve::Ramp, kBandwidthMax, kBandwidthUpgradeStep}}};

// --- Reduce Explore Frag -----------------------------------------------------
// The most battle fatigue can add (Game::applyBattleFatigue).
inline constexpr int kFragReducerStart = 2048;
inline constexpr int kFragReducerMaxTier = 3;
inline constexpr RigUpgradeDef kRigFragReduce{
    kRigRowFragReduce, "frag_reduce", "REDUCE EXPLORE FRAG",
    kFragReducerMaxTier, RigCostCurve::kHalving,
    kFragReducerStart, 0, RigEffectKind::None, 0, "BOUGHT -EXPL FRAG",
    {{"FRAG", RigValueCurve::Ramp, kBattleFatigueFragMax, -1}}};

// --- Reduce Frag Trigger -----------------------------------------------------
// The chance that it adds any.
inline constexpr int kFragTriggerStart = 256;
inline constexpr int kFragTriggerMaxTier = 6;
inline constexpr RigUpgradeDef kRigFragTrigger{
    kRigRowFragTrigger, "frag_trigger", "REDUCE FRAG TRIGGER",
    kFragTriggerMaxTier, RigCostCurve::kDoubling,
    kFragTriggerStart, 0, RigEffectKind::None, 0, "BOUGHT -FRAG TRIG",
    {{"FRAG CHANCE", RigValueCurve::Tiers, kBattleFatigueChancePct, 0,
      kFragTriggerReducedPct, kFragTriggerMaxTier, "%d%%"}}};

// --- One-time gesture unlocks ------------------------------------------------
inline constexpr int kShopItemTabsCost = 1024;
inline constexpr int kShopBulkOpenCost = 2048;
inline constexpr RigUpgradeDef kRigItemTabs{
    kRigRowItemTabs, "item_tabs", "ITEMS TYPE-TABS",
    1, RigCostCurve::kFixed, kShopItemTabsCost, 0,
    RigEffectKind::None, 0, "BOUGHT ITEM TABS", {{"HOLD B: FILTER"}}};

inline constexpr RigUpgradeDef kRigBulkOpen{
    kRigRowBulkOpen, "bulk_open", "VAULT BULK-OPEN",
    1, RigCostCurve::kFixed, kShopBulkOpenCost, 0,
    RigEffectKind::None, 0, "BOUGHT BULK OPEN", {{"HOLD B: OPEN ALL"}}};

// --- ITEMS Type-Picker -------------------------------------------------------
// Category tiles in FRONT of the ITEMS list. Useful without Type-Tabs, but owning both moves the
// hold-B gesture to the picker's finer axis, so the two agree on what a tab means. A Lockout never
// goes through it: a crisis doesn't get an extra screen.
inline constexpr int kShopItemPickerCost = 2048;
inline constexpr RigUpgradeDef kRigItemPicker{
    kRigRowItemPicker, "item_picker", "ITEMS TYPE-PICKER",
    1, RigCostCurve::kFixed, kShopItemPickerCost, 0,
    RigEffectKind::None, 0, "BOUGHT TYPE PICKER", {{"B: PICK A TYPE"}}};

// --- Containment Rack Slot ---------------------------------------------------
// Up to 64 slots: one of every species on the roster, with room for duplicates and families to
// come.
// Log-stepped, since a doubling ladder is a wall past the first handful and capacity nobody can buy
// is decoration: about 75K for 32 slots, and 325K for all 64.
inline constexpr int kRackSlotUpgradeStart = 512;
inline constexpr int kRackSlotUpgradeMax = 60;
inline constexpr RigUpgradeDef kRigRackSlot{
    kRigRowRackSlot, "rack_slot", "CONTAINMENT RACK SLOT",
    kRackSlotUpgradeMax, RigCostCurve::kLogStepHalf,
    kRackSlotUpgradeStart, 0, RigEffectKind::None, 0, "BOUGHT +RACK SLOT",
    {{"SLOTS", RigValueCurve::Ramp, kRackSlots, 1}}};

// --- Scraping Cluster Expansion ----------------------------------------------
// Bits from COMBAT (RigAccount::applyCombatBitsBonus).
inline constexpr int kScrapingClusterStart = 128;
inline constexpr int kScrapingClusterMax = 128;
inline constexpr int kScrapingClusterPctPerLevel = 1;
inline constexpr RigUpgradeDef kRigScraping{
    kRigRowScraping, "scraping_cluster", "SCRAPING CLUSTER EXP.",
    kScrapingClusterMax, RigCostCurve::kLogStep,
    kScrapingClusterStart, 0, RigEffectKind::None, 0, "BOUGHT SCRAPING LVL",
    {{"COMBAT BITS", RigValueCurve::Ramp, 0, kScrapingClusterPctPerLevel, nullptr, 0,
      "+%d%%", "+0%"}}};

// --- Enhanced DataMining -----------------------------------------------------
// Bits from CACHES (RigAccount::applyCacheBitsBonus).
inline constexpr int kDataMiningStart = 128;
inline constexpr int kDataMiningMax = 256;
inline constexpr int kDataMiningPctPerLevel = 4;
inline constexpr RigUpgradeDef kRigDataMining{
    kRigRowDataMining, "data_mining", "ENHANCED DATAMINING",
    kDataMiningMax, RigCostCurve::kLogStepHalf,
    kDataMiningStart, 0, RigEffectKind::None, 0, "BOUGHT DATAMINE LVL",
    {{"CACHES", RigValueCurve::Ramp, 0, kDataMiningPctPerLevel, nullptr, 0,
      "+%d%%", "+0%"}}};

// --- The Merge Hub -----------------------------------------------------------
// The kitchen, and nothing that happens in it: recipes are won off a Decryptogram.
inline constexpr int kRigMergeHubCost = 4096;
inline constexpr RigUpgradeDef kRigMergeHub{
    kRigRowMergeHub, "merge_hub", "MERGE HUB", 1, RigCostCurve::kFixed, kRigMergeHubCost, 0,
    RigEffectKind::None, 0, "BOUGHT MERGE HUB", {{"COMBINE ITEMS"}}};

// --- Auto Backup / Continuous Auto-Backup ------------------------------------
// The Backup Drive's death-save, armed for free: as a walk starts, and at each return to it
// (Game::autoArmBackupShield).
// High on the ladder on purpose: Continuous is close to "the pet does not die while exploring",
// which is an endgame purchase.
inline constexpr int kRigAutoBackupCost = 4096;
inline constexpr int kRigContinuousBackupCost = 8192;
inline constexpr RigUpgradeDef kRigAutoBackup{
    kRigRowAutoBackup, "auto_backup", "AUTO BACKUP",
    1, RigCostCurve::kFixed, kRigAutoBackupCost, 0,
    RigEffectKind::None, 0, "BOUGHT AUTO BACKUP", {{"DEATH SAVE ON EXPLORE"}},
    /*service=*/true,
    "Arms the Backup Drive death-save when a walk starts, without spending a drive "
    "from the VAULT. Free to run: one fatal hit a run is survived. Idle while a save "
    "is already up."};

inline constexpr RigUpgradeDef kRigContinuousBackup{
    kRigRowContinuousBackup, "continuous_backup", "CONTINUOUS AUTO-BACKUP",
    1, RigCostCurve::kFixed,
    kRigContinuousBackupCost, 0, RigEffectKind::None, 0, "BOUGHT CONT. BACKUP",
    {{"RE-ARM SAVE MID-RUN"}}, /*service=*/true,
    "Puts that save back up at every resolved explore event, so a whole walk is "
    "covered and not just its first fight. Also free to run, and never doubles up on "
    "a save still standing."};

// --- Disk Maintenance --------------------------------------------------------
// A guaranteed-clean defrag between explore events, once Fragmentation reaches the tier's threshold
// (Game::maybeAutoDefrag). A deeper tier steps in EARLIER and bills MORE per run, as a multiple of
// defragCost().
// The whole ladder sits inside the CRITICAL band: Fragmentation is a pressure the player answers,
// so this buys a backstop against the cliff and not a pet that is never dirty. The upkeep is steep
// so that switching the service off is a real decision.
inline constexpr int kDiskMaintenanceMaxTier = 4;
inline constexpr int kDiskMaintenanceBuyStart = 8192;
inline constexpr int kDiskMaintenanceThreshold[kDiskMaintenanceMaxTier] = {95, 90, 85, 80};
inline constexpr int kDiskMaintenanceCostMult[kDiskMaintenanceMaxTier] = {4, 8, 16, 32};
// Before tier 1 the trigger reads OFF, and the upkeep line is absent (a 0 with no zeroText).
inline constexpr RigUpgradeDef kRigDiskMaintenance{
    kRigRowDiskMaintenance, "disk_maintenance", "DISK MAINTENANCE",
    kDiskMaintenanceMaxTier, RigCostCurve::kDoubling,
    kDiskMaintenanceBuyStart, 0, RigEffectKind::None, 0, "BOUGHT DISK MAINT LVL",
    {{"FRAG AT", RigValueCurve::Tiers, 0, 0, kDiskMaintenanceThreshold,
      kDiskMaintenanceMaxTier, "%d+", "OFF"},
     {"UPKEEP", RigValueCurve::Tiers, 0, 0, kDiskMaintenanceCostMult,
      kDiskMaintenanceMaxTier, "x%d"}},
    /*service=*/true,
    "Defrags the pet between explore events once Fragmentation reaches this tier's "
    "mark. Bills the upkeep multiple above times this pet's own defrag price, which "
    "climbs with every defrag it has had. Skipped when the wallet is short."};

// --- Passive XP Farming ------------------------------------------------------
// XP per hunger point lost to passive decay, while Hunger stays above the window below.
inline constexpr int kHungerXpRateStart = 256;
inline constexpr int kHungerXpRateMax = 20;
inline constexpr RigUpgradeDef kRigHungerXpRate{
    kRigRowHungerXpRate, "hunger_xp_rate", "PASSIVE XP FARMING",
    kHungerXpRateMax, RigCostCurve::kLogStep,
    kHungerXpRateStart, 0, RigEffectKind::None, 0, "BOUGHT XP FARMING LVL",
    {{"XP/PT", RigValueCurve::Ramp, 0, 1, nullptr, 0, "%d", "0"}}};

// --- XP Farming Window -------------------------------------------------------
inline constexpr int kHungerXpWindowStart = 1024;
inline constexpr int kHungerXpWindowMaxTier = 8;
inline constexpr int kHungerXpBaseThreshold = 90;
inline constexpr int kHungerXpWindowStepPct = 5;
inline constexpr RigUpgradeDef kRigHungerXpWindow{
    kRigRowHungerXpWindow, "hunger_xp_window", "XP FARMING WINDOW",
    kHungerXpWindowMaxTier, RigCostCurve::kDoubling,
    kHungerXpWindowStart, 0, RigEffectKind::None, 0, "BOUGHT XP FARM WINDOW",
    {{"ABOVE", RigValueCurve::Ramp, kHungerXpBaseThreshold, -kHungerXpWindowStepPct,
      nullptr, 0, "%d%%"}}};

// --- Well-Fed XP Boost -------------------------------------------------------
// More XP from a fight (Game::applyCombatXpBonus) while Hunger is at or above the window below.
inline constexpr int kCombatXpPctStart = 256;
inline constexpr int kCombatXpPctMax = 20;
inline constexpr int kCombatXpPctPerLevel = 1;
inline constexpr RigUpgradeDef kRigCombatXpPct{
    kRigRowCombatXpPct, "combat_xp_pct", "WELL-FED XP BOOST",
    kCombatXpPctMax, RigCostCurve::kLogStep,
    kCombatXpPctStart, 0, RigEffectKind::None, 0, "BOUGHT XP BOOST LVL",
    {{"COMBAT XP", RigValueCurve::Ramp, 0, kCombatXpPctPerLevel, nullptr, 0,
      "+%d%%", "+0%"}}};

// --- XP Boost Window ---------------------------------------------------------
// Apart from the farming window: buying one doesn't move the other.
inline constexpr int kCombatXpWindowStart = 1024;
inline constexpr int kCombatXpWindowMaxTier = 8;
inline constexpr int kCombatXpBaseThreshold = 90;
inline constexpr int kCombatXpWindowStepPct = 5;
inline constexpr RigUpgradeDef kRigCombatXpWindow{
    kRigRowCombatXpWindow, "combat_xp_window", "XP BOOST WINDOW",
    kCombatXpWindowMaxTier, RigCostCurve::kDoubling,
    kCombatXpWindowStart, 0, RigEffectKind::None, 0, "BOUGHT XP BOOST WINDOW",
    {{"ABOVE", RigValueCurve::Ramp, kCombatXpBaseThreshold, -kCombatXpWindowStepPct,
      nullptr, 0, "%d%%"}}};

// --- Mod Storage -------------------------------------------------------------
// Spares of ONE mod the pool will hold. The tiers stop short of the save's own 15 per mod.
inline constexpr RigUpgradeDef kRigModStorage{
    kRigRowModStorage, "mod_storage", "MOD STORAGE",
    kModStorageMaxTier, RigCostCurve::kDoubling,
    kModStorageStart, 0, RigEffectKind::None, 0, "BOUGHT +MOD STORAGE",
    {{"PER MOD", RigValueCurve::Tiers, kModCopyCapBase, 0, kModStorageCapByTier,
      kModStorageMaxTier, "x%d"}}};

// --- Link Aggregator ---------------------------------------------------------
// A regen tick restores a PERCENTAGE of the spent pool instead of a flat 1
// (BandwidthPool::tickAmount). How often one lands is untouched.
// Worthless under a 100-point pool on purpose: it is for the player who has bought INCREASE
// BANDWIDTH hundreds of times, and is priced at the top of the storefront's ladder to match.
inline constexpr int kLinkAggregatorPct = 1;      // spelled out in the readout
inline constexpr int kLinkAggregatorCost = 131072;
inline constexpr RigUpgradeDef kRigLinkAggregator{
    kRigRowLinkAggregator, "link_aggregator", "LINK AGGREGATOR", 1, RigCostCurve::kFixed,
    kLinkAggregatorCost, 0, RigEffectKind::None, 0, "BOUGHT AGGREGATOR",
    {{"REGEN 1% OF SPENT"}}};

// --- Auto Dive Gear, Auto Crawl Gear -----------------------------------------
// A three-way SERVICE per endless zone: YES arms the best held gear (Game::startGeared), ASK opens
// the prep screen, as a rig without the row does, and NO starts bare.
inline constexpr int kRigAutoDiveGearCost = 8192;
inline constexpr RigUpgradeDef kRigAutoDiveGear{
    kRigRowAutoDiveGear, "auto_dive_gear", "AUTO DIVE GEAR",
    1, RigCostCurve::kFixed, kRigAutoDiveGearCost, 0,
    RigEffectKind::None, 0, "BOUGHT AUTO DIVE GEAR", {{"ARMS BELLS + MODULES"}},
    /*service=*/true,
    "YES: every DeepWeb Dive starts with your deepest bell and strongest Deep-Learning "
    "device used for you. ASK: DIVE PREP's loadout chooses. NO: you dive "
    "with nothing armed. Spends the items either way it uses them.",
    /*askable=*/true};
inline constexpr int kRigAutoCrawlGearCost = 8192;
inline constexpr RigUpgradeDef kRigAutoCrawlGear{
    kRigRowAutoCrawlGear, "auto_crawl_gear", "AUTO CRAWL GEAR",
    1, RigCostCurve::kFixed, kRigAutoCrawlGearCost, 0,
    RigEffectKind::None, 0, "BOUGHT AUTO CRAWL GEAR", {{"ARMS SPOOLS + HARNESS"}},
    /*service=*/true,
    "YES: every DarkWeb Crawl starts with your deepest spool and strongest harness "
    "used for you. ASK: CRAWL PREP's loadout chooses. NO: you crawl "
    "with nothing armed. Spends the items either way it uses them.",
    /*askable=*/true};

// The row that gears each endless zone, in kEndlessZones order.
inline constexpr RigRow kAutoGearRows[] = {kRigRowAutoDiveGear, kRigRowAutoCrawlGear};

// Every row, in RigRow order.
inline constexpr RigUpgradeDef kRigUpgrades[] = {
    kRigBandwidth,
    kRigFragReduce,
    kRigFragTrigger,
    kRigItemTabs,
    kRigBulkOpen,
    kRigRackSlot,
    kRigScraping,
    kRigDataMining,
    kRigMergeHub,
    kRigAutoBackup,
    kRigContinuousBackup,
    kRigDiskMaintenance,
    kRigHungerXpRate,
    kRigHungerXpWindow,
    kRigCombatXpPct,
    kRigCombatXpWindow,
    kRigItemPicker,
    kRigModStorage,
    kRigLinkAggregator,
    kRigAutoDiveGear,
    kRigAutoCrawlGear,
};
inline constexpr int kRigUpgradeCount =
    static_cast<int>(sizeof(kRigUpgrades) / sizeof(kRigUpgrades[0]));

constexpr bool rigRowsInPlace() {
    for (int i = 0; i < kRigUpgradeCount; ++i)
        if (kRigUpgrades[i].row != i) return false;
    return true;
}
static_assert(rigRowsInPlace(), "a row is bought, saved and looked up by its RigRow");
constexpr bool rigLaddersCoverTheirRows() {
    for (const RigUpgradeDef& d : kRigUpgrades)
        for (const RigReadout& r : d.readouts)
            if (r.curve == RigValueCurve::Tiers && r.tierCount != d.maxLevel) return false;
    return true;
}
static_assert(rigLaddersCoverTheirRows(), "a tier ladder has one number per level on sale");
static_assert(kRigUpgradeCount <= kMaxRigUpgrades, "RigAccount::level holds every row");

// -1 when no row carries `id`. For a table that names a row as DATA, as a quote's prize does.
inline int rigRowIndexById(const char* id) {
    if (!id) return -1;
    for (int i = 0; i < kRigUpgradeCount; ++i)
        if (std::strcmp(kRigUpgrades[i].id, id) == 0) return i;
    return -1;
}

}  // namespace mal
