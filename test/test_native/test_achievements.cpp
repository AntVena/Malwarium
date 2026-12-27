// test_achievements.cpp: native gates for the achievement catalogue and its ladder.
//
// One slice of the native suite; see test_gates.h for the shared fixtures and
// test_main.cpp for the roster that runs these. A save-vNN gate sits with the
// feature whose field it migrates, not in a migrations pile of its own.
#include "test_gates.h"
#include "core/app/achievement_goals.h"
#include "core/content/content_backgrounds.h"
#include "core/content/creatures/creature_lines.h"
#include "core/content/items/item_families.h"
#include "core/model/wild_roster.h"
#include "core/ui/widgets.h"

// --- Achievement catalogue + machinery ------------------------------------------

// The mod table carries save wire numbers for the same reason the achievement table does
// (the owned-mod pool is stored as a count per wire), so it needs the same guard. A
// duplicated number would make two mods share a slot in that array, which reads back as
// the wrong mod in the player's pool rather than as any kind of error.
void test_mod_table_wires_are_unique_and_in_range() {
    CHECK(kModsCount > 0);
    for (int i = 0; i < kModsCount; ++i) {
        const ModDef& m = kMods[i];
        CHECK(m.id && m.id[0]);
        CHECK(m.displayName && m.displayName[0]);
        // The pool array is sized by this cap; a row past it would never persist.
        CHECK(m.wire >= 0 && m.wire < kModWireCap);
        for (int j = i + 1; j < kModsCount; ++j) {
            if (kMods[j].wire == m.wire)
                std::printf("  DUPLICATE MOD WIRE %d: %s / %s\n", m.wire, m.id, kMods[j].id);
            CHECK(kMods[j].wire != m.wire);
            CHECK(std::strcmp(kMods[j].id, m.id) != 0);
        }
    }
    // And the registry has to agree, since that is the lookup the save actually uses.
    ContentRegistry reg = ContentRegistry::embedded();
    for (int i = 0; i < kModsCount; ++i) {
        const ModDef* byWire = reg.modByWire(kMods[i].wire);
        CHECK(byWire != nullptr);
        CHECK(std::strcmp(byWire->id, kMods[i].id) == 0);
    }
    CHECK(reg.modByWire(kModWireCap) == nullptr);      // out of range resolves to nothing
    CHECK(reg.modByWire(-1) == nullptr);
}

// A name means one thing. An item, a mod, a move and an achievement are four rows a player
// meets in four different places, and when two of them share a title the 'Pedia, the loot
// log and the equip picker all read as if they were the same thing ("Zero-Day" was once a
// shrine, a bell, a mod and a rank at once). Compared case-blind with hyphens as spaces, so
// "Logic Bomb" and "Logic-Bomb" collide the way a reader hears them. "Zero Day" is the
// shrine's alone, so no row may carry it even inside a longer name.
static std::string nameKey(const char* name) {
    std::string k;
    for (const char* c = name; *c; ++c)
        k += (*c == '-') ? ' ' : static_cast<char>(std::tolower(static_cast<unsigned char>(*c)));
    return k;
}

void test_display_names_are_unique_across_kinds() {
    std::vector<std::pair<std::string, std::string>> seen;  // key, "kind:id"
    auto add = [&](const char* kind, const char* id, const char* name) {
        const std::string key = nameKey(name);
        for (const char* reserved : {"zero day", "zeroday", "0 day", "0day"}) {
            if (key.find(reserved) != std::string::npos)
                std::printf("  RESERVED NAME \"%s\": %s:%s\n", name, kind, id);
            CHECK(key.find(reserved) == std::string::npos);
        }
        for (const auto& s : seen)
            if (s.first == key) {
                std::printf("  SHARED NAME \"%s\": %s / %s:%s\n", name, s.second.c_str(),
                            kind, id);
                CHECK(s.first != key);
            }
        seen.emplace_back(key, std::string(kind) + ":" + id);
    };
    forEachItem([&](const ItemDef& d) { add("item", d.id, d.displayName); });
    for (int i = 0; i < kModsCount; ++i) add("mod", kMods[i].id, kMods[i].displayName);
    for (int i = 0; i < kMovesCount; ++i) add("move", kMoves[i].id, kMoves[i].displayName);
    for (int i = 0; i < kAchievementCount; ++i)
        add("achievement", kAchievements[i].id, kAchievements[i].displayName);
    for (int i = 0; i < kChainStepsCount; ++i)
        add("chain step", kChainSteps[i].id, kChainSteps[i].displayName);
}

// Table integrity. These are the invariants the whole system leans on, and every one of
// them is the sort of thing a hand-edited table breaks silently: a duplicated wire number
// would make two rows share a save bit, a renamed id would strand a call site, and a
// kGoalAll row on an unbounded series would ship an achievement nobody can ever earn.
void test_achievement_table_is_well_formed() {
    CHECK(kAchievementCount > 0);
    for (int i = 0; i < kAchievementCount; ++i) {
        const AchievementDef& d = kAchievements[i];
        CHECK(d.id && d.id[0]);
        CHECK(d.displayName && d.displayName[0]);
        CHECK(d.trigger && d.trigger[0]);
        CHECK(d.icon && d.icon[0]);
        // The bitset is sized by this cap; a row past it would silently never persist.
        CHECK(d.wire >= 0 && d.wire < kAchievementWireCap);
        // Unique wire, unique id.
        for (int j = i + 1; j < kAchievementCount; ++j) {
            if (kAchievements[j].wire == d.wire)
                std::printf("  DUPLICATE WIRE %d: %s / %s\n", d.wire, d.id,
                            kAchievements[j].id);
            CHECK(kAchievements[j].wire != d.wire);
            CHECK(std::strcmp(kAchievements[j].id, d.id) != 0);
        }
        // Every row must be reachable: an Event row by a call site, anything else by a
        // goal that resolves to a positive number.
        if (d.series != AchSeries::Event) {
            const int goal = achievementGoal(d);
            if (goal <= 0)
                std::printf("  UNEARNABLE ROW (goal resolves to %d): %s\n", goal, d.id);
            CHECK(goal > 0);
        }
        // A series that takes a subject must have been given one.
        if (d.series == AchSeries::LineRaised || d.series == AchSeries::ItemCollected ||
            d.series == AchSeries::DeepWebDepthLine || d.series == AchSeries::RackLineHeld)
            CHECK(d.key && d.key[0]);
        // Reward ids must name real items: a typo here is a reward that never arrives.
        ContentRegistry r = ContentRegistry::embedded();
        for (const AchievementReward& rw : d.rewards)
            if (rw.kind == AchievementReward::Kind::Item)
                CHECK(rw.id && r.item(rw.id) != nullptr);
        // The trigger template must fully resolve: no stray braces reaching a reader.
        const EffectText txt = achievementTrigger(d);
        if (std::strchr(txt.c_str(), '{'))
            std::printf("  UNRESOLVED TRIGGER TOKEN: %s -> %s\n", d.id, txt.c_str());
        CHECK(std::strchr(txt.c_str(), '{') == nullptr);
    }
    // The ids the engine fires by hand all exist. This is the check that makes the
    // `ach::` constants worth having.
    for (const char* id : {ach::kFirstBruteForce, ach::kSurvivedLockout, ach::kFlawlessRun,
                           ach::kGoneRogue, ach::kWormWhisperer, ach::kAirGapped,
                           ach::kDevtoolsIntruder, ach::kTrojanUnleashed, ach::kFirstDuel,
                           ach::kBackUpAndDriven, ach::kNeededMoreBackup,
                           ach::kShatteredPlatter, ach::kPerfectDefrag,
                           ach::kHangingByABit, ach::kStackOverflow,
                           ach::kNeverSeen, ach::kSecondInstance, ach::kHashCollision,
                           ach::kDockUnderdog, ach::kDockPunchingUp, ach::kCrewEnlisted,
                           ach::kNoVacancy,
                           ach::kDeepWebDepth8, ach::kDeepWebDepth64}) {
        if (!achievementById(id)) std::printf("  MISSING ACHIEVEMENT ID: %s\n", id);
        CHECK(achievementById(id) != nullptr);
    }
    // The legacy fourteen keep wire numbers 0-13 in their original enum order: that is
    // what makes the pre-v40 u32 mask a straight byte copy rather than a mapping table.
    const char* kLegacyWireOrder[] = {
        "FIRST_BRUTE_FORCE", "SURVIVED_LOCKOUT", "FLAWLESS_RUN", "GONE_ROGUE",
        "WORM_WHISPERER", "FULL_PEDIA_L1", "BIT_BARON", "AIR_GAPPED", "GENERATION_X",
        "DEVTOOLS_INTRUDER", "DEEPWEB_DEPTH_8", "DEEPWEB_DEPTH_64", "DEEPWEB_DEPTH_256",
        "TROJAN_UNLEASHED"};
    for (int i = 0; i < 14; ++i) {
        const AchievementDef* d = achievementById(kLegacyWireOrder[i]);
        CHECK(d && d->wire == i);
    }
}

// The three Backup Drive achievements are cut from one mapping (backupDriveAchievement):
// what the drive did, crossed with how the fight ended. Asserted directly rather than by
// staging three fights, because the mapping IS the thing that can be wrong.
//
// Compared by std::strcmp, not `==`: the two sides are `inline constexpr const char*`
// string-literal pointers read from DIFFERENT translation units (this file and
// game_combat.cpp). The variable itself is one address (C++17 guarantees that), but
// nothing guarantees the LITERAL each TU's copy of that address points at is the same
// object across TUs, only linkers that happen to fold identical string constants make
// raw `==` pass. That held on macOS/ld64 (folds by default) and failed on Linux/GCC's
// default linker, which doesn't: the same cross-TU hazard achievementById() already
// avoids by looking up ids with strcmp instead of pointer identity.
// Retire whatever banner is up by advancing past ITS OWN dwell, which is derived from
// the copy it carries (achPlateDwellMs). A test that advanced by a flat constant would pass or
// fail on how long the achievement it happened to pick is called.
static void passBanner(Game& g, uint32_t& t) {
    if (g.achBanner()) g.tick(t += achPlateDwellMs(g.achBannerCopy()));
}

static bool sameAchId(const char* got, const char* want) {
    return got && want && std::strcmp(got, want) == 0;
}
void test_backup_drive_achievement_mapping() {
    using BU = Combatant::BackupUse;
    using O = Combat::Outcome;
    // No drive spent earns nothing, however the fight went.
    for (O o : {O::Win, O::Lose, O::Fled, O::Ongoing})
        CHECK(backupDriveAchievement(BU::None, o) == nullptr);
    // Saved and went on to win / to lose anyway.
    CHECK(sameAchId(backupDriveAchievement(BU::Restored, O::Win), ach::kBackUpAndDriven));
    CHECK(sameAchId(backupDriveAchievement(BU::Restored, O::Lose), ach::kNeededMoreBackup));
    // Fleeing settles nothing: the pet is alive and the story isn't over.
    CHECK(backupDriveAchievement(BU::Restored, O::Fled) == nullptr);
    // The restore that wasn't enough, including on a mutual KO, which resolves as a Win
    // even though the pet never got back up.
    CHECK(sameAchId(backupDriveAchievement(BU::Overwhelmed, O::Lose), ach::kShatteredPlatter));
    CHECK(sameAchId(backupDriveAchievement(BU::Overwhelmed, O::Win), ach::kShatteredPlatter));
}

// A ladder unlocks off its series' progress with no per-row code, pays the row's own
// rewards, and does it exactly once.
void test_achievement_ladder_unlocks_and_pays() {
    Game g{StartMode::Hatched};
    uint32_t t = 0;
    g.tick(t += kHeartbeatMs);
    CHECK(!g.hasAchievement("BOSS_FIRST"));
    const int bits0 = g.operatorRecord().bits;
    g.liveOperator().tallies.bossWins += 1;
    g.tick(t += kAchSweepIntervalMs);
    CHECK(g.hasAchievement("BOSS_FIRST"));
    CHECK(g.operatorRecord().bits == bits0 + achBitsReward("BOSS_FIRST"));
    CHECK(!g.hasAchievement("BOSS_10"));            // the next rung is still open

    // Idempotent: neither a trigger site nor the sweep re-pays it.
    const int bits1 = g.operatorRecord().bits;
    g.unlockAchievement("BOSS_FIRST");
    g.tick(t += kAchSweepIntervalMs);
    g.tick(t += kAchSweepIntervalMs);
    CHECK(g.operatorRecord().bits == bits1);

    // A row carrying an item reward puts it in the bag. BOSS_10's rung pays a cache.
    const int caches0 = g.inventory().count("sealed_cache_common");
    g.liveOperator().tallies.bossWins += 9;
    g.tick(t += kAchSweepIntervalMs);
    CHECK(g.hasAchievement("BOSS_10"));
    CHECK(g.inventory().count("sealed_cache_common") == caches0 + 1);
}

// An unlock is written to the log and owed a save. One that also pays a place says so, and
// names only that place.
void test_achievement_unlock_is_logged_and_saved() {
    MemSaveStore store;
    Game g{StartMode::Hatched, "paypup", &store};
    const auto places = [&g] {
        std::vector<std::string> out;
        for (int i = 0; i < g.log().size(); ++i)
            if (std::strncmp(g.log().at(i).text, "BG: ", 4) == 0)
                out.push_back(g.log().at(i).text + 4);
        return out;
    };
    CHECK(g.saveNow() && !g.saveSchedule().dirty());
    g.unlockAchievement(ach::kSurvivedLockout);
    CHECK(g.saveSchedule().dirty());
    const std::string line = std::string("* ") +
                             achievementById(ach::kSurvivedLockout)->displayName;
    CHECK(line.compare(0, sizeof(LogEntry::text) - 1, g.log().at(0).text) == 0);
    CHECK(places().empty());

    const BackgroundDef* place = nullptr;
    for (const BackgroundDef& b : kBackgrounds)
        if (b.earnedById && std::strcmp(b.earnedById, "BOSS_25") == 0) place = &b;
    CHECK(place != nullptr);
    g.unlockAchievement("BOSS_25");
    CHECK(places() == std::vector<std::string>{place->name});
}

// Two rows of one ladder can differ only in what they count, so each is asked for itself:
// holding every Rare is not holding every Epic.
void test_achievement_sweep_asks_each_row_its_own_question() {
    const auto rowOf = [](ItemDef::Rarity r) -> const AchievementDef* {
        for (int i = 0; i < kAchievementCount; ++i)
            if (kAchievements[i].series == AchSeries::RarityCollected &&
                kAchievements[i].param == static_cast<int>(r))
                return &kAchievements[i];
        return nullptr;
    };
    const AchievementDef* rares = rowOf(ItemDef::Rarity::Rare);
    const AchievementDef* epics = rowOf(ItemDef::Rarity::Epic);
    CHECK(rares && epics);
    for (const ItemDef::Rarity held : {ItemDef::Rarity::Rare, ItemDef::Rarity::Epic}) {
        Game g{StartMode::Hatched};
        forEachItem([&](const ItemDef& d) {
            if (d.rarity == held) g.inventory().add(d.id, 1);
        });
        g.tick(kAchSweepIntervalMs);
        CHECK(g.hasAchievement(*rares) == (held == ItemDef::Rarity::Rare));
        CHECK(g.hasAchievement(*epics) == (held == ItemDef::Rarity::Epic));
    }
}

// RecipesKnown counts METHODS, not plates. The distinction is the whole reason the
// series exists beside FoodsCollected: a dish handed over by a cache must not advance
// it, because the ladder it measures is the Decryptogram's.
void test_recipes_known_counts_methods_not_dishes() {
    Game g{StartMode::Hatched};
    uint32_t t = 0;
    g.tick(t += kHeartbeatMs);
    CHECK(!g.hasAchievement("RECIPES_1"));

    // Holding the dish is not knowing the method: put a cooked plate in the bag and the
    // rung stays shut.
    g.inventory().add("pwnzu_patched_noodles", 1);
    g.tick(t += kAchSweepIntervalMs);
    CHECK(!g.hasAchievement("RECIPES_1"));

    g.grantRecipe(0);
    g.tick(t += kAchSweepIntervalMs);
    CHECK(g.hasAchievement("RECIPES_1"));
    CHECK(!g.hasAchievement("RECIPES_10"));

    for (int i = 1; i < 10; ++i) g.grantRecipe(i);
    g.tick(t += kAchSweepIntervalMs);
    CHECK(g.hasAchievement("RECIPES_10"));
}

// kGoalAll is the sentinel that makes "all of them" an ordinary row: it resolves against
// the size of the set the series counts over, so the row keeps meaning "all" when the set
// grows instead of freezing at a hand-typed number.
void test_achievement_goal_all_tracks_the_set_size() {
    const AchievementDef* subsAll = achievementById("SUBS_ALL");
    CHECK(subsAll && subsAll->goal == kGoalAll);
    CHECK(achievementGoal(*subsAll) == kAreaCount * kSubAreasPerArea);
    const AchievementDef* beasts = achievementById("MALBEAST_ALL");
    CHECK(beasts && achievementGoal(*beasts) == kWildMalbeastCount);
    // ...and the prose quotes the resolved number, so it can't drift from the check.
    char want[64];
    std::snprintf(want, sizeof(want), "%d", achievementGoal(*subsAll));
    CHECK(std::strstr(achievementTrigger(*subsAll).c_str(), want) != nullptr);
}

// --- The ARCH shelf as a collection ---------------------------------------------

// The rack is read by two ladders at once and they must not be able to stand in for one
// another: RACK_* counts HEADS, ZOO_* counts SPECIES, and TWINS_* counts the deepest
// stack of ONE species. A shelf of four identical pets is a full-ish rack, a collection
// of one, and a respectable pile of clones: all three at the same time.
void test_achievement_rack_zoology_counts_species_not_heads() {
    Game g{StartMode::Hatched};
    uint32_t t = 0;
    g.tick(t += kHeartbeatMs);
    g.liveOperator().bits = 100000000;
    for (int i = 0; i < 12; ++i) g.buyRigUpgrade(kRigRowRackSlot);   // room for a collection
    CHECK(g.rackSlots() >= 16);

    for (int i = 0; i < 4; ++i) g.stockRack("cryptoshell");
    g.tick(t += kAchSweepIntervalMs);
    const AchievementDef* zoo5 = achievementById("ZOO_5");
    CHECK(zoo5 != nullptr);
    CHECK(g.hasAchievement("RACK_3"));            // four heads
    CHECK(g.hasAchievement("TWINS_3"));           // ...three of them the same species
    CHECK(!g.hasAchievement("ZOO_5"));            // ...but one species between them
    CHECK(g.achValue(*zoo5) == 1);

    // Five more, one of them from each of the four families the shelf is missing: the
    // zoology rung and the one-of-every-family row land together.
    for (const char* id : {"paypup", "tadpoll", "vermicell", "keyloggerhead", "polystaria"})
        g.stockRack(id);
    g.tick(t += kAchSweepIntervalMs);
    CHECK(g.achValue(*zoo5) == 6);                // six species over nine slots
    CHECK(g.hasAchievement("ZOO_5"));
    CHECK(g.hasAchievement("ZOO_FAMILIES"));
    CHECK(!g.hasAchievement("ZOO_12"));           // the next rung is still open
    CHECK(!g.hasAchievement("TWINS_8"));          // ...and so is the deeper stack
}

// A WING is one family's whole roster, alive at the same time: kGoalAll over that
// line's own count, so the rung moves when the line does. And "at once" cuts both ways:
// the VALUE falls the moment a pet leaves the shelf, while the earned bit does not,
// because an achievement records a moment reached rather than a state maintained.
void test_achievement_rack_wing_holds_a_whole_line_at_once() {
    Game g{StartMode::Hatched};
    uint32_t t = 0;
    g.tick(t += kHeartbeatMs);
    g.liveOperator().bits = 100000000;
    for (int i = 0; i < 8; ++i) g.buyRigUpgrade(kRigRowRackSlot);

    const AchievementDef* wing = achievementById("WING_TROJAN");
    const CreatureLine* line = creatureLine("trojan");
    CHECK(wing && line && achievementGoal(*wing) == line->count);

    for (const char* id : {"keyloggerhead", "leatherbackdoor", "coaxeel"})
        g.stockRack(id);
    g.tick(t += kAchSweepIntervalMs);
    CHECK(!g.hasAchievement("WING_TROJAN"));      // three quarters of a family is none
    CHECK(!g.hasAchievement("WING_WORM"));        // ...and a wing is per-line, not per-shelf
    g.stockRack("usbasilisk");
    g.tick(t += kAchSweepIntervalMs);
    CHECK(g.hasAchievement("WING_TROJAN"));
    CHECK(g.achValue(*wing) == line->count);

    // Release one (Deploy -> Release on the stored pet's record), and the count drops
    // back while the row stays earned.
    enterArchStoredPet(g, "coaxeel");
    g.onButton(press(Button::A));
    archConfirmAction(g);
    CHECK(g.rackCount() == line->count - 1);
    CHECK(g.achValue(*wing) == line->count - 1);
    CHECK(g.hasAchievement("WING_TROJAN"));
}

// NO_VACANCY is the one rack row that cannot be a rung: "full" is measured against a
// ceiling the player buys, so it is fired at the freeze that takes the last free slot
// (Game::archStoreActive) rather than swept off a count.
void test_achievement_no_vacancy_fires_on_the_last_free_slot() {
    Game g{StartMode::Hatched};
    uint32_t t = 0;
    g.tick(t += kHeartbeatMs);
    CHECK(g.rackSlots() == kRackSlots);           // the default shelf, unupgraded
    for (int i = 0; i < kRackSlots - 2; ++i) g.stockRack("cryptoshell");

    // ARCH's NEW EGG row IS the Store, so this is the freeze a player actually performs.
    enterArchNewEgg(g);
    pickFirstEggLine(g);
    CHECK(!g.hasAchievement(ach::kNoVacancy));    // one slot still free
    enterArchNewEgg(g);
    CHECK(g.rackCount() == g.rackSlots());
    CHECK(g.hasAchievement(ach::kNoVacancy));
}

// The banner is the only way an unlock reaches the player, so the rules around it matter:
// it only appears on the idle home screen, it retires on its own, and a row is marked
// announced ONLY once its banner has actually been shown.
void test_achievement_banner_announces_on_the_home_screen() {
    Game g{StartMode::Hatched};
    uint32_t t = 0;
    g.tick(t += kHeartbeatMs);
    while (g.achBanner()) {                       // drain anything the start state earned
        passBanner(g, t);
        g.tick(t += kHeartbeatMs);
    }
    RecordingSound out;
    g.setSoundOut(&out);
    g.setSoundMode(SoundMode::All);
    g.unlockAchievement(ach::kSurvivedLockout);
    CHECK(g.achUnannounced().size() == 1);
    CHECK(g.achBanner() == nullptr);              // not until a tick raises it
    CHECK(out.count(Sound::Achievement) == 0);

    g.tick(t += kHeartbeatMs);
    CHECK(out.count(Sound::Achievement) == 1);
    const AchievementDef* shown = g.achBanner();
    CHECK(shown && std::strcmp(shown->id, ach::kSurvivedLockout) == 0);
    CHECK(g.tick(t += 1));                        // the plate asks for a repaint
    CHECK(g.achievementBanner().count() == 1);
    CHECK(g.achUnannounced().size() == 1);             // still pending until it retires

    passBanner(g, t);
    CHECK(g.achBanner() == nullptr);
    CHECK(g.achievementBanner().count() == 0);
    CHECK(g.achUnannounced().size() == 0);             // shown, so now it counts as announced
    CHECK(g.tick(t += 1));                        // ...and so does its going
    CHECK(!g.tick(t += 1));
}

// What the plate shows for each kind of unlock, read off the drawn frame once it is open.
void test_achievement_plate_says_what_was_won() {
    const auto raised = [](Game& g, std::initializer_list<const char*> ids, uint32_t& t) {
        g.tick(t += kHeartbeatMs);
        while (g.achBanner()) { passBanner(g, t); g.tick(t += kHeartbeatMs); }
        for (const char* id : ids) g.unlockAchievement(id);
        g.tick(t += kHeartbeatMs);
        for (int i = 0; i < kAchPlateOpenBeats; ++i) g.tick(t += kHeartbeatMs);
        Framebuffer fb(kActiveW, kActiveH);
        g.render(fb);
        return fb;
    };
    const int sill = kLivingTop + 42 + 2, w = kActiveW - 1;   // the plate, clear of its words
    const Rgb565 calm = palColor(Pal::CALM), inkC = palColor(Pal::INK);

    // Each single row says its own prizes, in full where they fit and never past the canvas.
    int abbreviated = 0;
    for (int i = 0; i < kAchievementCount; ++i) {
        const AchievementDef& d = kAchievements[i];
        uint32_t t = 0;
        Game g{StartMode::Hatched};
        if (g.achEggLineUnlocked(d) || g.hasAchievement(d)) continue;
        const Framebuffer fb = raised(g, {d.id}, t);
        if (g.achievementBanner().count() != 1 || g.achBanner() != &d) continue;
        int bits = 0;
        const ItemDef* item = nullptr;
        for (const AchievementReward& r : d.rewards) {
            if (r.kind == AchievementReward::Kind::Bits) bits += r.magnitude;
            if (r.kind == AchievementReward::Kind::Item && r.id)
                item = g.content().item(r.id);
        }
        std::string want;
        if (bits > 0) want = "+" + std::to_string(bits) + " BITS";
        if (item) want += (bits > 0 ? " + " : "+") + std::string(item->displayName);
        if (textWidth(want.c_str()) > kActiveW) {
            want = "+" + std::to_string(bits) + " B + " + item->displayName;
            ++abbreviated;
        }
        CHECK(want == g.achBannerCopy().reward);
        if (!want.empty() && textWidth(want.c_str()) <= kActiveW)
            CHECK(finds(fb, want.c_str(), calm));
        if (textWidth(d.displayName) <= kActiveW) CHECK(finds(fb, d.displayName, inkC));
        CHECK(fb.get(w, sill) == palColor(Pal::TRACK));
    }
    CHECK(abbreviated > 0);

    // A burst counts itself, and names one of its rows with more to come.
    {
        uint32_t t = 0;
        Game g{StartMode::Hatched};
        std::vector<const char*> ids;
        g.tick(t += kHeartbeatMs);
        while (g.achBanner()) { passBanner(g, t); g.tick(t += kHeartbeatMs); }
        for (int i = 0; i < kAchievementCount; ++i)
            if (!g.hasAchievement(kAchievements[i]) &&
                ids.size() < static_cast<size_t>(kAchBannerBurstMax) + 3)
                ids.push_back(kAchievements[i].id);
        for (const char* id : ids) g.unlockAchievement(id);
        g.tick(t += kHeartbeatMs);
        const int n = g.achievementBanner().count();
        CHECK(n > 1);
        CHECK(std::to_string(n) + " UNLOCKED" == g.achBannerCopy().name);
        CHECK(std::string(g.achBanner()->displayName) + " +MORE" == g.achBannerCopy().reward);
    }

    // A new egg line names the line and where to lay it, on a plate of its own value.
    {
        uint32_t t = 0;
        Game g{StartMode::Hatched};
        const Framebuffer fb = raised(g, {ach::kHashCollision}, t);
        const EggLineDef* line = g.achEggLineUnlocked(*g.achBanner());
        CHECK(line && finds(fb, line->displayName, palColor(Pal::PAPER)));
        CHECK(finds(fb, "ARCH > NEW EGG - ANY KEY", palColor(Pal::PAPER)));
        CHECK(fb.get(w, sill) == palColor(Pal::NOTICE_HOLD));
        CHECK(palColor(Pal::NOTICE_HOLD) != palColor(Pal::TRACK));
    }
}

// An unlock earned while the player is elsewhere waits for them: nothing is announced to
// an empty room, which is what makes "shown" a safe thing to persist.
void test_achievement_banner_waits_for_the_home_screen() {
    Game g{StartMode::Hatched};
    uint32_t t = 0;
    g.tick(t += kHeartbeatMs);
    while (g.achBanner()) { passBanner(g, t); g.tick(t += kHeartbeatMs); }
    g.onButton(press(Button::A));                 // summon the carousel: no longer idle
    CHECK(g.nav() != Game::Nav::Idle);
    g.unlockAchievement(ach::kFlawlessRun);
    g.tick(t += kHeartbeatMs);
    CHECK(g.achBanner() == nullptr);              // held back
    CHECK(g.achUnannounced().size() == 1);
    tapC(g);                 // back out to the habitat
    while (g.nav() != Game::Nav::Idle) g.tick(t += kHeartbeatMs);
    g.tick(t += kHeartbeatMs);
    CHECK(g.achBanner() != nullptr);              // ...and delivered on arrival

    // The Hacker face's own home is somewhere else too.
    passBanner(g, t);
    g.onButton(chordAC());
    CHECK(g.nav() == Game::Nav::Idle);
    g.unlockAchievement(ach::kGoneRogue);
    g.tick(t += kHeartbeatMs);
    CHECK(g.achBanner() == nullptr);
    g.onButton(chordAC());
    g.tick(t += kHeartbeatMs);
    CHECK(g.achBanner() != nullptr);
}

// A backlog too long to parade past one at a time collapses into a single summary, so a
// firmware update that retro-awards a whole catalogue doesn't lock up the home screen.
void test_achievement_banner_collapses_a_burst() {
    Game g{StartMode::Hatched};
    uint32_t t = 0;
    g.tick(t += kHeartbeatMs);
    while (g.achBanner()) { passBanner(g, t); g.tick(t += kHeartbeatMs); }
    int unlocked = 0;
    for (int i = 0; i < kAchievementCount && unlocked <= kAchBannerBurstMax; ++i) {
        const AchievementDef& d = kAchievements[i];
        if (g.hasAchievement(d)) continue;
        g.unlockAchievement(d.id);
        ++unlocked;
    }
    CHECK(g.achUnannounced().size() > kAchBannerBurstMax);
    g.tick(t += kHeartbeatMs);
    CHECK(g.achievementBanner().count() > 1);                // one banner speaking for the lot
    // One earned while it is up is not one of them, and is told by name straight after.
    const AchievementDef* late = nullptr;
    for (int i = 0; i < kAchievementCount && !late; ++i)
        if (!g.hasAchievement(kAchievements[i])) late = &kAchievements[i];
    CHECK(late && g.achievementBanner().count() == unlocked);
    g.unlockAchievement(late->id);
    passBanner(g, t);
    CHECK(g.achUnannounced().size() == 1 && g.achUnannounced().has(late->wire));
    g.tick(t += kHeartbeatMs);
    CHECK(g.achBanner() == late && g.achievementBanner().count() == 1);
}

// The most that are still told one at a time, and one more than that.
void test_achievement_banner_burst_starts_past_its_limit() {
    for (const int extra : {0, 1}) {
        Game g{StartMode::Hatched};
        uint32_t t = 0;
        g.tick(t += kHeartbeatMs);
        while (g.achBanner()) { passBanner(g, t); g.tick(t += kHeartbeatMs); }
        for (int i = 0, n = 0; i < kAchievementCount && n < kAchBannerBurstMax + extra; ++i) {
            if (g.hasAchievement(kAchievements[i])) continue;
            g.unlockAchievement(kAchievements[i].id);
            ++n;
        }
        g.tick(t += kHeartbeatMs);
        CHECK(g.achievementBanner().count() == (extra ? kAchBannerBurstMax + 1 : 1));
    }
}

// A burst that happens to name a new egg line is still a burst: it says how many, and it
// goes on its own clock.
void test_achievement_burst_never_holds() {
    Game g{StartMode::Hatched};
    uint32_t t = 0;
    g.tick(t += kHeartbeatMs);
    while (g.achBanner()) { passBanner(g, t); g.tick(t += kHeartbeatMs); }
    const AchievementDef* egg = achievementById(ach::kHashCollision);
    g.unlockAchievement(egg->id);
    int after = 0;
    for (int i = static_cast<int>(egg - kAchievements) + 1;
         i < kAchievementCount && after < kAchBannerBurstMax; ++i) {
        if (g.hasAchievement(kAchievements[i])) continue;
        g.unlockAchievement(kAchievements[i].id);
        ++after;
    }
    CHECK(after == kAchBannerBurstMax);
    g.tick(t += kHeartbeatMs);
    CHECK(g.achBanner() == egg && !g.achBannerHeld() && !g.achBannerCopy().held);
    passBanner(g, t);
    CHECK(g.achUnannounced().size() == 0);
}

// v40 round-trip of all four achievement fields.
void test_save_v40_achievements_roundtrip() {
    SaveData a; std::strcpy(a.active.id, "paypup"); a.active.generation = 1;
    a.op.achievementEarned.assign(8, 0);
    a.op.achievementEarned[0] = 0x05;            // wires 0 and 2
    a.op.achievementNotified.assign(8, 0);
    a.op.achievementNotified[0] = 0x01;          // wire 0 announced, wire 2 not
    a.op.bossWins = 37;
    a.op.collectedItems.push_back(SaveId{"osi_dip"});
    a.op.speciesDiveIds.push_back(SaveId{"malbear"});
    a.op.speciesDiveDepths.push_back(312);
    SaveData out;
    CHECK(deserializeSave(serializeSave(a), out));
    CHECK(out.op.achievementEarned.size() == 8 && out.op.achievementEarned[0] == 0x05);
    CHECK(out.op.achievementNotified.size() == 8 && out.op.achievementNotified[0] == 0x01);
    CHECK(out.op.bossWins == 37);
    CHECK(out.op.collectedItems.size() == 1);
    CHECK(std::strcmp(out.op.collectedItems[0].id, "osi_dip") == 0);
    CHECK(out.op.speciesDiveIds.size() == 1 && out.op.speciesDiveDepths.size() == 1);
    CHECK(out.op.speciesDiveDepths[0] == 312);
}

// v56's three lifetime tallies survive a round trip, and a blob written without them
// reads back as zero rather than as garbage. The second half is the half that matters:
// the tail is appended at the very END of the blob, so a truncation there must degrade
// to "nothing was counted" instead of dragging an earlier field's bytes into these.
void test_save_v56_lifetime_tallies_roundtrip() {
    SaveData a; std::strcpy(a.active.id, "paypup"); a.active.generation = 1;
    a.op.tourneyWins = 7;
    a.op.pvpWins = 19;
    a.op.mergesCooked = 231;
    SaveData out;
    CHECK(deserializeSave(serializeSave(a), out));
    CHECK(out.op.tourneyWins == 7);
    CHECK(out.op.pvpWins == 19);
    CHECK(out.op.mergesCooked == 231);

    // A default blob (nothing ever counted) still round-trips as zeros, which is what a
    // pre-v56 save is read back as.
    SaveData b; std::strcpy(b.active.id, "paypup"); b.active.generation = 1;
    SaveData zeroed;
    CHECK(deserializeSave(serializeSave(b), zeroed));
    CHECK(zeroed.op.tourneyWins == 0 && zeroed.op.pvpWins == 0 && zeroed.op.mergesCooked == 0);
}

// The species dive record outlives the pet that set it, and is what the per-line and
// "different species" depth rows count off.
void test_species_dive_records_feed_the_depth_rows() {
    Game g{StartMode::Hatched, "malbear"};
    CHECK(g.operatorRecord().shelves.deepestDiveEver() == 0);
    g.liveOperator().shelves.recordDive(g.content().creature("malbear"), 300);
    g.liveOperator().shelves.recordDive(g.content().creature("pingcub"), 70);
    CHECK(g.operatorRecord().shelves.deepestDive("malbear") == 300);
    CHECK(g.operatorRecord().shelves.deepestDiveEver() == 300);
    g.liveOperator().shelves.recordDive(g.content().creature("malbear"), 120);          // a shallower run never demotes it
    CHECK(g.operatorRecord().shelves.deepestDive("malbear") == 300);

    uint32_t t = 0;
    g.tick(t += kAchSweepIntervalMs);
    CHECK(g.hasAchievement("DEEPWEB_DEPTH_256"));
    CHECK(!g.hasAchievement("DEEPWEB_DEPTH_512"));
    // Both are ransomware-line species, so the line record follows the deeper of them.
    CHECK(g.hasAchievement("DEEP_LINE_RANSOMWARE"));
    // Two species past depth 64 is not yet three.
    CHECK(!g.hasAchievement("DEEP_BENCH_3"));
}

// The collection ladders count what has EVER been held, not what is in the bag now:
// spending an item must never un-earn an achievement.
void test_collected_items_survive_being_spent() {
    Game g{StartMode::Hatched};
    uint32_t t = 0;
    g.tick(t += kHeartbeatMs);
    CHECK(g.operatorRecord().shelves.itemCollected("dyno_nuggets"));  // on the starting shelf
    const int before = g.itemsCollected();
    while (g.inventory().count("dyno_nuggets") > 0)
        g.inventory().remove("dyno_nuggets", 1);
    g.tick(t += kAchSweepIntervalMs);
    CHECK(g.operatorRecord().shelves.itemCollected("dyno_nuggets"));            // still collected
    CHECK(g.itemsCollected() == before);
}

// pets{} counts a creature the player still HOLDS in any of the three places a
// pet can sit: active, frozen in the ARCH rack, or an ARCH record. Those are all
// paths that install or record a pet, so all three land in the raised tally too.
void test_pedia_state_json_rack_and_record_hatched() {
    SaveData a;
    std::strcpy(a.active.id, "paypup");
    a.active.generation = 3;
    SaveStoredPet stored; std::strcpy(stored.id, "pingcub");
    a.op.rack.push_back(stored);
    SaveRecord rec; std::strcpy(rec.id, "malbear");
    rec.status = static_cast<uint8_t>(RecordStatus::Corrupted);
    rec.generation = 2;
    a.op.records.push_back(rec);
    MemSaveStore store; store.save(serializeSave(a));
    Game g(StartMode::Hatched, "paypup", &store);
    CHECK(g.operatorRecord().arch.rack.size() == 1 && g.operatorRecord().arch.records.size() == 1);

    const std::string json = buildPediaStateJson(g);
    CHECK(json.find("\"paypup\":\"hatched\"") != std::string::npos);     // active
    CHECK(json.find("\"pingcub\":\"hatched\"") != std::string::npos);  // racked
    CHECK(json.find("\"malbear\":\"hatched\"") != std::string::npos);    // record
    CHECK(json.find("\"species\":\"malbear\",\"stage\":\"SCRIPT\",\"cause\":\"crashed\","
                    "\"record\":\"generation 2\"") != std::string::npos);
}

// What the pet carries reads as the player's own: a mod whether it is spare or installed in
// any slot, and a move once it is learned.
void test_pedia_state_names_what_the_pet_carries() {
    Game g{StartMode::Hatched, "paypup"};
    const auto says = [&](const char* id, const char* word) {
        const std::string row = std::string("\"") + id + "\":\"" + word + "\"";
        return buildPediaStateJson(g).find(row) != std::string::npos;
    };
    const char* installed = g.petRecord().mods.equipped(0);
    CHECK(installed && !g.operatorRecord().modPool.owns(installed) && says(installed, "unlocked"));
    CHECK(says(g.operatorRecord().modPool.owned()[0].id, "unlocked"));

    CHECK(says(g.petRecord().moves.defaultMove(), "owned"));   // innate, never learned
    const char* learned = nullptr;
    for (const MoveDef* mv : g.content().allMoves()) {
        const bool has = g.petRecord().moves.owns(mv->id);
        CHECK(says(mv->id, has ? "owned" : "locked"));
        if (!has) learned = mv->id;
    }
    g.livePet().moves.grant(learned);
    CHECK(says(learned, "owned"));
}

// End-to-end trigger, the first: a cracked DISK DECRYPTION board flips FIRST_BRUTE_FORCE
// (Game::finishDecryption). Waiting an egg out does NOT: the achievement is named for
// breaking a key, and an egg that hatched on its own clock never had one to break.
void test_pedia_first_brute_force_achievement() {
    { Game g(StartMode::FreshHatch);
      if (g.inLineSelect()) g.onButton(press(Button::B));
      CHECK(g.inDecryption());
      CHECK(!g.hasAchievement(ach::kFirstBruteForce));
      crackDecryption(g);
      CHECK(g.hasAchievement(ach::kFirstBruteForce)); }

    { Game g(StartMode::FreshHatch);
      pickFirstEggLine(g);                        // settles the board WITHOUT cracking it
      uint32_t t = 1000;
      g.tick(t);
      g.tick(t += kBootHatchMs + kHeartbeatMs);   // wait out incubation -> hatch to Process
      CHECK(g.pet() && g.pet()->stage != Stage::BootSector);
      CHECK(!g.hasAchievement(ach::kFirstBruteForce)); }
}

// End-to-end trigger, the second: a real Good-branch and a real Bad-branch Daemon
// evolution (Game::completeEvolution). FLAWLESS_RUN/GONE_ROGUE fire on the correct
// branch only, and the sibling NOT taken stays LOCKED. Seeing is a fight; an
// evolution cinematic is not one, so the branch it reveals is not a reveal.
void test_pedia_evolution_achievements_leave_the_sibling_locked() {
    { // Good branch (0 mistakes): FLAWLESS_RUN fires, GONE_ROGUE does not, and the
      // Bad sibling (berserkernel) is never marked.
        Game g{StartMode::Hatched, "malbear"};
        g.model().setCareMistakes(0);
        CHECK(g.model().careBranch() == CareBranch::Good);
        g.forceEvolution();
        uint32_t t = 0;
        advanceToReveal(g, t);
        g.onButton(press(Button::B));
        CHECK(g.pet() && std::strcmp(g.pet()->id, "bruinforce") == 0);
        CHECK(g.hasAchievement(ach::kFlawlessRun));
        CHECK(!g.hasAchievement(ach::kGoneRogue));
        CHECK(!g.creatureSeen("berserkernel"));
    }
    { // Bad branch (3+ mistakes): GONE_ROGUE fires, FLAWLESS_RUN does not, and the
      // Good sibling (bruinforce) is never marked.
        Game g{StartMode::Hatched, "malbear"};
        g.model().setCareMistakes(kCareGoodMax + 1);
        CHECK(g.model().careBranch() == CareBranch::Bad);
        g.forceEvolution();
        uint32_t t = 0;
        advanceToReveal(g, t);
        g.onButton(press(Button::B));
        CHECK(g.pet() && std::strcmp(g.pet()->id, "berserkernel") == 0);
        CHECK(g.hasAchievement(ach::kGoneRogue));
        CHECK(!g.hasAchievement(ach::kFlawlessRun));
        CHECK(!g.creatureSeen("bruinforce"));
    }
}

// --- The held NEW EGG LINE banner ------------------------------------------

// Every other announcement retires on a timer. The one that says a new KIND OF EGG is
// available does not: it is the only banner with an instruction in it (go and lay one),
// so it waits for the player to acknowledge it, and the press that does so is spent.
void test_new_egg_line_banner_holds_until_a_press() {
    MemSaveStore store;
    Game g{StartMode::Hatched, "paypup", &store};
    uint32_t t = 0;
    g.tick(t += kHeartbeatMs);
    while (g.achBanner()) { passBanner(g, t); g.tick(t += kHeartbeatMs); }

    g.unlockAchievement(ach::kHashCollision);     // the Metamorphic line's gate
    g.tick(t += kHeartbeatMs);
    const AchievementDef* shown = g.achBanner();
    CHECK(shown && std::strcmp(shown->id, ach::kHashCollision) == 0);
    CHECK(g.achBannerHeld());
    // Held because the ROSTER says so, not because the row is flagged: the egg line
    // names the achievement that earns it, and the banner asks that question backwards.
    const EggLineDef* line = g.achEggLineUnlocked(*shown);
    CHECK(line && std::strcmp(line->id, "metamorphic") == 0);

    // Time alone does nothing to it, however much of it passes.
    for (int i = 0; i < 20; ++i) passBanner(g, t);
    CHECK(g.achBanner() != nullptr);
    CHECK(g.achUnannounced().size() == 1);             // still unannounced, still waiting

    CHECK(g.saveNow() && !g.saveSchedule().dirty());

    // The press clears it AND is spent on it: the carousel underneath must not open, or
    // the banner was dismissed by a gesture that was aimed at something else.
    g.onButton(press(Button::A));
    CHECK(g.achBanner() == nullptr);
    CHECK(g.achUnannounced().size() == 0);
    CHECK(g.nav() == Game::Nav::Idle);
    CHECK(g.saveSchedule().dirty());                   // that it was told is worth a save
    // ...and the next press is the player's own again.
    g.onButton(press(Button::A));
    CHECK(g.nav() != Game::Nav::Idle);
}

// An ordinary unlock is untouched by any of that: it still retires on its own clock,
// which is what keeps the held plate meaning something on the rare occasions it appears.
// The dwell is DERIVED: the banner stays up for one
// full marquee cycle of its longest line, so the time a name gets is a function of the
// name. Measured against marqueeCycleBeats directly rather than against a copied
// formula, if the two ever disagree, the banner is the one that is wrong.
void test_achievement_banner_dwell_follows_its_copy() {
    const int room = kActiveW - 2 * kMargin;

    // The live banner agrees with the helper. Drained to a quiet home screen first, then
    // one row armed by name: a fresh save may or may not have something already waiting,
    // and this gate is about the arithmetic rather than about the starting roster.
    Game g{StartMode::Hatched};
    uint32_t t = 0;
    g.tick(t += kHeartbeatMs);
    while (g.achBanner()) { passBanner(g, t); g.tick(t += kHeartbeatMs); }
    g.unlockAchievement(ach::kFlawlessRun);
    g.tick(t += kHeartbeatMs);
    CHECK(g.achBanner() != nullptr);                      // something is up to measure
    const AchPlateCopy c = g.achBannerCopy();
    // A line that fits the full-bleed plate is centred and never travels.
    auto lineBeats = [&](const char* s) {
        return marqueeCycleBeats(textWidth(s) <= kActiveW ? "" : s, room);
    };
    int want = lineBeats(c.name);
    const int rewardBeats = lineBeats(c.reward);
    if (rewardBeats > want) want = rewardBeats;
    // Counted from the plate being open, which is when its lines appear.
    const uint32_t wantMs =
        static_cast<uint32_t>(kAchPlateOpenBeats + want) * kHeartbeatMs;
    CHECK(achPlateDwellMs(c) == wantMs);

    // The banner stays for all of that and no longer.
    g.tick(t += wantMs - kHeartbeatMs);
    CHECK(g.achBanner() != nullptr);
    g.tick(t += kHeartbeatMs);
    CHECK(g.achBanner() == nullptr);
}

void test_ordinary_banner_still_retires_on_its_own() {
    Game g{StartMode::Hatched};
    uint32_t t = 0;
    g.tick(t += kHeartbeatMs);
    while (g.achBanner()) { passBanner(g, t); g.tick(t += kHeartbeatMs); }
    g.unlockAchievement(ach::kFlawlessRun);
    g.tick(t += kHeartbeatMs);
    CHECK(g.achBanner() != nullptr);
    CHECK(!g.achBannerHeld());
    passBanner(g, t);
    CHECK(g.achBanner() == nullptr);
}

// The unlock banner is three centred lines on a 38px plate over the habitat, and all
// three are content: an achievement name, an egg-line name, and a reward that names an
// item. Centred text that outgrows the canvas is cut at BOTH ends, which reads as a
// rendering fault rather than as long copy, so the banner centres only while a line
// fits and scrolls it in the margins otherwise (achievement_plate.cpp).
//
// Scrolling is the safety net, and the timer does not force it. A
// banner's dwell is one full marquee cycle of its own longest line
// (achPlateDwellMs), so a traveling line does get to finish, but a line the
// player must READ IN ONE PIECE is better than one they must watch, and a table that
// keeps every line inside the plate never spends a banner on the difference. So this
// stays a gate on the CONTENT, through the same composition the screen does.
void test_achievement_banner_lines_fit() {
    // The plate is full-bleed, so the room is the canvas.
    constexpr int kRoom = kActiveW;
    const ContentRegistry reg = ContentRegistry::embedded();

    CHECK(textWidth("ACHIEVEMENT") <= kRoom);
    CHECK(textWidth("NEW EGG LINE") <= kRoom);
    CHECK(textWidth("ARCH > NEW EGG - ANY KEY") <= kRoom);   // the held plate

    char line[40];
    for (int i = 0; i < kAchievementCount; ++i) {
        const AchievementDef* d = &kAchievements[i];

        // The name, alone and in the collapsed-burst form that appends to it.
        CHECK(textWidth(d->displayName) <= kRoom);
        std::snprintf(line, sizeof(line), "%s +MORE", d->displayName);
        CHECK(textWidth(line) <= kRoom);

        // The reward line, composed exactly as the banner composes it: bits and item
        // are summed across the row's rewards, and the pair falls back to the shop's
        // "B" for Bits when spelling the word out would not fit.
        int bits = 0;
        const char* item = nullptr;
        for (const AchievementReward& r : d->rewards) {
            if (r.kind == AchievementReward::Kind::Bits) bits += r.magnitude;
            else if (r.kind == AchievementReward::Kind::Item && r.id)
                if (const ItemDef* it = reg.item(r.id)) item = it->displayName;
        }
        if (item && bits > 0) {
            std::snprintf(line, sizeof(line), "+%d BITS + %s", bits, item);
            if (textWidth(line) > kRoom)
                std::snprintf(line, sizeof(line), "+%d B + %s", bits, item);
        } else if (item) {
            std::snprintf(line, sizeof(line), "+%s", item);
        } else if (bits > 0) {
            std::snprintf(line, sizeof(line), "+%d BITS", bits);
        } else {
            line[0] = '\0';
        }
        CHECK(textWidth(line) <= kRoom);
    }
}
