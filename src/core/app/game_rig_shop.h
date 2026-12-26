#pragma once

// game_rig_shop.h (the Rig Shop): the Hacker-face SHOP's account upgrades (bandwidth pool,
// explore-frag reducers, ITEMS/VAULT gesture unlocks, rack slots, combat/cache Bits %, the
// Merge Hub), each with its numbers and what they are for. Named "Rig" to stay unambiguous
// from the *explore-event* shops. What any one upgrade is made of is rig_upgrade.h's.
//
// Adding an upgrade is a new RigRow at the end, its section here and its place in
// kRigUpgrades, never new buy/render logic. Magnitudes live in the section
// (src/core/content/CONTENT_STANDARD.md rule 2), not tunables.h, except the two ladders
// something else reads as well: kFragTriggerReducedPct and kModStorageCapByTier.

#include <cstring>

#include "core/app/rig_upgrade.h"
#include "tunables.h"

namespace mal {

// A rig row's purchase state is a single int LEVEL (0 = never bought): a tiered row's
// purchase count, or 0/1 for a one-time unlock. `RigAccount::level` is sized to this.
inline constexpr int kMaxRigUpgrades = 24;   // headroom for future rows

// Rig row indices: the SHOP list's cursor space and RigAccount::level's index space.
// Values are stable (persisted positionally: rows below kRigRowExtBase have their own
// named save fields, the rest ride the rigLevelsExt tail by position), never reorder
// existing rows, and append new ones at the END.
//
// Everything here is BOUGHT. The one thing the Hacker face hands out that isn't (a
// MERGE HUB recipe) is not a row at all: recipes are their own content table with
// their own save bits (core/content/content_recipes.h), because a recipe has no price,
// no levels and no place in a storefront list. The hub itself is the last rig row
// cooking needs.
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

// The SHOP list's head slot. SERVICES is not a purchase and so has no row in the
// table, but it IS the first thing in the list: negative so it shares the list's
// cursor space (RigShopScreen::slot) with a row index without colliding with one.
inline constexpr int kRigSlotServices = -1;

// The first row that persists positionally in SaveOperator::rigLevelsExt rather than
// through a named field of its own (save.h v32). Every row below it predates that tail
// and keeps its own field; every row from here up is `rigLevelsExt[row - this]`.
inline constexpr int kRigRowExtBase = kRigRowAutoBackup;

// --- Increase Bandwidth ------------------------------------------------------
// Each purchase adds kBandwidthUpgradeStep to the farming-pool cap (kBandwidthMax,
// tunables.h) AND immediately grants the same step to the LIVE pool (RigEffectKind::
// GrantBandwidth) so the freshly-bought capacity is usable right away. Price climbs
// linearly: cost(n) = base + step*n. No purchase cap.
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
// 3 tiers, each shaving 1 off the battle-fatigue frag AMOUNT cap (kBattleFatigueFragMax
// - level, read at Game::applyBattleFatigue). Each tier costs half
// the one before: cost(n) = start >> n.
inline constexpr int kFragReducerStart = 2048;
inline constexpr int kFragReducerMaxTier = 3;
inline constexpr RigUpgradeDef kRigFragReduce{
    kRigRowFragReduce, "frag_reduce", "REDUCE EXPLORE FRAG",
    kFragReducerMaxTier, RigCostCurve::kHalving,
    kFragReducerStart, 0, RigEffectKind::None, 0, "BOUGHT -EXPL FRAG",
    {{"FRAG", RigValueCurve::Ramp, kBattleFatigueFragMax, -1}}};

// --- Reduce Frag Trigger -----------------------------------------------------
// 6 tiers, each lowering the battle-fatigue TRIGGER chance via kFragTriggerReducedPct
// (tunables.h; tier 0 = the unchanged kBattleFatigueChancePct baseline). Doubling
// price ladder: cost(n) = start * 2^n. Sibling to the row above, which
// cuts the AMOUNT.
inline constexpr int kFragTriggerStart = 256;
inline constexpr int kFragTriggerMaxTier = 6;
inline constexpr RigUpgradeDef kRigFragTrigger{
    kRigRowFragTrigger, "frag_trigger", "REDUCE FRAG TRIGGER",
    kFragTriggerMaxTier, RigCostCurve::kDoubling,
    kFragTriggerStart, 0, RigEffectKind::None, 0, "BOUGHT -FRAG TRIG",
    {{"FRAG CHANCE", RigValueCurve::Tiers, kBattleFatigueChancePct, 0,
      kFragTriggerReducedPct, kFragTriggerMaxTier, "%d%%"}}};

// --- One-time gesture unlocks ------------------------------------------------
// No tiers, no computed text. Items Type-Tabs arms the ITEMS hold-B FOOD/BUFFS/QUEST
// filter cycle (kItemFilterHoldMs, tunables.h); Vault Bulk-Open arms the VAULT hold-B
// "open every copy of this cache" gesture (kBulkOpenHoldMs, tunables.h).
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
// A one-time unlock that puts a category tile screen (ALL/FOOD/BUFFS/KEYS/TOOLS,
// item_rows.h's kItemPickerTiles) in FRONT of the ITEMS list: entering ITEMS lands on
// the picker, B drills into that category, C walks back to it. Independent of Items
// Type-Tabs (either row is useful alone), but owning both upgrades the hold-B
// gesture to the picker's finer CATEGORY axis (ItemFilterAxis::Category),
// so the two never disagree about what a tab means. The Lockout Open-Items path
// never routes through the picker: a crisis doesn't get an extra screen.
inline constexpr int kShopItemPickerCost = 2048;
inline constexpr RigUpgradeDef kRigItemPicker{
    kRigRowItemPicker, "item_picker", "ITEMS TYPE-PICKER",
    1, RigCostCurve::kFixed, kShopItemPickerCost, 0,
    RigEffectKind::None, 0, "BOUGHT TYPE PICKER", {{"B: PICK A TYPE"}}};

// --- Containment Rack Slot ---------------------------------------------------
// +1 permanent ARCH rack slot per purchase (rackSlots() = kRackSlots + level), to a
// ceiling of kRackSlots + this; 64 slots, which is what the ARCH is SIZED for: the
// shelf holds one of every species on the roster, with room over for duplicates, both
// halves of a care branch, and whatever families ship later.
//
// Log-stepped rather than doubling, sibling to Enhanced DataMining below: a doubling
// ladder is a wall past the first handful of slots, and capacity nobody can buy is
// decoration. The log-step prices a 32-slot shelf at ~75K cumulative (a real mid-to-late
// goal beside the 50K Bits achievement), and the full 64 at ~325K, a long project.
inline constexpr int kRackSlotUpgradeStart = 512;
inline constexpr int kRackSlotUpgradeMax = 60;
inline constexpr RigUpgradeDef kRigRackSlot{
    kRigRowRackSlot, "rack_slot", "CONTAINMENT RACK SLOT",
    kRackSlotUpgradeMax, RigCostCurve::kLogStepHalf,
    kRackSlotUpgradeStart, 0, RigEffectKind::None, 0, "BOUGHT +RACK SLOT",
    {{"SLOTS", RigValueCurve::Ramp, kRackSlots, 1}}};

// --- Scraping Cluster Expansion ----------------------------------------------
// +1% Bits earned from COMBAT per level (applied at every combat Bits payout via
// Game::applyCombatBitsBonus). Cost steps up every power-of-2 purchases.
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
// +kDataMiningPctPerLevel% Bits earned from CACHES per level (Game::applyCacheBitsBonus).
// Same log-stepped shape as Scraping Cluster, offset a tier down.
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
// A one-time unlock that makes the MRG carousel slot accessible
// (Game::mergeHubUnlocked). The hub is ALL of cooking that Bits can reach: the recipes
// cooked in it are won off a Decryptogram, one per first solve, and are not rig rows at
// all (game_internal.h's kMergeRecipes, content_quotes.h's prize ladder). So this row
// buys the kitchen and nothing that happens in it.
inline constexpr int kRigMergeHubCost = 4096;
inline constexpr RigUpgradeDef kRigMergeHub{
    kRigRowMergeHub, "merge_hub", "MERGE HUB", 1, RigCostCurve::kFixed, kRigMergeHubCost, 0,
    RigEffectKind::None, 0, "BOUGHT MERGE HUB", {{"COMBINE ITEMS"}}};

// --- Auto Backup / Continuous Auto-Backup ------------------------------------
// One-time unlocks that spare the player a manual Backup Drive use. They arm the same
// death-save the item does (Game::autoArmBackupShield, free: the effect is applied
// without spending a drive from the Vault). Auto Backup arms it the moment explore-mode
// starts (Game::startExplore/startEndlessZone) if it isn't already armed; Continuous
// Auto-Backup does the same check at every resolved explore event (Game::
// returnToExplore), so it re-arms mid-run whenever a fight spends the save or its hour
// lapses. Both are no-ops while the save is already live, never doubles up.
//
// These sit high on the price ladder on purpose: what they automate is not a negated
// hit but a life, so Continuous in particular is close to "the pet does not die
// while exploring" and has to read as an endgame purchase.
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
// 4 tiers. Each owned tier silently runs a guaranteed-clean defrag between explore
// events (Game::maybeAutoDefrag, called from Game::returnToExplore) once
// Fragmentation reaches that tier's threshold. Buying deeper into the ladder both
// LOWERS the trigger threshold (catches Fragmentation earlier) and RAISES the
// per-run Bits cost (a multiple of the normal defragCost()). Tighter upkeep costs
// more, which is the point: it buys more safety margin for an older, stronger (and
// so more heavily-explored) pet. Doubling purchase-price ladder.
//
// The whole ladder lives inside the CRITICAL Fragmentation band (kFragCautionMin 40 /
// kFragCriticalMin 75, tunables.h), and that placement is the balance: a rig with the
// deepest tier owned still explores through the entire Caution band on its own and is
// only caught at 80, near the top. Fragmentation is meant to be a pressure the player
// answers (with a MAINT run, a Disk Scrubber, a Stacker board), so what this row buys
// is an emergency backstop against the cliff, not a pet that is never dirty. The upkeep
// multiples are steep for the same reason: a tier that fires often should be felt in
// the wallet every time it does, which is what makes switching it off (the SHOP's
// SERVICES screen) a real decision rather than a formality.
inline constexpr int kDiskMaintenanceMaxTier = 4;
inline constexpr int kDiskMaintenanceBuyStart = 8192;
inline constexpr int kDiskMaintenanceThreshold[kDiskMaintenanceMaxTier] = {95, 90, 85, 80};
inline constexpr int kDiskMaintenanceCostMult[kDiskMaintenanceMaxTier] = {4, 8, 16, 32};
// Two readouts: buying a tier both lowers the Fragmentation it steps in at and
// raises the per-run upkeep. Before tier 1 the trigger reads OFF and the upkeep
// line is absent entirely (a 0 with no zeroText drops out of rigSpec).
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
// +1 combat XP per hunger point the pet loses to passive decay per level, but only
// counting points lost while hunger stayed ABOVE the XP Farming Window's threshold
// (Game::hungerXpThreshold). Read at the model tick that decays Hunger
// (Game::tick, game_core.cpp). A well-fed pet quietly levels; letting hunger run
// low earns nothing past the threshold. Log-stepped price, sibling shape to
// Scraping Cluster.
inline constexpr int kHungerXpRateStart = 256;
inline constexpr int kHungerXpRateMax = 20;
inline constexpr RigUpgradeDef kRigHungerXpRate{
    kRigRowHungerXpRate, "hunger_xp_rate", "PASSIVE XP FARMING",
    kHungerXpRateMax, RigCostCurve::kLogStep,
    kHungerXpRateStart, 0, RigEffectKind::None, 0, "BOUGHT XP FARMING LVL",
    {{"XP/PT", RigValueCurve::Ramp, 0, 1, nullptr, 0, "%d", "0"}}};

// --- XP Farming Window -------------------------------------------------------
// Widens Passive XP Farming's hunger range: each level lowers the threshold Hunger
// must stay above by kHungerXpWindowStepPct, from kHungerXpBaseThreshold down
// (Game::hungerXpThreshold). Doubling price, sibling shape to Disk Maintenance.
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
// +kCombatXpPctPerLevel% combat XP per level (Game::applyCombatXpBonus), active only
// while current Hunger is at or above the XP Boost Window's threshold
// (Game::combatXpWindowThreshold). A fed-and-happy pet fights sharper. Log-stepped
// price, sibling shape to Enhanced DataMining.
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
// Widens the Well-Fed XP Boost's hunger range, the same shape as the XP Farming Window.
// The two thresholds are apart: buying one window doesn't move the other.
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
// How many spares of ONE mod the pool will hold. The base cap (kModCopyCapBase,
// tunables.h, with the tiers) is tight enough that a player who wants a bench of a
// favourite mod has something to spend Bits on, and the tiers stop well short of the
// save's own 15-per-mod ceiling.
inline constexpr RigUpgradeDef kRigModStorage{
    kRigRowModStorage, "mod_storage", "MOD STORAGE",
    kModStorageMaxTier, RigCostCurve::kDoubling,
    kModStorageStart, 0, RigEffectKind::None, 0, "BOUGHT +MOD STORAGE",
    {{"PER MOD", RigValueCurve::Tiers, kModCopyCapBase, 0, kModStorageCapByTier,
      kModStorageMaxTier, "x%d"}}};

// --- Link Aggregator ---------------------------------------------------------
// The bonded-uplink card: instead of the pool trickling back one point at a time, every
// channel the rig has bought pulls its share, so the refill is measured against the
// pipe's own size. A one-time unlock that changes the SHAPE of Bandwidth regen: a
// regen tick restores kLinkAggregatorPct% of the SPENT pool (bandwidthMax() -
// bandwidth(), floored at the flat 1 an unbought rig gets) instead of that flat +1
// (Game::bandwidthRegenAmount, read by the regen loop in Game::tick). The interval
// itself is untouched; this is how much each tick is worth, not how often one lands.
//
// It is deliberately worthless below a 100-point pool: rounded up, 1% of anything up
// to 100 spent is the +1 every rig already gets. What it is FOR is the player who has
// bought "INCREASE BANDWIDTH" hundreds of times: a pool that deep refills at a
// hundredth of its own hole rather than one point at a time, so the row's value is
// bought entirely with that row's purchases. Priced to match: 2^17, the top of the
// storefront's power-of-two ladder, and still a fraction of what the pool it rescues
// cost to buy.
inline constexpr int kLinkAggregatorPct = 1;      // the row's readout spells this out
inline constexpr int kLinkAggregatorCost = 131072;
// Regen SHAPE, not pool size: the flag says what a tick becomes, since level 0's
// flat +1 and level 1's percentage are not two values on one axis.
inline constexpr RigUpgradeDef kRigLinkAggregator{
    kRigRowLinkAggregator, "link_aggregator", "LINK AGGREGATOR", 1, RigCostCurve::kFixed,
    kLinkAggregatorCost, 0, RigEffectKind::None, 0, "BOUGHT AGGREGATOR",
    {{"REGEN 1% OF SPENT"}}};

// --- Auto Dive Gear, Auto Crawl Gear -----------------------------------------
// A three-way SERVICE (RigUpgradeDef::askable) for each endless zone, over what happens to
// the held gear when a run there starts. YES arms the deepest start and the strongest device
// on its own (Game::startGeared); ASK opens the prep screen and its standing loadout
// (game_offer.cpp), which is also what a rig without the row does; NO starts with nothing
// armed and asks nothing. Priced with the backup pair.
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

// The RigRow whose row carries `id`, or -1. For anything that names a rig row as DATA
// rather than as a cursor position. A quote's prize (content_quotes.h) is the first,
// so a reward table spells "bandwidth" and not the integer 0.
inline int rigRowIndexById(const char* id) {
    if (!id) return -1;
    for (int i = 0; i < kRigUpgradeCount; ++i)
        if (std::strcmp(kRigUpgrades[i].id, id) == 0) return i;
    return -1;
}

}  // namespace mal
