// content_achievements.cpp: the achievement table (see content_achievements.h).
//
// One content table. Edit rows here; the engine sweeps them through Game::achProgress
// and the web 'Pedia publishes them through tools/dump_content.cpp: neither needs an
// edit to carry a new row.
//
// TWO RULES WHEN ADDING A ROW:
//   1. `wire` is the next unused number. Never reuse or renumber one: it is the save's
//      bitset index (the header banner has the why). Rows are grouped by THEME below,
//      which is exactly what wire numbers buy: the reading order and the wire order are
//      allowed to disagree.
//   2. Write `{n}` where the threshold goes, never a digit: effect_text.h substitutes
//      the effective goal, so a kGoalAll row's prose grows with the set it counts over
//      and a retuned rung retunes its own sentence.
//
// REWARD CONVENTION (keep a new ladder in step with the ones here):
//   entry rung  ~25 Bits · mid rung ~60 Bits + a Common Cache · deep rung ~150 Bits + a
//   Rare Cache · capstone ~400 Bits + a Commendation Cache (the earned-only container,
//   items/rare_kit.h). A one-off Event row pays like the rung it feels like.
//
// ICONS: one bespoke ICON_ACH_* per row, never a borrowed one (assets/ASSET_MANIFEST.md,
// the Achievement icons row). The 'Pedia draws these as a GRID, and a grid only reads if a row's rung is
// visible before its name is, so a ladder is one motif plus a countable tally, and two
// rows under one picture would cost exactly that. tools/gen_ach_icons.py owns the
// grammar and emits the PNGs; `--check` is what catches art drifting from this table.
#include "core/content/content_achievements.h"

#include <cstring>

#include "core/content/defs.h"   // ItemDef::Rarity, for the RarityCollected rows' param

namespace mal {

namespace {
using AR = AchievementReward;
constexpr AR bits(int n) { return {AR::Kind::Bits, n, nullptr}; }
constexpr AR item(const char* id) { return {AR::Kind::Item, 1, id}; }

// Icon shorthands, so a row's art choice reads as one word and a re-point is one edit.

constexpr int kRarityRare = static_cast<int>(ItemDef::Rarity::Rare);
constexpr int kRarityEpic = static_cast<int>(ItemDef::Rarity::Epic);
}  // namespace

const AchievementDef kAchievements[] = {
    // --- Care & lifecycle: the one-off moments, fired at the event ----------------
    // These leave no counter behind to test for, so each is an explicit
    // Game::unlockAchievement() at the site where it happens (AchSeries::Event).
    {/*wire=*/0, "FIRST_BRUTE_FORCE", "First Brute Force",
     "Break a DISK DECRYPTION key on a Ransomware egg.", "ICON_ACH_FIRST_BRUTE_FORCE",
     AchSeries::Event, /*goal=*/0, nullptr, 0, {bits(25)}},
    {/*wire=*/1, "SURVIVED_LOCKOUT", "Survived Lockout",
     "Resolve a Lockout Timer before it expires.", "ICON_ACH_SURVIVED_LOCKOUT",
     AchSeries::Event, /*goal=*/0, nullptr, 0, {bits(40)}},
    {/*wire=*/2, "FLAWLESS_RUN", "Flawless Run",
     "Reach Daemon with zero care mistakes.", "ICON_ACH_FLAWLESS_RUN",
     AchSeries::Event, /*goal=*/0, nullptr, 0, {bits(400), item("commend_cache")}},
    {/*wire=*/3, "GONE_ROGUE", "Gone Rogue",
     "Raise a pet all the way to a Bad-branch Daemon.", "ICON_ACH_GONE_ROGUE",
     AchSeries::Event, /*goal=*/0, nullptr, 0, {bits(150), item("sealed_cache_rare")}},
    // Fired from the Isolation Protocol (game_isolation.cpp) when a Vermicell's run
    // finishes CLEAN, which hatches the egg out of the minigame itself: the only
    // place a clean protocol exists.
    {/*wire=*/4, "WORM_WHISPERER", "Worm Whisperer",
     "Hatch the Worm line through a clean Isolation Protocol.", "ICON_ACH_WORM_WHISPERER",
     AchSeries::Event, /*goal=*/0, nullptr, 0, {bits(150), item("sealed_cache_rare")}},
    // The same shape one line over: a hatch board played to the end, which on the
    // CHROMATOPHORE means every pass made in the right skin, and since those passes
    // price out at the whole incubation clock, the egg hatches out of the run itself.
    {/*wire=*/97, "NEVER_SEEN", "Never Seen",
     "Hatch the Metamorphic line without being spotted once.", "ICON_ACH_NEVER_SEEN",
     AchSeries::Event, /*goal=*/0, nullptr, 0, {bits(150), item("sealed_cache_rare")}},
    // Fires from Unlinkguine's own ClearReplicationGhost effect
    // (Game::applyItemEffects), and only when there was a ghost to cut loose: eating the
    // dish as ordinary food is the common case and unlocks nothing. A ghost is raised by
    // a defrag that FAILS on an already-Critical disk (Game::resolveMaint), Worm line only.
    //
    // The `wire` and the KEY stay AIR_GAPPED though the dish that earns it is named for
    // unlink(): the key is exchanged verbatim in the peer/PvP JSON, so renaming it would
    // desync against every device on an older build. The display name below is the part players read.
    {/*wire=*/7, "AIR_GAPPED", "Unlinked",
     "Cure a Replication Ghost with Unlinkguine.", "ICON_ACH_AIR_GAPPED",
     AchSeries::Event, /*goal=*/0, nullptr, 0, {bits(60), item("sealed_cache_common")}},
    {/*wire=*/13, "TROJAN_UNLEASHED", "Trojan Unleashed",
     "Have a pet defect into the Trojan family mid-evolution. Unlocks the line.", "ICON_ACH_TROJAN_UNLEASHED",
     AchSeries::Event, /*goal=*/0, nullptr, 0, {bits(400), item("commend_cache")}},
    // The Worm line's unlock, and the second row (with TROJAN_UNLEASHED above) that a
    // line-select gate reads rather than a 'Pedia page. Fires from Game::archStoreActive
    // the moment a freeze leaves the rack holding two of one species: the player has
    // replicated something, which is the only credential the replication line asks for.
    // Sticky by construction: it is an earned bit, so releasing one of the pair later
    // cannot take the line back off the menu.
    {/*wire=*/68, "SECOND_INSTANCE", "Second Instance",
     "Hold two of the same species in the ARCH rack at once. Unlocks the Worm line.",
     "ICON_ACH_SECOND_INSTANCE",
     AchSeries::Event, /*goal=*/0, nullptr, 0, {bits(200), item("sealed_cache_rare")}},
    // The mirror match. Both fighters resolve to one species, which is the one thing a
    // roster of distinct silhouettes is not supposed to be able to show you, so it
    // earns the line that is ABOUT being indistinguishable from something else.
    {/*wire=*/94, "HASH_COLLISION", "Hash Collision",
     "Face a pet of your own species, over the LINK or in the arena. "
     "Unlocks the Metamorphic line.", "ICON_ACH_HASH_COLLISION",
     AchSeries::Event, /*goal=*/0, nullptr, 0, {bits(200), item("sealed_cache_rare")}},
    {/*wire=*/14, "FIRST_DUEL", "Packet Exchange",
     "Fight another operator's pet over the LINK.", "ICON_ACH_FIRST_DUEL",
     AchSeries::Event, /*goal=*/0, nullptr, 0, {bits(60), item("sealed_cache_common")}},
    // The Backup Drive's three endings (Game::settleBackupDrive). One row per way the
    // fight can go after the drive is spent, so between them they cover every outcome
    // the player can actually watch: the save working and holding, the save working and
    // not being enough, and the save not working at all.
    {/*wire=*/60, "BACK_UP_AND_DRIVEN", "Back-Up & Driven",
     "Win a fight your pet only survived because a Backup Drive restored it.",
     "ICON_ACH_BACK_UP_AND_DRIVEN",
     AchSeries::Event, /*goal=*/0, nullptr, 0, {bits(150), item("sealed_cache_rare")}},
    {/*wire=*/61, "NEEDED_MORE_BACKUP", "Needed More Backup",
     "Lose a fight after a Backup Drive had already brought your pet back.",
     "ICON_ACH_NEEDED_MORE_BACKUP",
     AchSeries::Event, /*goal=*/0, nullptr, 0, {bits(60), item("sealed_cache_common")}},
    {/*wire=*/62, "SHATTERED_PLATTER", "Shattered Platter",
     "Go down so hard that a Backup Drive's restore couldn't lift your pet back up.",
     "ICON_ACH_SHATTERED_PLATTER",
     AchSeries::Event, /*goal=*/0, nullptr, 0, {bits(150), item("sealed_cache_rare")}},

    // Hidden: the 'Pedia masks the trigger, because working it out IS the achievement.
    {/*wire=*/9, "DEVTOOLS_INTRUDER", "DevTools Intruder",
     "????????", "ICON_ACH_DEVTOOLS_INTRUDER",
     AchSeries::Event, /*goal=*/0, nullptr, 0, {bits(150)}, /*hidden=*/true},

    // --- Generations & the roster --------------------------------------------------
    {/*wire=*/8, "GENERATION_X", "Generation X",
     "Raise {n} pets across lifecycles.", "ICON_ACH_GENERATION_X",
     AchSeries::PetsRaised, /*goal=*/10, nullptr, 0,
     {bits(150), item("sealed_cache_rare")}},
    {/*wire=*/15, "GENERATION_25", "Generation XXV",
     "Raise {n} pets across lifecycles.", "ICON_ACH_GENERATION_25",
     AchSeries::PetsRaised, /*goal=*/25, nullptr, 0,
     {bits(400), item("commend_cache")}},
    {/*wire=*/195, "GENERATION_50", "Generation L",
     "Raise {n} pets across lifecycles.", "ICON_ACH_GENERATION_50",
     AchSeries::PetsRaised, /*goal=*/50, nullptr, 0,
     {bits(600), item("commend_cache")}},
    {/*wire=*/16, "SPECIES_3", "Menagerie",
     "Raise {n} different species.", "ICON_ACH_SPECIES_3",
     AchSeries::SpeciesRaised, /*goal=*/3, nullptr, 0, {bits(25)}},
    {/*wire=*/17, "SPECIES_6", "Habitat Curator",
     "Raise {n} different species.", "ICON_ACH_SPECIES_6",
     AchSeries::SpeciesRaised, /*goal=*/6, nullptr, 0,
     {bits(60), item("sealed_cache_common")}},
    {/*wire=*/18, "SPECIES_12", "Taxonomist",
     "Raise {n} different species.", "ICON_ACH_SPECIES_12",
     AchSeries::SpeciesRaised, /*goal=*/12, nullptr, 0,
     {bits(150), item("sealed_cache_rare")}},
    // A whole line raised, rung by rung: kGoalAll counts over that line's own roster, so
    // adding a creature to a line re-opens its row instead of silently mis-stating it.
    {/*wire=*/5, "FULL_PEDIA_L1", "Full 'Pedia: L1",
     "Raise every one of the {n} creatures in the {key} line.", "ICON_ACH_FULL_PEDIA_L1",
     AchSeries::LineRaised, kGoalAll, "ransomware", 0,
     {bits(400), item("commend_cache")}},
    {/*wire=*/19, "FULL_LINE_PHISHING", "Full 'Pedia: Phish",
     "Raise every one of the {n} creatures in the {key} line.", "ICON_ACH_FULL_LINE_PHISHING",
     AchSeries::LineRaised, kGoalAll, "phishing", 0,
     {bits(400), item("commend_cache")}},
    {/*wire=*/20, "FULL_LINE_TROJAN", "Full 'Pedia: Trojan",
     "Raise every one of the {n} creatures in the {key} line.", "ICON_ACH_FULL_LINE_TROJAN",
     AchSeries::LineRaised, kGoalAll, "trojan", 0,
     {bits(400), item("commend_cache")}},
    // The Worm line reads the same as its three siblings, Rootgrub's Trojan divert
    // included: a divert is a chance taken at one boundary, not a road closed, so a
    // raise that loses Shenloop and Threadbore to it is a raise to do again. Exactly
    // what Phishlet's divert already means for the Phishing row above.
    {/*wire=*/93, "FULL_LINE_WORM", "Full 'Pedia: Worm",
     "Raise every one of the {n} creatures in the {key} line.", "ICON_ACH_FULL_LINE_WORM",
     AchSeries::LineRaised, kGoalAll, "worm", 0,
     {bits(400), item("commend_cache")}},

    // --- The DeepWeb Dive ---------------------------------------------------------
    // The device-wide ladder. Depth 8 and 64 are CONTENT GATES as well as badges (the
    // Phishing egg line, then Phishlet in its hatch pool): see content_achievements.h.
    {/*wire=*/10, "DEEPWEB_DEPTH_8", "Down the Rabbit Hole",
     "Reach depth {n} in a DeepWeb Dive. Unlocks the Phishing egg line.", "ICON_ACH_DEEPWEB_DEPTH_8",
     AchSeries::DeepWebDepth, /*goal=*/8, nullptr, 0, {bits(25)}},
    {/*wire=*/11, "DEEPWEB_DEPTH_64", "Deep Diver",
     "Reach depth {n} in a DeepWeb Dive.", "ICON_ACH_DEEPWEB_DEPTH_64",
     AchSeries::DeepWebDepth, /*goal=*/64, nullptr, 0,
     {bits(60), item("sealed_cache_common")}},
    {/*wire=*/12, "DEEPWEB_DEPTH_256", "Abyssal",
     "Reach depth {n} in a DeepWeb Dive.", "ICON_ACH_DEEPWEB_DEPTH_256",
     AchSeries::DeepWebDepth, /*goal=*/256, nullptr, 0,
     {bits(150), item("sealed_cache_rare")}},
    {/*wire=*/21, "DEEPWEB_DEPTH_512", "Bathypelagic",
     "Reach depth {n} in a DeepWeb Dive.", "ICON_ACH_DEEPWEB_DEPTH_512",
     AchSeries::DeepWebDepth, /*goal=*/512, nullptr, 0,
     {bits(250), item("sealed_cache_rare")}},
    {/*wire=*/22, "DEEPWEB_DEPTH_999", "Bottom of the Stack",
     "Reach depth {n} in a DeepWeb Dive.", "ICON_ACH_DEEPWEB_DEPTH_999",
     AchSeries::DeepWebDepth, /*goal=*/999, nullptr, 0,
     {bits(999), item("commend_cache")}},
    // Per-LINE depth: the same dive, credited to whichever line the diving pet belongs
    // to, so a deep run is worth repeating with a different family.
    {/*wire=*/23, "DEEP_LINE_RANSOMWARE", "Ransom Depths",
     "Reach depth {n} with a {key} pet.", "ICON_ACH_DEEP_LINE_RANSOMWARE",
     AchSeries::DeepWebDepthLine, /*goal=*/256, "ransomware", 0,
     {bits(250), item("sealed_cache_rare")}},
    {/*wire=*/24, "DEEP_LINE_PHISHING", "Phish Depths",
     "Reach depth {n} with a {key} pet.", "ICON_ACH_DEEP_LINE_PHISHING",
     AchSeries::DeepWebDepthLine, /*goal=*/256, "phishing", 0,
     {bits(250), item("sealed_cache_rare")}},
    {/*wire=*/25, "DEEP_LINE_TROJAN", "Trojan Depths",
     "Reach depth {n} with a {key} pet.", "ICON_ACH_DEEP_LINE_TROJAN",
     AchSeries::DeepWebDepthLine, /*goal=*/256, "trojan", 0,
     {bits(250), item("sealed_cache_rare")}},
    // ... and per-SPECIES, counted as a bench rather than a row each: every species keeps
    // its own deepest dive, and these ask how many of them got respectably deep.
    {/*wire=*/26, "DEEP_BENCH_3", "Deep Bench",
     "Take {n} different species to depth {p}.", "ICON_ACH_DEEP_BENCH_3",
     AchSeries::SpeciesAtDepth, /*goal=*/3, nullptr, /*param=*/64,
     {bits(150), item("sealed_cache_rare")}},
    {/*wire=*/27, "DEEP_BENCH_6", "Deeper Bench",
     "Take {n} different species to depth {p}.", "ICON_ACH_DEEP_BENCH_6",
     AchSeries::SpeciesAtDepth, /*goal=*/6, nullptr, /*param=*/64,
     {bits(400), item("commend_cache")}},

    // --- Bosses, areas & the bestiary ---------------------------------------------
    {/*wire=*/28, "BOSS_FIRST", "Root Access",
     "Defeat {n} boss.", "ICON_ACH_BOSS_FIRST",
     AchSeries::BossWins, /*goal=*/1, nullptr, 0, {bits(25)}},
    {/*wire=*/29, "BOSS_10", "Boss Sweep",
     "Defeat {n} bosses.", "ICON_ACH_BOSS_10",
     AchSeries::BossWins, /*goal=*/10, nullptr, 0,
     {bits(60), item("sealed_cache_common")}},
    {/*wire=*/30, "BOSS_25", "Privilege Escalated",
     "Defeat {n} bosses.", "ICON_ACH_BOSS_25",
     AchSeries::BossWins, /*goal=*/25, nullptr, 0,
     {bits(150), item("sealed_cache_rare")}},
    {/*wire=*/31, "BOSS_50", "Boss Rush",
     "Defeat {n} bosses.", "ICON_ACH_BOSS_50",
     AchSeries::BossWins, /*goal=*/50, nullptr, 0,
     {bits(250), item("sealed_cache_rare")}},
    {/*wire=*/32, "BOSS_100", "Boss Centurion",
     "Defeat {n} bosses.", "ICON_ACH_BOSS_100",
     AchSeries::BossWins, /*goal=*/100, nullptr, 0,
     {bits(400), item("commend_cache")}},
    // The first rung past five on any ladder, which is why its glyph's tally WRAPS
    // (tools/gen_ach_icons.py's tally) rather than squeezing a sixth mark in.
    {/*wire=*/193, "BOSS_250", "Domain Admin",
     "Defeat {n} bosses.", "ICON_ACH_BOSS_250",
     AchSeries::BossWins, /*goal=*/250, nullptr, 0,
     {bits(600), item("commend_cache")}},
    {/*wire=*/33, "SUBS_5", "Sector Sweeper",
     "Clear {n} sub-areas of the 'net.", "ICON_ACH_SUBS_5",
     AchSeries::SubAreasCleared, /*goal=*/5, nullptr, 0, {bits(25)}},
    {/*wire=*/34, "SUBS_10", "Cartographer",
     "Clear {n} sub-areas of the 'net.", "ICON_ACH_SUBS_10",
     AchSeries::SubAreasCleared, /*goal=*/10, nullptr, 0,
     {bits(60), item("sealed_cache_common")}},
    {/*wire=*/35, "SUBS_ALL", "Every Last Node",
     "Clear all {n} sub-areas of the 'net.", "ICON_ACH_SUBS_ALL",
     AchSeries::SubAreasCleared, kGoalAll, nullptr, 0,
     {bits(400), item("commend_cache")}},
    {/*wire=*/36, "AREA_FIRST", "Zone Cleared",
     "Beat the area boss of {n} area.", "ICON_ACH_AREA_FIRST",
     AchSeries::AreasCleared, /*goal=*/1, nullptr, 0,
     {bits(60), item("sealed_cache_common")}},
    {/*wire=*/37, "AREAS_ALL", "Net Runner",
     "Beat the area boss of all {n} areas.", "ICON_ACH_AREAS_ALL",
     AchSeries::AreasCleared, kGoalAll, nullptr, 0,
     {bits(400), item("commend_cache")}},
    {/*wire=*/38, "MALBEAST_3", "Beast Wrangler",
     "Defeat {n} different wild malbeasts.", "ICON_ACH_MALBEAST_3",
     AchSeries::MalbeastsDefeated, /*goal=*/3, nullptr, 0,
     {bits(60), item("sealed_cache_common")}},
    {/*wire=*/39, "MALBEAST_ALL", "Full Bestiary",
     "Defeat all {n} wild malbeasts.", "ICON_ACH_MALBEAST_ALL",
     AchSeries::MalbeastsDefeated, kGoalAll, nullptr, 0,
     {bits(400), item("commend_cache")}},

    // --- Cuisine & the collection -------------------------------------------------
    // "Held", not "eaten": the tally is written the moment an item reaches the bag, so a
    // food counts whether it was fed to the pet, banked, or cooked into something else.
    {/*wire=*/40, "CUISINE_3", "Taste Tester",
     "Get hold of {n} different foods.", "ICON_ACH_CUISINE_3",
     AchSeries::FoodsCollected, /*goal=*/3, nullptr, 0, {bits(25)}},
    {/*wire=*/41, "CUISINE_6", "Gourmand",
     "Get hold of {n} different foods.", "ICON_ACH_CUISINE_6",
     AchSeries::FoodsCollected, /*goal=*/6, nullptr, 0,
     {bits(60), item("sealed_cache_common")}},
    {/*wire=*/42, "CUISINE_ALL", "Full Buffet",
     "Get hold of all {n} foods, the cooked ones included.", "ICON_ACH_CUISINE_ALL",
     AchSeries::FoodsCollected, kGoalAll, nullptr, 0,
     {bits(400), item("commend_cache")}},
    // The two dishes nothing drops: the Merge Hub is the only way to hold one, so these
    // are the standouts of the cuisine group rather than another counting rung.
    {/*wire=*/43, "COOK_NOODLES", "Short Order Cook",
     "Cook Pwnzu-Patched Noodles at the Merge Hub.", "ICON_ACH_COOK_NOODLES",
     AchSeries::ItemCollected, /*goal=*/1, "pwnzu_patched_noodles", 0,
     {bits(150), item("sealed_cache_rare")}},
    {/*wire=*/44, "COOK_NACHOS", "Fully Stacked",
     "Cook Fully-Stacked Nachos at the Merge Hub.", "ICON_ACH_COOK_NACHOS",
     AchSeries::ItemCollected, /*goal=*/1, "fully_stacked_nachos", 0,
     {bits(150), item("sealed_cache_rare")}},
    // The rungs between "you have eaten a few things" and the whole shelf. The pantry is
    // now the biggest table in the game, so Taste Tester to Full Buffet without these is
    // three foods and then two hundred: a ladder with no middle is a ladder nobody
    // climbs. Each rung takes the ladder's own bowl and differs only in its tally, which
    // is how a reader sees this is one series getting more steps rather than four new
    // kinds of thing to recognise (tools/gen_ach_icons.py).
    {/*wire=*/82, "CUISINE_25", "Line Cook",
     "Get hold of {n} different foods.", "ICON_ACH_CUISINE_25",
     AchSeries::FoodsCollected, /*goal=*/25, nullptr, 0,
     {bits(120), item("sealed_cache_uncommon")}},
    {/*wire=*/83, "CUISINE_60", "Sous Chef",
     "Get hold of {n} different foods.", "ICON_ACH_CUISINE_60",
     AchSeries::FoodsCollected, /*goal=*/60, nullptr, 0,
     {bits(200), item("sealed_cache_rare")}},
    {/*wire=*/84, "CUISINE_120", "Head Chef",
     "Get hold of {n} different foods.", "ICON_ACH_CUISINE_120",
     AchSeries::FoodsCollected, /*goal=*/120, nullptr, 0,
     {bits(300), item("sealed_cache_epic")}},

    // --- What ONE PET got through -------------------------------------------------
    // The per-pet halves of the collection, and the rows STAT's FOODS and MOVES pages
    // exist to steer (core/ui/collect_screen.h). CUISINE above counts dishes the DEVICE
    // has ever held: a shelf that only grows; these count what the creature in front of
    // you has actually eaten and learned, and a new egg starts both at nothing. That is
    // the point of them: the operator's collection is a lifetime, a pet's is a raising.
    {/*wire=*/157, "PALATE_10", "Clean Plate",
     "Feed one pet {n} different dishes.", "ICON_ACH_PALATE_10",
     AchSeries::PetFoodsEaten, /*goal=*/10, nullptr, 0,
     {bits(80), item("sealed_cache_common")}},
    {/*wire=*/158, "PALATE_30", "Big Eater",
     "Feed one pet {n} different dishes.", "ICON_ACH_PALATE_30",
     AchSeries::PetFoodsEaten, /*goal=*/30, nullptr, 0,
     {bits(180), item("sealed_cache_uncommon")}},
    {/*wire=*/159, "PALATE_75", "Connoisseur",
     "Feed one pet {n} different dishes.", "ICON_ACH_PALATE_75",
     AchSeries::PetFoodsEaten, /*goal=*/75, nullptr, 0,
     {bits(320), item("sealed_cache_rare")}},
    {/*wire=*/160, "PALATE_ALL", "Nothing Left",
     "Feed one pet every one of the {n} dishes.", "ICON_ACH_PALATE_ALL",
     AchSeries::PetFoodsEaten, kGoalAll, nullptr, 0,
     {bits(600), item("commend_cache")}},
    // Not a rung: every pet has one favourite among the Rare and Epic dishes, kept
    // secret until it is fed (core/model/pet_upgrades.h). Fired by Game::markFoodEaten.
    {/*wire=*/192, "FAVOURITE_FOOD", "Comfort Food",
     "Feed a pet its secret favourite dish.", "ICON_ACH_FAVOURITE_FOOD",
     AchSeries::Event, /*goal=*/0, nullptr, 0, {bits(150), item("sealed_cache_rare")}},

    // The move roster's own half. Fixed rungs rather than kGoalAll for the reason its
    // series states (content_achievements.h): a pet can only ever learn its own line's
    // moves plus the common pool, so "all of them" is a number no creature can reach.
    {/*wire=*/161, "REPERTOIRE_10", "Quick Study",
     "Teach one pet {n} different moves.", "ICON_ACH_REPERTOIRE_10",
     AchSeries::PetMovesKnown, /*goal=*/10, nullptr, 0,
     {bits(100), item("sealed_cache_common")}},
    {/*wire=*/162, "REPERTOIRE_25", "Well Drilled",
     "Teach one pet {n} different moves.", "ICON_ACH_REPERTOIRE_25",
     AchSeries::PetMovesKnown, /*goal=*/25, nullptr, 0,
     {bits(240), item("sealed_cache_rare")}},
    {/*wire=*/163, "REPERTOIRE_50", "Whole Playbook",
     "Teach one pet {n} different moves.", "ICON_ACH_REPERTOIRE_50",
     AchSeries::PetMovesKnown, /*goal=*/50, nullptr, 0,
     {bits(500), item("sealed_cache_epic")}},

    // What a player actually climbs: not dishes HELD but methods KNOWN. Every rung here
    // is a Decryptogram somebody cracked, since no shop sells a recipe at any price, so
    // this series is the one place the board's whole prize ladder is measured back.
    {/*wire=*/85, "RECIPES_1", "First Method",
     "Learn your first Merge Hub recipe.", "ICON_ACH_RECIPES_1",
     AchSeries::RecipesKnown, /*goal=*/1, nullptr, 0, {bits(50)}},
    {/*wire=*/86, "RECIPES_10", "Working Kitchen",
     "Know {n} Merge Hub recipes.", "ICON_ACH_RECIPES_10",
     AchSeries::RecipesKnown, /*goal=*/10, nullptr, 0,
     {bits(150), item("sealed_cache_uncommon")}},
    {/*wire=*/87, "RECIPES_30", "The Book",
     "Know {n} Merge Hub recipes.", "ICON_ACH_RECIPES_30",
     AchSeries::RecipesKnown, /*goal=*/30, nullptr, 0,
     {bits(300), item("sealed_cache_rare")}},
    {/*wire=*/88, "RECIPES_60", "Brigade",
     "Know {n} Merge Hub recipes.", "ICON_ACH_RECIPES_60",
     AchSeries::RecipesKnown, /*goal=*/60, nullptr, 0,
     {bits(500), item("sealed_cache_epic")}},
    {/*wire=*/89, "RECIPES_ALL", "Every Method",
     "Learn all {n} Merge Hub recipes.", "ICON_ACH_RECIPES_ALL",
     AchSeries::RecipesKnown, kGoalAll, nullptr, 0,
     {bits(800), item("commend_cache")}},

    // Three dishes worth their own row, for what cooking one PROVES rather than for the
    // plate: Tiramisudo is the only food that permanently upgrades the pet, Portridge is
    // the method that changes nothing, and Recursive Turducken wants three of one bird.
    {/*wire=*/90, "COOK_TIRAMISUDO", "Ask It Nicely",
     "Cook a Tiramisudo at the Merge Hub.", "ICON_ACH_COOK_TIRAMISUDO",
     AchSeries::ItemCollected, /*goal=*/1, "tiramisudo", 0,
     {bits(250), item("sealed_cache_rare")}},
    {/*wire=*/91, "COOK_PORTRIDGE", "Runs Anywhere",
     "Cook a Portridge, and change absolutely nothing.", "ICON_ACH_COOK_PORTRIDGE",
     AchSeries::ItemCollected, /*goal=*/1, "portridge", 0, {bits(75)}},
    {/*wire=*/92, "COOK_TURDUCKEN", "Base Case",
     "Cook a Recursive Turducken at the Merge Hub.", "ICON_ACH_COOK_TURDUCKEN",
     AchSeries::ItemCollected, /*goal=*/1, "recursive_turducken", 0,
     {bits(250), item("sealed_cache_rare")}},
    // The rest of the EPIC tier, one row per dish. They pay what Tiramisudo's row pays
    // because they are the same achievement (you got a permanent upgrade onto a pet),
    // and a set that pays unevenly reads as a ranking of the stats, which these are not.
    // Each wears its own dish (tools/gen_ach_icons.py): a plate the operator has already
    // learned to recognise in the bag is the fastest thing to recognise on the board.
    {/*wire=*/136, "COOK_ESCALOPE", "Run of the Kitchen",
     "Cook a Privilege Escalope at the Merge Hub.", "ICON_ACH_COOK_ESCALOPE",
     AchSeries::ItemCollected, /*goal=*/1, "privilege_escalope", 0,
     {bits(250), item("sealed_cache_rare")}},
    {/*wire=*/137, "COOK_SPARE_RIBS", "Redundant Array",
     "Cook a rack of Spare RIBs at the Merge Hub.", "ICON_ACH_COOK_SPARE_RIBS",
     AchSeries::ItemCollected, /*goal=*/1, "spare_ribs", 0,
     {bits(250), item("sealed_cache_rare")}},
    {/*wire=*/138, "COOK_RACELETTE", "First to the Pan",
     "Cook a Racelette at the Merge Hub.", "ICON_ACH_COOK_RACELETTE",
     AchSeries::ItemCollected, /*goal=*/1, "racelette", 0,
     {bits(250), item("sealed_cache_rare")}},
    {/*wire=*/139, "COOK_OVERFLOAT", "Off By One Glass",
     "Cook a Buffer Overfloat at the Merge Hub.", "ICON_ACH_COOK_OVERFLOAT",
     AchSeries::ItemCollected, /*goal=*/1, "buffer_overfloat", 0,
     {bits(250), item("sealed_cache_rare")}},
    {/*wire=*/140, "COOK_PROFILEROLE", "Where It Went",
     "Cook a Profilerole at the Merge Hub.", "ICON_ACH_COOK_PROFILEROLE",
     AchSeries::ItemCollected, /*goal=*/1, "profilerole", 0,
     {bits(250), item("sealed_cache_rare")}},

    // Rarity as a whole: the standout for the item collection.
    {/*wire=*/45, "COLLECT_RARE", "Rare Collector",
     "Get hold of all {n} Rare items.", "ICON_ACH_COLLECT_RARE",
     AchSeries::RarityCollected, kGoalAll, nullptr, kRarityRare,
     {bits(250), item("sealed_cache_rare")}},
    {/*wire=*/46, "COLLECT_EPIC", "Epic Collector",
     "Get hold of all {n} Epic items.", "ICON_ACH_COLLECT_EPIC",
     AchSeries::RarityCollected, kGoalAll, nullptr, kRarityEpic,
     {bits(400), item("commend_cache")}},

    // --- The rig ------------------------------------------------------------------
    {/*wire=*/47, "RIG_FIRST", "First Upgrade",
     "Buy {n} rig upgrade from the Hacker SHOP.", "ICON_ACH_RIG_FIRST",
     AchSeries::RigRowsOwned, /*goal=*/1, nullptr, 0, {bits(25)}},
    {/*wire=*/48, "RIG_5", "Rig Builder",
     "Own {n} different rig upgrades.", "ICON_ACH_RIG_5",
     AchSeries::RigRowsOwned, /*goal=*/5, nullptr, 0,
     {bits(60), item("sealed_cache_common")}},
    {/*wire=*/49, "RIG_10", "Overclocked Rig",
     "Own {n} different rig upgrades.", "ICON_ACH_RIG_10",
     AchSeries::RigRowsOwned, /*goal=*/10, nullptr, 0,
     {bits(150), item("sealed_cache_rare")}},
    {/*wire=*/50, "RIG_ALL", "Full Rig",
     "Own at least one level of all {n} rig upgrades.", "ICON_ACH_RIG_ALL",
     AchSeries::RigRowsOwned, kGoalAll, nullptr, 0,
     {bits(400), item("commend_cache")}},
    // Bandwidth is uncapped, so it sits outside this one by design: see RigCappedLevels.
    {/*wire=*/51, "RIG_MAXED", "Maxed Out",
     "Buy all {n} capped rig upgrade levels there are.", "ICON_ACH_RIG_MAXED",
     AchSeries::RigCappedLevels, kGoalAll, nullptr, 0,
     {bits(999), item("commend_cache")}},

    // --- The radio ----------------------------------------------------------------
    {/*wire=*/52, "NETS_10", "Wardriver",
     "Resolve {n} unique Wi-Fi networks on the walk.", "ICON_ACH_NETS_10",
     AchSeries::NetworksSeen, /*goal=*/10, nullptr, 0, {bits(25)}},
    {/*wire=*/53, "NETS_50", "Signal Hunter",
     "Resolve {n} unique Wi-Fi networks on the walk.", "ICON_ACH_NETS_50",
     AchSeries::NetworksSeen, /*goal=*/50, nullptr, 0,
     {bits(60), item("sealed_cache_common")}},
    {/*wire=*/54, "NETS_100", "Spectrum Mapper",
     "Resolve {n} unique Wi-Fi networks on the walk.", "ICON_ACH_NETS_100",
     AchSeries::NetworksSeen, /*goal=*/100, nullptr, 0,
     {bits(150), item("sealed_cache_rare")}},
    {/*wire=*/55, "NETS_290", "Airwave Authority",
     "Resolve {n} unique Wi-Fi networks on the walk.", "ICON_ACH_NETS_290",
     AchSeries::NetworksSeen, /*goal=*/290, nullptr, 0,
     {bits(400), item("commend_cache")}},
    {/*wire=*/56, "SHAKE_1", "First Handshake",
     "Capture {n} unique WPA handshake in Audit mode.", "ICON_ACH_SHAKE_1",
     AchSeries::Handshakes, /*goal=*/1, nullptr, 0, {bits(25)}},
    {/*wire=*/57, "SHAKE_10", "Handshake Habit",
     "Capture {n} unique WPA handshakes in Audit mode.", "ICON_ACH_SHAKE_10",
     AchSeries::Handshakes, /*goal=*/10, nullptr, 0,
     {bits(60), item("sealed_cache_common")}},
    {/*wire=*/58, "SHAKE_50", "Handshake Hoarder",
     "Capture {n} unique WPA handshakes in Audit mode.", "ICON_ACH_SHAKE_50",
     AchSeries::Handshakes, /*goal=*/50, nullptr, 0,
     {bits(400), item("commend_cache")}},
    {/*wire=*/197, "SHAKE_250", "EAPOL Archivist",
     "Capture {n} unique WPA handshakes in Audit mode.", "ICON_ACH_SHAKE_250",
     AchSeries::Handshakes, /*goal=*/250, nullptr, 0,
     {bits(600), item("commend_cache")}},

    // --- The FIREWALL, played in MAINT ----------------------------------------------
    // Rows a player practises their way to rather than grinds (core/model/stacker.h).
    // Keyed on the board, never on the process it was played for, since which process
    // plays it is content (content_arcade.h). The ladder counts held lines; the two
    // below it read the hand the line was held with, which is the whole difficulty
    // curve in one number.
    {/*wire=*/63, "DEFRAG_BY_HAND", "Stacked by Hand",
     "Hold {n} FIREWALL line by hand in MAINT.", "ICON_ACH_DEFRAG_BY_HAND",
     AchSeries::StackerWins, /*goal=*/1, nullptr, 0, {bits(25)}},
    {/*wire=*/64, "STACK_10", "Sector Stacker",
     "Hold {n} FIREWALL lines by hand in MAINT.", "ICON_ACH_STACK_10",
     AchSeries::StackerWins, /*goal=*/10, nullptr, 0,
     {bits(60), item("sealed_cache_common")}},
    {/*wire=*/65, "STACK_50", "Contiguous",
     "Hold {n} FIREWALL lines by hand in MAINT.", "ICON_ACH_STACK_50",
     AchSeries::StackerWins, /*goal=*/50, nullptr, 0,
     {bits(250), item("sealed_cache_rare")}},
    // Holding the line having never once let a block fall past a wall, every lock
    // perfect against the drop. Priced as a capstone because it is one:
    // no amount of playing makes it likelier, only getting better at it does.
    {/*wire=*/66, "PERFECT_DEFRAG", "Airtight",
     "Hold a FIREWALL line without losing a block from hand.", "ICON_ACH_PERFECT_DEFRAG",
     AchSeries::Event, /*goal=*/0, nullptr, 0, {bits(400), item("commend_cache")}},
    {/*wire=*/67, "HANGING_BY_A_BIT", "Hanging by a Bit",
     "Hold a FIREWALL line with a single block left in hand.", "ICON_ACH_HANGING_BY_A_BIT",
     AchSeries::Event, /*goal=*/0, nullptr, 0, {bits(150), item("sealed_cache_rare")}},

    // --- The GAMES arcade ----------------------------------------------------------
    // Counted off the cabinets' own tallies (content_arcade.h), so every cabinet feeds
    // the same three ladders and a new one needs no row here. The arcade pays for the
    // attempt, and so do these: the plays ladder is the long one, and the losses row
    // exists so a run of bad luck is still going somewhere.
    {/*wire=*/75, "ARCADE_FIRST", "Insert Bit",
     "Finish {n} run in the GAMES arcade.", "ICON_ACH_ARCADE_FIRST",
     AchSeries::ArcadePlays, /*goal=*/1, nullptr, 0, {bits(25)}},
    {/*wire=*/76, "ARCADE_25", "Idle Cycles",
     "Finish {n} runs in the GAMES arcade.", "ICON_ACH_ARCADE_25",
     AchSeries::ArcadePlays, /*goal=*/25, nullptr, 0,
     {bits(60), item("sealed_cache_common")}},
    {/*wire=*/77, "ARCADE_100", "Thrashing",
     "Finish {n} runs in the GAMES arcade.", "ICON_ACH_ARCADE_100",
     AchSeries::ArcadePlays, /*goal=*/100, nullptr, 0,
     {bits(250), item("sealed_cache_rare")}},
    {/*wire=*/78, "ARCADE_WINS_10", "High Score",
     "Win {n} arcade runs.", "ICON_ACH_ARCADE_WINS_10",
     AchSeries::ArcadeWins, /*goal=*/10, nullptr, 0,
     {bits(60), item("sealed_cache_common")}},
    // Losing is a tally too, and it is the one a bad player fills fastest, which is
    // exactly why it pays: the arcade should never be a place effort goes nowhere.
    {/*wire=*/79, "SUNK_COST", "Sunk Cost",
     "Come away from {n} arcade runs without a win.", "ICON_ACH_SUNK_COST",
     AchSeries::ArcadeLosses, /*goal=*/25, nullptr, 0,
     {bits(60), item("sealed_cache_common")}},
    // Cabinet-specific, keyed on the row's own id: the arcade Stacker, not the AV
    // board played in MAINT, which has its own rows above.
    {/*wire=*/80, "TOWER_OF_FRAGGLE", "Tower of Fraggle",
     "Hold the line at the FIREWALL cabinet in the GAMES arcade.", "ICON_ACH_TOWER_OF_FRAGGLE",
     AchSeries::ArcadeCabinetWins, /*goal=*/1, "stacker", 0,
     {bits(60), item("sealed_cache_common")}},
    // Hidden: the joke only lands if the player wasn't aiming for it.
    {/*wire=*/81, "STACK_OVERFLOW", "Stack Overflow",
     "Let a FIREWALL breach over a single course.", "ICON_ACH_STACK_OVERFLOW",
     AchSeries::Event, /*goal=*/0, nullptr, 0, {bits(40)}, /*hidden=*/true},
    // The two ENDLESS cabinets, which are the only rows on the board that ask HOW FAR
    // rather than how often. Both goals sit well past the till's win line: passing that
    // is what the wins ladder already counts, so a high-score row that landed on the
    // same run would be paying twice for one thing. These are for the run after that.
    {/*wire=*/95, "DEEP_COVER", "Deep Cover",
     "Reach {n} passes in one CHROMATOPHORE cabinet run.", "ICON_ACH_DEEP_COVER",
     AchSeries::ArcadeCabinetBest, /*goal=*/20, "chroma", 0,
     {bits(150), item("sealed_cache_rare")}},
    {/*wire=*/96, "BUFFER_GLUTTON", "Buffer Glutton",
     "Eat {n} bytes in one ISOLATION PROTOCOL cabinet run.", "ICON_ACH_BUFFER_GLUTTON",
     AchSeries::ArcadeCabinetBest, /*goal=*/60, "isolation", 0,
     {bits(150), item("sealed_cache_rare")}},

    // --- The wallet ---------------------------------------------------------------
    {/*wire=*/6, "BIT_BARON", "Bit Baron",
     "Hold {n} Bits at once.", "ICON_ACH_BIT_BARON",
     AchSeries::BitsHeld, /*goal=*/10000, nullptr, 0,
     {bits(150), item("sealed_cache_rare")}},
    {/*wire=*/59, "BITS_50K", "Bit Tycoon",
     "Hold {n} Bits at once.", "ICON_ACH_BITS_50K",
     AchSeries::BitsHeld, /*goal=*/50000, nullptr, 0,
     {bits(400), item("commend_cache")}},
    {/*wire=*/198, "BITS_250K", "Bit Magnate",
     "Hold {n} Bits at once.", "ICON_ACH_BITS_250K",
     AchSeries::BitsHeld, /*goal=*/250000, nullptr, 0,
     {bits(600), item("commend_cache")}},

    // --- ROCK THE DOCK ------------------------------------------------------------
    // The arena in The Pirate Bayou (content_tournament.h), and the only place the pet
    // fights PETWARE rather than a malbeast. The tally counts BRACKETS, not matches:
    // the format is single elimination, so a run either ends in the title or ends, and
    // "took a bracket without dropping a match" would be this ladder's first rung
    // wearing a second name. The two rows under it ask the question the tally cannot
    // (what the bracket was taken WITH), and both are read at the purse, off state the
    // run already has (see ach::kDockUnderdog).
    //
    // Priced a rung above the equivalent boss row throughout: an entrant carries a real
    // kit, real mods, a real stat spread and an Exploit it fires on its own trigger, so
    // three of them in a row is not the same afternoon as three bosses.
    //
    // The three rungs share the dock MOTIF and differ by their tally, which is the
    // grammar every ladder on this board follows (tools/gen_ach_icons.py): one glyph
    // per row, countable before it is read.
    {/*wire=*/98, "DOCK_FIRST", "Took the Dock",
     "Take {n} ROCK THE DOCK bracket.", "ICON_ACH_DOCK_FIRST",
     AchSeries::TourneyWins, /*goal=*/1, nullptr, 0,
     {bits(150), item("sealed_cache_rare")}},
    {/*wire=*/99, "DOCK_5", "Dock Regular",
     "Take {n} ROCK THE DOCK brackets.", "ICON_ACH_DOCK_5",
     AchSeries::TourneyWins, /*goal=*/5, nullptr, 0,
     {bits(250), item("sealed_cache_rare")}},
    {/*wire=*/100, "DOCK_25", "Harbourmaster",
     "Take {n} ROCK THE DOCK brackets.", "ICON_ACH_DOCK_25",
     AchSeries::TourneyWins, /*goal=*/25, nullptr, 0,
     {bits(400), item("commend_cache")}},
    {/*wire=*/101, "DOCK_UNDERDOG", "Underdog",
     "Take the bracket against a higher-level operator in the final.",
     "ICON_ACH_DOCK_UNDERDOG",
     AchSeries::Event, /*goal=*/0, nullptr, 0, {bits(150), item("sealed_cache_rare")}},
    // A capstone, and priced as one: entrant stage follows entrant level, so the top of
    // a bracket is Daemon country by construction. Arriving there without being one is
    // the kit and the reads doing the work.
    {/*wire=*/102, "DOCK_PUNCHING_UP", "Punching Up",
     "Take the bracket with a pet that has not reached Daemon.",
     "ICON_ACH_DOCK_PUNCHING_UP",
     AchSeries::Event, /*goal=*/0, nullptr, 0, {bits(400), item("commend_cache")}},

    // --- The LINK duel ------------------------------------------------------------
    // FIRST_DUEL above counts the MEETING and fires when a duel starts; these count the
    // verdict. Two rows over one event on purpose: a duel that desyncs or is walked out
    // of was still a duel fought, and it still shouldn't count as one won. Their glyph
    // draws the ENDING (one fighter standing, one toppled) where FIRST_DUEL's draws the
    // exchange, so the pair read apart at a glance.
    {/*wire=*/103, "DUEL_WIN_1", "Ack",
     "Win {n} duel over the LINK.", "ICON_ACH_DUEL_WIN_1",
     AchSeries::PvpWins, /*goal=*/1, nullptr, 0,
     {bits(60), item("sealed_cache_common")}},
    {/*wire=*/104, "DUEL_WIN_10", "Packet Loss",
     "Win {n} duels over the LINK.", "ICON_ACH_DUEL_WIN_10",
     AchSeries::PvpWins, /*goal=*/10, nullptr, 0,
     {bits(150), item("sealed_cache_rare")}},
    {/*wire=*/105, "DUEL_WIN_50", "Uplink Dominant",
     "Win {n} duels over the LINK.", "ICON_ACH_DUEL_WIN_50",
     AchSeries::PvpWins, /*goal=*/50, nullptr, 0,
     {bits(400), item("commend_cache")}},
    {/*wire=*/196, "DUEL_WIN_250", "Backbone",
     "Win {n} duels over the LINK.", "ICON_ACH_DUEL_WIN_250",
     AchSeries::PvpWins, /*goal=*/250, nullptr, 0,
     {bits(600), item("commend_cache")}},

    // --- The handshake CTF --------------------------------------------------------
    {/*wire=*/204, "FLAG_TAKE_1", "Yoink",
     "Take {n} handshake flag off another operator.", "ICON_ACH_FLAG_TAKE_1",
     AchSeries::FlagsTaken, /*goal=*/1, nullptr, 0,
     {bits(60), item("sealed_cache_common")}},
    {/*wire=*/205, "FLAG_TAKE_10", "Man in the Middle",
     "Take {n} handshake flags off another operator.", "ICON_ACH_FLAG_TAKE_10",
     AchSeries::FlagsTaken, /*goal=*/10, nullptr, 0,
     {bits(150), item("sealed_cache_rare")}},
    {/*wire=*/206, "FLAG_TAKE_50", "Session Hijacker",
     "Take {n} handshake flags off another operator.", "ICON_ACH_FLAG_TAKE_50",
     AchSeries::FlagsTaken, /*goal=*/50, nullptr, 0,
     {bits(400), item("commend_cache")}},
    {/*wire=*/207, "FLAG_DEFEND_1", "Access Denied",
     "Keep {n} handshake flag from a challenger.", "ICON_ACH_FLAG_DEFEND_1",
     AchSeries::FlagsDefended, /*goal=*/1, nullptr, 0,
     {bits(60), item("sealed_cache_common")}},
    {/*wire=*/208, "FLAG_DEFEND_10", "Hardened Target",
     "Keep {n} handshake flags from a challenger.", "ICON_ACH_FLAG_DEFEND_10",
     AchSeries::FlagsDefended, /*goal=*/10, nullptr, 0,
     {bits(150), item("sealed_cache_rare")}},
    {/*wire=*/209, "FLAG_DEFEND_50", "Zero Trust",
     "Keep {n} handshake flags from a challenger.", "ICON_ACH_FLAG_DEFEND_50",
     AchSeries::FlagsDefended, /*goal=*/50, nullptr, 0,
     {bits(400), item("commend_cache")}},
    {/*wire=*/210, "FLAG_HOLD_1", "Keep-Alive",
     "Hold {n} handshake flag until the window runs out.", "ICON_ACH_FLAG_HOLD_1",
     AchSeries::FlagsHeld, /*goal=*/1, nullptr, 0,
     {bits(60), item("sealed_cache_common")}},
    {/*wire=*/211, "FLAG_HOLD_10", "Sticky Session",
     "Hold {n} handshake flags until the window runs out.", "ICON_ACH_FLAG_HOLD_10",
     AchSeries::FlagsHeld, /*goal=*/10, nullptr, 0,
     {bits(150), item("sealed_cache_rare")}},
    {/*wire=*/212, "FLAG_HOLD_50", "Five Nines",
     "Hold {n} handshake flags until the window runs out.", "ICON_ACH_FLAG_HOLD_50",
     AchSeries::FlagsHeld, /*goal=*/50, nullptr, 0,
     {bits(400), item("commend_cache")}},

    // --- The MERGE HUB's stove ----------------------------------------------------
    // The third axis on the kitchen, beside dishes HELD (CUISINE) and methods KNOWN
    // (RECIPES): dishes actually COOKED. Knowing a method is one Decryptogram cracked
    // and never happens again; cooking is what the player does with it afterwards, and
    // nothing was counting it.
    {/*wire=*/106, "SERVICE_1", "Mise en Place",
     "Cook {n} dish at the MERGE HUB.", "ICON_ACH_SERVICE_1",
     AchSeries::MergesCooked, /*goal=*/1, nullptr, 0, {bits(25)}},
    {/*wire=*/107, "SERVICE_25", "Dinner Service",
     "Cook {n} dishes at the MERGE HUB.", "ICON_ACH_SERVICE_25",
     AchSeries::MergesCooked, /*goal=*/25, nullptr, 0,
     {bits(60), item("sealed_cache_common")}},
    {/*wire=*/108, "SERVICE_100", "The Pass",
     "Cook {n} dishes at the MERGE HUB.", "ICON_ACH_SERVICE_100",
     AchSeries::MergesCooked, /*goal=*/100, nullptr, 0,
     {bits(250), item("sealed_cache_rare")}},

    // --- The DECRYPTOGRAM board ---------------------------------------------------
    // The VAULT's quote board, which until now was the one whole subsystem the
    // achievement table said nothing about: despite gating both a Rig Shop-free recipe
    // economy and the arcade's cryptogram cabinet. kGoalAll counts over the shipped
    // quote roster, so the capstone grows with the pool rather than mis-stating it.
    {/*wire=*/109, "QUOTES_1", "First Crack",
     "Solve {n} Decryptogram.", "ICON_ACH_QUOTES_1",
     AchSeries::QuotesSolved, /*goal=*/1, nullptr, 0, {bits(25)}},
    {/*wire=*/110, "QUOTES_10", "Cryptanalyst",
     "Solve {n} Decryptograms.", "ICON_ACH_QUOTES_10",
     AchSeries::QuotesSolved, /*goal=*/10, nullptr, 0,
     {bits(60), item("sealed_cache_common")}},
    {/*wire=*/111, "QUOTES_50", "Known Plaintext",
     "Solve {n} Decryptograms.", "ICON_ACH_QUOTES_50",
     AchSeries::QuotesSolved, /*goal=*/50, nullptr, 0,
     {bits(250), item("sealed_cache_rare")}},
    {/*wire=*/112, "QUOTES_ALL", "Full Disclosure",
     "Solve all {n} Decryptograms.", "ICON_ACH_QUOTES_ALL",
     AchSeries::QuotesSolved, kGoalAll, nullptr, 0,
     {bits(400), item("commend_cache")}},

    // --- Titles, crew & the other operators ---------------------------------------
    // A Title is a cleared area's receipt, so its glyph is the receipt (a medal on its
    // ribbon), rather than the zone. Drawn apart from the AREA rows on purpose: the two
    // are earned by one act and would otherwise be one picture under two names.
    {/*wire=*/113, "TITLE_FIRST", "Titled",
     "Earn {n} zone Title.", "ICON_ACH_TITLE_FIRST",
     AchSeries::TitlesUnlocked, /*goal=*/1, nullptr, 0, {bits(25)}},
    {/*wire=*/114, "TITLES_ALL", "Fully Decorated",
     "Earn all {n} zone Titles.", "ICON_ACH_TITLES_ALL",
     AchSeries::TitlesUnlocked, kGoalAll, nullptr, 0,
     {bits(400), item("commend_cache")}},
    // Operators MET over the radio. The peer ledger, which is a different set from the
    // ones duelled: meeting is passive and costs neither side a consent they haven't
    // already given. Its glyph is the PEERS slot's own read (a bus with operators
    // hanging off it), not the wifi arcs the NETS ladder wears: what is counted here
    // is who was heard, not what was walked past.
    {/*wire=*/115, "PEERS_1", "Not Alone",
     "Meet {n} other operator over the radio.", "ICON_ACH_PEERS_1",
     AchSeries::PeersMet, /*goal=*/1, nullptr, 0, {bits(25)}},
    {/*wire=*/116, "PEERS_10", "Local Traffic",
     "Meet {n} other operators over the radio.", "ICON_ACH_PEERS_10",
     AchSeries::PeersMet, /*goal=*/10, nullptr, 0,
     {bits(60), item("sealed_cache_common")}},
    {/*wire=*/117, "PEERS_50", "Peer Reviewed",
     "Meet {n} other operators over the radio.", "ICON_ACH_PEERS_50",
     AchSeries::PeersMet, /*goal=*/50, nullptr, 0,
     {bits(400), item("commend_cache")}},
    {/*wire=*/118, "CREW_ENLISTED", "Enlisted",
     "Take a side and enlist in a crew.", "ICON_ACH_CREW_ENLISTED",
     AchSeries::Event, /*goal=*/0, nullptr, 0, {bits(60), item("sealed_cache_common")}},

    // --- The bestiary's third axis: SEEN ------------------------------------------
    // Beside SpeciesRaised (what you brought up) and MalbeastsDefeated (what you beat),
    // this is what you have merely LAID EYES ON. Moved by a duel or an arena entrant
    // as well as by raising. The widest of the three by
    // construction: a device can meet far more of the roster than it will ever raise,
    // which is exactly why the capstone here is worth less than FULL_ROSTER below.
    {/*wire=*/119, "SEEN_12", "Field Notes",
     "Lay eyes on {n} different species.", "ICON_ACH_SEEN_12",
     AchSeries::SpeciesSeen, /*goal=*/12, nullptr, 0,
     {bits(60), item("sealed_cache_common")}},
    {/*wire=*/120, "SEEN_ALL", "Full Sightings",
     "Lay eyes on all {n} species.", "ICON_ACH_SEEN_ALL",
     AchSeries::SpeciesSeen, kGoalAll, nullptr, 0,
     {bits(250), item("sealed_cache_rare")}},
    // ...and the raised roster's own capstone, which SPECIES_12 above stopped short of.
    // Priced above SEEN_ALL: raising one is the whole lifecycle, seeing one is a glance.
    {/*wire=*/121, "SPECIES_ALL", "Full Roster",
     "Raise all {n} species.", "ICON_ACH_SPECIES_ALL",
     AchSeries::SpeciesRaised, kGoalAll, nullptr, 0,
     {bits(400), item("commend_cache")}},

    // --- The ARCH rack and the walk -----------------------------------------------
    // Pets held FROZEN at once. Fixed rungs rather than kGoalAll: the rack's ceiling is
    // a rig upgrade, so it is player state, and achievementSeriesTotal has to stay pure
    // (game_achievements.h). Drawn as the rack FILLING, where SECOND_INSTANCE beside it
    // draws a pair: that row is about two of one thing, this ladder is about how many.
    {/*wire=*/122, "RACK_3", "Rack Mounted",
     "Hold {n} pets in the ARCH rack at once.", "ICON_ACH_RACK_3",
     AchSeries::RackHeld, /*goal=*/3, nullptr, 0,
     {bits(60), item("sealed_cache_common")}},
    {/*wire=*/123, "RACK_6", "Server Room",
     "Hold {n} pets in the ARCH rack at once.", "ICON_ACH_RACK_6",
     AchSeries::RackHeld, /*goal=*/6, nullptr, 0,
     {bits(250), item("sealed_cache_rare")}},
    // Distance walked, which every other explore row measures a RESULT of (a boss, a
    // sub-area, a network) and none of them measures directly.
    {/*wire=*/124, "STEPS_1K", "Legwork",
     "Take {n} steps on the 'net.", "ICON_ACH_STEPS_1K",
     AchSeries::StepsWalked, /*goal=*/1000, nullptr, 0, {bits(25)}},
    {/*wire=*/125, "STEPS_10K", "Long Haul",
     "Take {n} steps on the 'net.", "ICON_ACH_STEPS_10K",
     AchSeries::StepsWalked, /*goal=*/10000, nullptr, 0,
     {bits(60), item("sealed_cache_common")}},
    {/*wire=*/126, "STEPS_100K", "Marathon",
     "Take {n} steps on the 'net.", "ICON_ACH_STEPS_100K",
     AchSeries::StepsWalked, /*goal=*/100000, nullptr, 0,
     {bits(250), item("sealed_cache_rare")}},
    {/*wire=*/194, "STEPS_500K", "Sneakernet",
     "Take {n} steps on the 'net.", "ICON_ACH_STEPS_500K",
     AchSeries::StepsWalked, /*goal=*/500000, nullptr, 0,
     {bits(400), item("commend_cache")}},

    // --- The arcade's remaining cabinets ------------------------------------------
    // ArcadeCabinetWins already existed and already had a tally being written for every
    // cabinet; only STACKER had claimed a row off it (TOWER_OF_FRAGGLE). These
    // are the other five, priced identically to it, each drawn as its own GAME's mark.
    // The shape TOWER_OF_FRAGGLE already set for a cabinet row, and the reason none of
    // them is a cabinet silhouette: at 20px the screen would be eight pixels across.
    {/*wire=*/127, "CAB_CLUTCH", "Phish Spotter",
     "Clear the SPOT THE PHISH cabinet in the GAMES arcade.", "ICON_ACH_CAB_CLUTCH",
     AchSeries::ArcadeCabinetWins, /*goal=*/1, "clutch", 0,
     {bits(60), item("sealed_cache_common")}},
    {/*wire=*/128, "CAB_ISOLATION", "Contained",
     "Clear the ISOLATION PROTOCOL cabinet in the GAMES arcade.", "ICON_ACH_CAB_ISOLATION",
     AchSeries::ArcadeCabinetWins, /*goal=*/1, "isolation", 0,
     {bits(60), item("sealed_cache_common")}},
    {/*wire=*/129, "CAB_DECRYPTION", "Key Breaker",
     "Clear the DISK DECRYPTION cabinet in the GAMES arcade.", "ICON_ACH_CAB_DECRYPTION",
     AchSeries::ArcadeCabinetWins, /*goal=*/1, "decryption", 0,
     {bits(60), item("sealed_cache_common")}},
    {/*wire=*/130, "CAB_CRYPTOGRAM", "Replay Value",
     "Clear the DECRYPTOGRAM cabinet in the GAMES arcade.", "ICON_ACH_CAB_CRYPTOGRAM",
     AchSeries::ArcadeCabinetWins, /*goal=*/1, "cryptogram", 0,
     {bits(60), item("sealed_cache_common")}},
    {/*wire=*/131, "CAB_CHROMA", "Local Colour",
     "Clear the CHROMATOPHORE cabinet in the GAMES arcade.", "ICON_ACH_CAB_CHROMA",
     AchSeries::ArcadeCabinetWins, /*goal=*/1, "chroma", 0,
     {bits(60), item("sealed_cache_common")}},

    // --- The two lines the older ladders were written before -----------------------
    // Worm and Metamorphic shipped after the per-line depth and full-line rows were
    // authored, so both families were climbing ladders that had no rung with their name
    // on it. Same goals, same prices and the same two footers as their three siblings
    // above (a bar for "raised them all", a chevron for "took one deep"), because these
    // are the missing rungs of an existing ladder, not a new one.
    {/*wire=*/132, "DEEP_LINE_WORM", "Worm Depths",
     "Reach depth {n} with a {key} pet.", "ICON_ACH_DEEP_LINE_WORM",
     AchSeries::DeepWebDepthLine, /*goal=*/256, "worm", 0,
     {bits(250), item("sealed_cache_rare")}},
    {/*wire=*/133, "DEEP_LINE_METAMORPHIC", "Shifting Depths",
     "Reach depth {n} with a {key} pet.", "ICON_ACH_DEEP_LINE_METAMORPHIC",
     AchSeries::DeepWebDepthLine, /*goal=*/256, "metamorphic", 0,
     {bits(250), item("sealed_cache_rare")}},
    {/*wire=*/134, "FULL_LINE_METAMORPHIC", "Full 'Pedia: Meta",
     "Raise every one of the {n} creatures in the {key} line.",
     "ICON_ACH_FULL_LINE_METAMORPHIC",
     AchSeries::LineRaised, kGoalAll, "metamorphic", 0,
     {bits(400), item("commend_cache")}},

    // --- The ARCH shelf as a COLLECTION -------------------------------------------
    // The rack ladder above (RACK_3/RACK_6) counts HEADS. Everything here counts what
    // those heads ARE, which is what the 64-slot shelf was sized for: the roster is 35
    // species, so a full rack holds one of every one of them with room to spare
    // (game_rig_shop.h). A shelf kept that way is a zoo, and these are its rows.
    //
    // Every one is an "at once" fact, so it can be UNDONE: deploy a pet and the count
    // drops. That costs nothing: the earned bit is what the player did, and none of
    // these rows re-opens once it lands. It does mean a rung is a moment to reach
    // deliberately rather than a total that creeps up on its own, which is exactly the
    // difference between this group and SpeciesRaised beside it.
    //
    // The rungs go where the RACK ladder left off, because a collection needs somewhere
    // to sit before it needs anything else.
    {/*wire=*/141, "RACK_12", "Data Centre",
     "Hold {n} pets in the ARCH rack at once.", "ICON_ACH_RACK_12",
     AchSeries::RackHeld, /*goal=*/12, nullptr, 0,
     {bits(150), item("sealed_cache_rare")}},
    {/*wire=*/142, "RACK_24", "Colocation",
     "Hold {n} pets in the ARCH rack at once.", "ICON_ACH_RACK_24",
     AchSeries::RackHeld, /*goal=*/24, nullptr, 0,
     {bits(250), item("sealed_cache_rare")}},
    // The shelf at the size the ARCH is drawn for, which is also the Containment Rack
    // row bought out to its ceiling and then filled: a long project by design.
    {/*wire=*/143, "RACK_64", "Hyperscaler",
     "Hold {n} pets in the ARCH rack at once.", "ICON_ACH_RACK_64",
     AchSeries::RackHeld, /*goal=*/64, nullptr, 0,
     {bits(999), item("commend_cache")}},
    // Not a rung on that ladder: "full" is measured against the capacity the player
    // themself bought, so it lands at four slots or at sixty-four. Fired from
    // Game::archStoreActive (content_achievements.h's ach::kNoVacancy).
    {/*wire=*/144, "NO_VACANCY", "No Vacancy",
     "Freeze a pet into the last free slot in the ARCH rack.", "ICON_ACH_NO_VACANCY",
     AchSeries::Event, /*goal=*/0, nullptr, 0, {bits(60), item("sealed_cache_common")}},

    // The zoology ladder proper: how many DIFFERENT species are on the shelf at once.
    // Distinct from SPECIES_3/6/12 (raised, ever) in the way a collection is distinct
    // from a diary: one of these asks what you have kept, the other what you have done.
    {/*wire=*/145, "ZOO_5", "Petting Zoo",
     "Keep {n} different species in the ARCH rack at once.", "ICON_ACH_ZOO_5",
     AchSeries::RackSpecies, /*goal=*/5, nullptr, 0,
     {bits(60), item("sealed_cache_common")}},
    {/*wire=*/146, "ZOO_12", "Safari Park",
     "Keep {n} different species in the ARCH rack at once.", "ICON_ACH_ZOO_12",
     AchSeries::RackSpecies, /*goal=*/12, nullptr, 0,
     {bits(150), item("sealed_cache_rare")}},
    {/*wire=*/147, "ZOO_24", "Wildlife Reserve",
     "Keep {n} different species in the ARCH rack at once.", "ICON_ACH_ZOO_24",
     AchSeries::RackSpecies, /*goal=*/24, nullptr, 0,
     {bits(400), item("commend_cache")}},
    // The capstone the whole shelf exists for: a live copy of every species in the
    // build, all cold, all at the same time. kGoalAll, so it re-opens when the roster
    // grows rather than freezing at today's thirty-five.
    {/*wire=*/148, "ZOO_ALL", "Living Bestiary",
     "Keep all {n} species in the ARCH rack at once.", "ICON_ACH_ZOO_ALL",
     AchSeries::RackSpecies, kGoalAll, nullptr, 0,
     {bits(999), item("commend_cache")}},
    // The same idea one axis wider and far earlier: one pet from each FAMILY, which is
    // five slots and a lot of raising rather than a rig project.
    {/*wire=*/149, "ZOO_FAMILIES", "One of Each",
     "Keep a pet from all {n} creature families in the ARCH rack at once.",
     "ICON_ACH_ZOO_FAMILIES",
     AchSeries::RackLines, kGoalAll, nullptr, 0,
     {bits(250), item("sealed_cache_rare")}},

    // The WINGS: one family's whole roster, alive on the shelf together. The exhibit
    // half of the FULL_LINE_* rows above: those are a 'Pedia filled in over a hundred
    // lifecycles, these are every one of those creatures kept, at the same time, which
    // costs both the raising and the slots. Priced by the size of the family, since
    // that is what the row actually asks for.
    {/*wire=*/150, "WING_RANSOMWARE", "Ransom Wing",
     "Keep all {n} creatures of the {key} line in the ARCH rack at once.",
     "ICON_ACH_WING_RANSOMWARE",
     AchSeries::RackLineHeld, kGoalAll, "ransomware", 0,
     {bits(999), item("commend_cache")}},
    {/*wire=*/151, "WING_PHISHING", "Phish Wing",
     "Keep all {n} creatures of the {key} line in the ARCH rack at once.",
     "ICON_ACH_WING_PHISHING",
     AchSeries::RackLineHeld, kGoalAll, "phishing", 0,
     {bits(400), item("commend_cache")}},
    {/*wire=*/152, "WING_TROJAN", "Trojan Wing",
     "Keep all {n} creatures of the {key} line in the ARCH rack at once.",
     "ICON_ACH_WING_TROJAN",
     AchSeries::RackLineHeld, kGoalAll, "trojan", 0,
     {bits(250), item("sealed_cache_rare")}},
    {/*wire=*/153, "WING_WORM", "Worm Wing",
     "Keep all {n} creatures of the {key} line in the ARCH rack at once.",
     "ICON_ACH_WING_WORM",
     AchSeries::RackLineHeld, kGoalAll, "worm", 0,
     {bits(250), item("sealed_cache_rare")}},
    {/*wire=*/154, "WING_METAMORPHIC", "Meta Wing",
     "Keep all {n} creatures of the {key} line in the ARCH rack at once.",
     "ICON_ACH_WING_METAMORPHIC",
     AchSeries::RackLineHeld, kGoalAll, "metamorphic", 0,
     {bits(250), item("sealed_cache_rare")}},

    // The other direction: not one of everything, but everything of one. SECOND_INSTANCE
    // is this ladder's first rung under an older name: it gates the Worm egg line, so it
    // fires at the pair rather than on a sweep (content_achievements.h).
    {/*wire=*/155, "TWINS_3", "Replica Set",
     "Keep {n} copies of one species in the ARCH rack at once.", "ICON_ACH_TWINS_3",
     AchSeries::RackTwins, /*goal=*/3, nullptr, 0,
     {bits(60), item("sealed_cache_common")}},
    {/*wire=*/156, "TWINS_8", "Clone Army",
     "Keep {n} copies of one species in the ARCH rack at once.", "ICON_ACH_TWINS_8",
     AchSeries::RackTwins, /*goal=*/8, nullptr, 0,
     {bits(250), item("sealed_cache_rare")}},

    // The DEFRAG ladder's capstone, which STACK_50 stopped one rung short of.
    {/*wire=*/135, "STACK_100", "Solid State",
     "Hold {n} FIREWALL lines by hand in MAINT.", "ICON_ACH_STACK_100",
     AchSeries::StackerWins, /*goal=*/100, nullptr, 0,
     {bits(400), item("commend_cache")}},
    // --- The arcade's long tail ---------------------------------------------------
    // Every arcade ladder above stopped where a casual player stops (a cabinet's row
    // at its first clear, the wins ladder at ten), and the arcade is the one place on
    // the device somebody will sit and play the same game hundreds of times. A player
    // a thousand rounds into SPOT THE PHISH had been past the end of every one of these
    // for a long while, which is what the arcade is supposed to never let happen. These
    // are the rungs above, on the tallies the device was already keeping.
    {/*wire=*/164, "ARCADE_500", "Burn-In",
     "Finish {n} runs in the GAMES arcade.", "ICON_ACH_ARCADE_500",
     AchSeries::ArcadePlays, /*goal=*/500, nullptr, 0,
     {bits(400), item("commend_cache")}},
    {/*wire=*/165, "ARCADE_1000", "Uptime",
     "Finish {n} runs in the GAMES arcade.", "ICON_ACH_ARCADE_1000",
     AchSeries::ArcadePlays, /*goal=*/1000, nullptr, 0,
     {bits(600), item("commend_cache")}},
    {/*wire=*/166, "ARCADE_WINS_50", "Leaderboard",
     "Win {n} arcade runs.", "ICON_ACH_ARCADE_WINS_50",
     AchSeries::ArcadeWins, /*goal=*/50, nullptr, 0,
     {bits(250), item("sealed_cache_rare")}},
    {/*wire=*/167, "ARCADE_WINS_250", "Hall of Fame",
     "Win {n} arcade runs.", "ICON_ACH_ARCADE_WINS_250",
     AchSeries::ArcadeWins, /*goal=*/250, nullptr, 0,
     {bits(400), item("commend_cache")}},
    {/*wire=*/168, "ARCADE_WINS_1000", "Kill Screen",
     "Win {n} arcade runs.", "ICON_ACH_ARCADE_WINS_1000",
     AchSeries::ArcadeWins, /*goal=*/1000, nullptr, 0,
     {bits(600), item("commend_cache")}},
    {/*wire=*/169, "SUNK_COST_100", "Sunk Cost Fallacy",
     "Come away from {n} arcade runs without a win.", "ICON_ACH_SUNK_COST_100",
     AchSeries::ArcadeLosses, /*goal=*/100, nullptr, 0,
     {bits(250), item("sealed_cache_rare")}},
    {/*wire=*/170, "SUNK_COST_500", "Double Down",
     "Come away from {n} arcade runs without a win.", "ICON_ACH_SUNK_COST_500",
     AchSeries::ArcadeLosses, /*goal=*/500, nullptr, 0,
     {bits(400), item("commend_cache")}},
    // Each cabinet's own ladder, above the one clear its first row asks for. Ten, fifty,
    // two hundred and fifty: a cabinet is a few minutes a run, so the top rung is a
    // cabinet somebody has made their own rather than one they have finished.
    {/*wire=*/171, "CAB_CLUTCH_10", "Catch and Release",
     "Clear the SPOT THE PHISH cabinet {n} times in the GAMES arcade.", "ICON_ACH_CAB_CLUTCH_10",
     AchSeries::ArcadeCabinetWins, /*goal=*/10, "clutch", 0,
     {bits(100), item("sealed_cache_common")}},
    {/*wire=*/172, "CAB_CLUTCH_50", "Deep Sea Angler",
     "Clear the SPOT THE PHISH cabinet {n} times in the GAMES arcade.", "ICON_ACH_CAB_CLUTCH_50",
     AchSeries::ArcadeCabinetWins, /*goal=*/50, "clutch", 0,
     {bits(250), item("sealed_cache_rare")}},
    {/*wire=*/173, "CAB_CLUTCH_250", "Phish Whisperer",
     "Clear the SPOT THE PHISH cabinet {n} times in the GAMES arcade.", "ICON_ACH_CAB_CLUTCH_250",
     AchSeries::ArcadeCabinetWins, /*goal=*/250, "clutch", 0,
     {bits(400), item("commend_cache")}},
    {/*wire=*/174, "CAB_ISOLATION_10", "Quarantine",
     "Clear the ISOLATION PROTOCOL cabinet {n} times in the GAMES arcade.", "ICON_ACH_CAB_ISOLATION_10",
     AchSeries::ArcadeCabinetWins, /*goal=*/10, "isolation", 0,
     {bits(100), item("sealed_cache_common")}},
    {/*wire=*/175, "CAB_ISOLATION_50", "Hermetic Seal",
     "Clear the ISOLATION PROTOCOL cabinet {n} times in the GAMES arcade.", "ICON_ACH_CAB_ISOLATION_50",
     AchSeries::ArcadeCabinetWins, /*goal=*/50, "isolation", 0,
     {bits(250), item("sealed_cache_rare")}},
    {/*wire=*/176, "CAB_ISOLATION_250", "Zero Escapes",
     "Clear the ISOLATION PROTOCOL cabinet {n} times in the GAMES arcade.", "ICON_ACH_CAB_ISOLATION_250",
     AchSeries::ArcadeCabinetWins, /*goal=*/250, "isolation", 0,
     {bits(400), item("commend_cache")}},
    {/*wire=*/177, "CAB_DECRYPTION_10", "Codebreaker",
     "Clear the DISK DECRYPTION cabinet {n} times in the GAMES arcade.", "ICON_ACH_CAB_DECRYPTION_10",
     AchSeries::ArcadeCabinetWins, /*goal=*/10, "decryption", 0,
     {bits(100), item("sealed_cache_common")}},
    {/*wire=*/178, "CAB_DECRYPTION_50", "Brute Forcer",
     "Clear the DISK DECRYPTION cabinet {n} times in the GAMES arcade.", "ICON_ACH_CAB_DECRYPTION_50",
     AchSeries::ArcadeCabinetWins, /*goal=*/50, "decryption", 0,
     {bits(250), item("sealed_cache_rare")}},
    {/*wire=*/179, "CAB_DECRYPTION_250", "Rainbow Table",
     "Clear the DISK DECRYPTION cabinet {n} times in the GAMES arcade.", "ICON_ACH_CAB_DECRYPTION_250",
     AchSeries::ArcadeCabinetWins, /*goal=*/250, "decryption", 0,
     {bits(400), item("commend_cache")}},
    {/*wire=*/180, "CAB_CRYPTOGRAM_10", "Substitution",
     "Clear the DECRYPTOGRAM cabinet {n} times in the GAMES arcade.", "ICON_ACH_CAB_CRYPTOGRAM_10",
     AchSeries::ArcadeCabinetWins, /*goal=*/10, "cryptogram", 0,
     {bits(100), item("sealed_cache_common")}},
    {/*wire=*/181, "CAB_CRYPTOGRAM_50", "Frequency Analysis",
     "Clear the DECRYPTOGRAM cabinet {n} times in the GAMES arcade.", "ICON_ACH_CAB_CRYPTOGRAM_50",
     AchSeries::ArcadeCabinetWins, /*goal=*/50, "cryptogram", 0,
     {bits(250), item("sealed_cache_rare")}},
    {/*wire=*/182, "CAB_CRYPTOGRAM_250", "The Bombe",
     "Clear the DECRYPTOGRAM cabinet {n} times in the GAMES arcade.", "ICON_ACH_CAB_CRYPTOGRAM_250",
     AchSeries::ArcadeCabinetWins, /*goal=*/250, "cryptogram", 0,
     {bits(400), item("commend_cache")}},
    {/*wire=*/183, "CAB_CHROMA_10", "Colour Theory",
     "Clear the CHROMATOPHORE cabinet {n} times in the GAMES arcade.", "ICON_ACH_CAB_CHROMA_10",
     AchSeries::ArcadeCabinetWins, /*goal=*/10, "chroma", 0,
     {bits(100), item("sealed_cache_common")}},
    {/*wire=*/184, "CAB_CHROMA_50", "Full Spectrum",
     "Clear the CHROMATOPHORE cabinet {n} times in the GAMES arcade.", "ICON_ACH_CAB_CHROMA_50",
     AchSeries::ArcadeCabinetWins, /*goal=*/50, "chroma", 0,
     {bits(250), item("sealed_cache_rare")}},
    {/*wire=*/185, "CAB_CHROMA_250", "True Colours",
     "Clear the CHROMATOPHORE cabinet {n} times in the GAMES arcade.", "ICON_ACH_CAB_CHROMA_250",
     AchSeries::ArcadeCabinetWins, /*goal=*/250, "chroma", 0,
     {bits(400), item("commend_cache")}},
    {/*wire=*/186, "CAB_STACKER_10", "Block Party",
     "Clear the FIREWALL cabinet {n} times in the GAMES arcade.", "ICON_ACH_CAB_STACKER_10",
     AchSeries::ArcadeCabinetWins, /*goal=*/10, "stacker", 0,
     {bits(100), item("sealed_cache_common")}},
    {/*wire=*/187, "CAB_STACKER_50", "Clean Sweep",
     "Clear the FIREWALL cabinet {n} times in the GAMES arcade.", "ICON_ACH_CAB_STACKER_50",
     AchSeries::ArcadeCabinetWins, /*goal=*/50, "stacker", 0,
     {bits(250), item("sealed_cache_rare")}},
    {/*wire=*/188, "CAB_STACKER_250", "Tower Architect",
     "Clear the FIREWALL cabinet {n} times in the GAMES arcade.", "ICON_ACH_CAB_STACKER_250",
     AchSeries::ArcadeCabinetWins, /*goal=*/250, "stacker", 0,
     {bits(400), item("commend_cache")}},

    // --- Other ladders a dedicated player outgrows ----------------------------------
    // The same reading, off the arcade: tallies that only ever rise and that somebody
    // who has made the thing a habit walks straight off the top of.
    {/*wire=*/189, "SERVICE_500", "Executive Chef",
     "Cook {n} dishes at the MERGE HUB.", "ICON_ACH_SERVICE_500",
     AchSeries::MergesCooked, /*goal=*/500, nullptr, 0,
     {bits(400), item("commend_cache")}},
    {/*wire=*/190, "STACK_250", "Solid Gold",
     "Hold {n} FIREWALL lines by hand in MAINT.", "ICON_ACH_STACK_250",
     AchSeries::StackerWins, /*goal=*/250, nullptr, 0,
     {bits(600), item("commend_cache")}},
    {/*wire=*/191, "DOCK_100", "Dock Admiral",
     "Take {n} ROCK THE DOCK brackets.", "ICON_ACH_DOCK_100",
     AchSeries::TourneyWins, /*goal=*/100, nullptr, 0,
     {bits(600), item("commend_cache")}},

    // --- FRAGGER ------------------------------------------------------------------
    // The cabinet's ladder, priced and drawn like every other cabinet's: one mark, a
    // tally per rung. Its BEST row reads the cabinet's score (fragments shot plus files
    // caught), and sits well past the till's win line, the endless cabinets' rule.
    {/*wire=*/199, "CAB_FRAGGER", "Defragger",
     "Clear the FRAGGER cabinet in the GAMES arcade.", "ICON_ACH_CAB_FRAGGER",
     AchSeries::ArcadeCabinetWins, /*goal=*/1, "fragger", 0,
     {bits(60), item("sealed_cache_common")}},
    {/*wire=*/200, "CAB_FRAGGER_10", "Lane Keeper",
     "Clear the FRAGGER cabinet {n} times in the GAMES arcade.", "ICON_ACH_CAB_FRAGGER_10",
     AchSeries::ArcadeCabinetWins, /*goal=*/10, "fragger", 0,
     {bits(100), item("sealed_cache_common")}},
    {/*wire=*/201, "CAB_FRAGGER_50", "Contiguous Space",
     "Clear the FRAGGER cabinet {n} times in the GAMES arcade.", "ICON_ACH_CAB_FRAGGER_50",
     AchSeries::ArcadeCabinetWins, /*goal=*/50, "fragger", 0,
     {bits(250), item("sealed_cache_rare")}},
    {/*wire=*/202, "FRAG_STORM", "Frag Storm",
     "Score {n} in one FRAGGER cabinet run.", "ICON_ACH_FRAG_STORM",
     AchSeries::ArcadeCabinetBest, /*goal=*/80, "fragger", 0,
     {bits(150), item("sealed_cache_rare")}},
    // The one thing this game has that no other does: a run can be won on the files
    // rather than the fragments. Played anywhere: a MAINT run or the cabinet.
    {/*wire=*/203, "SAFE_HANDS", "Safe Hands",
     "Catch more files than you shoot fragments in a FRAGGER run of 10 shots or more.",
     "ICON_ACH_SAFE_HANDS",
     AchSeries::Event, /*goal=*/0, nullptr, 0, {bits(150), item("sealed_cache_rare")}},
};

const int kAchievementCount =
    static_cast<int>(sizeof(kAchievements) / sizeof(kAchievements[0]));

const AchievementDef* achievementById(const char* id) {
    if (!id) return nullptr;
    for (int i = 0; i < kAchievementCount; ++i)
        if (std::strcmp(kAchievements[i].id, id) == 0) return &kAchievements[i];
    return nullptr;
}

const AchievementDef* achievementAt(int index) {
    return (index >= 0 && index < kAchievementCount) ? &kAchievements[index] : nullptr;
}

}  // namespace mal
