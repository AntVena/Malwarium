// test_item_rules.cpp: native gates for when an item can be used and what using it leaves
// behind (game_item_gates.cpp, game_item_effects.cpp, game_items.cpp, game_offer.cpp,
// stat_picker_screen.cpp).
#include "test_gates.h"

#include "core/content/content_themes.h"
#include "duel_pair.h"

using namespace mal;

namespace {

// The words the item page shows for `id`, "" when it can be used.
std::string refusal(const Game& g, const char* id, ItemUseFrom from = ItemUseFrom::Bag) {
    const char* why = g.itemGate(*g.content().item(id), from);
    return why ? why : "";
}

void give(Game& g, std::initializer_list<const char*> ids) {
    for (const char* id : ids) g.inventory().add(id, 2);
}

Game diver() {
    Game g{StartMode::Hatched, "bruinforce"};
    for (int a = 0; a < kExplSectors; ++a) g.liveOperator().world.sectorCleared[a] = true;
    return g;
}

// Step DIVE PREP's BELL row `times` on, and back out of the screen.
void pickBell(Game& g, int times) {
    g.enterEndlessZone(kDeepWebZone);
    CHECK(g.nav() == Game::Nav::GearPrep);
    tapA(g);
    for (int i = 0; i < times; ++i) tapB(g);
    tapC(g);
}

// Put AUTO DIVE GEAR in the rig and turn it to `mode`.
void gearService(Game& g, ServiceMode mode) {
    g.liveOperator().bits = kRigAutoDiveGearCost;
    g.buyRigUpgrade(kRigRowAutoDiveGear);
    for (int i = 0; i < 3 && g.rig().serviceMode(kRigRowAutoDiveGear) != mode; ++i)
        g.toggleRigService(kRigRowAutoDiveGear);
    CHECK(g.rig().serviceMode(kRigRowAutoDiveGear) == mode);
}

}  // namespace

// The refusal is the only thing that tells a player where an item goes, or why not now.
void test_every_refusal_says_why() {
    Game g{StartMode::Hatched, "paypup"};
    const char* chip = nullptr;
    for (const ItemDef* d : g.content().allItems())
        if (themeForChip(d->id)) chip = d->id;
    CHECK(chip != nullptr);
    give(g, {"decrypt_key", "sinkhole_trap", chip, "decryptogram", "boot_accelerator",
             "sandbox_usb", "hypervisor_usb", "signed_usb", "bad_usb", "ambig_usb", "eject_usb",
             "deep_learning_module", "kernel_bell", "backdoor_bell", "dyno_nuggets"});
    CHECK(refusal(g, "decrypt_key") == "USABLE IN LOCKOUT ONLY");
    CHECK(refusal(g, "sinkhole_trap") == "USABLE BEFORE ENCOUNTER");
    CHECK(refusal(g, chip) == "SET IN CFG > THEME");
    CHECK(refusal(g, "decryptogram") == "CASH IN AT VAULT (A+C)");
    CHECK(refusal(g, "boot_accelerator") == "USABLE ON EGG ONLY");
    CHECK(refusal(g, "eject_usb") == "USB PORT EMPTY");

    useItem(g, "signed_usb");
    for (const char* id : {"signed_usb", "bad_usb", "ambig_usb"})
        CHECK(refusal(g, id) == "USB PORT IN USE");
    CHECK(refusal(g, "eject_usb").empty());
    // The same module again buys nothing, and neither does a shallower bell.
    useItem(g, "deep_learning_module");
    CHECK(refusal(g, "deep_learning_module") == "STRONGER ONE ARMED");
    useItem(g, "kernel_bell");
    CHECK(refusal(g, "backdoor_bell") == "DEEPER START ARMED");
    CHECK(refusal(g, "kernel_bell") == "DEEPER START ARMED");

    // A soak locks the port against its own family and nothing else.
    useItem(g, "sandbox_usb");
    CHECK(refusal(g, "bad_usb") == "USB PORT IN USE");
    CHECK(refusal(g, "dyno_nuggets").empty());

    // A Daemon has no boundary left, and each soak names the stages it would take.
    Game daemon{StartMode::Hatched, "bruinforce"};
    give(daemon, {"sandbox_usb", "hypervisor_usb"});
    CHECK(refusal(daemon, "sandbox_usb") == "PROCESS STAGE ONLY");
    CHECK(refusal(daemon, "hypervisor_usb") == "PROCESS OR SCRIPT ONLY");
}

// A dish eaten mid-fight goes on the palate, so whatever heals has to be a dish.
void test_every_healing_item_is_food() {
    int healers = 0;
    for (const ItemDef* d : ContentRegistry::embedded().allItems()) {
        if (d->combatHeal <= 0) continue;
        ++healers;
        CHECK(itemCategory(*d) == ItemDef::Category::Food);
    }
    CHECK(healers > 0);
}

// A soak multiplies a clock and an XP award, so a row that did not would stall a pet.
void test_a_soak_always_stretches() {
    int soaks = 0;
    for (const ItemDef* d : ContentRegistry::embedded().allItems())
        for (const ItemEffect& e : d->effects)
            if (e.kind == ItemEffect::Kind::ArmEvolveSoak ||
                e.kind == ItemEffect::Kind::ArmEvolveSoakLate) {
                ++soaks;
                CHECK(e.magnitude > 1);
            }
    CHECK(soaks == 2);
}

// The effects a player would look back for each leave their own line.
void test_what_an_item_did_is_told() {
    Game g{StartMode::Hatched, "paypup"};
    give(g, {"unlinkguine", "bad_usb", "eject_usb", "dyno_nuggets"});
    useItem(g, "unlinkguine");
    CHECK(!logged(g, "GHOST CLEARED"));
    g.model().setGhost(true);
    useItem(g, "unlinkguine");
    CHECK(logged(g, "GHOST CLEARED"));
    useItem(g, "bad_usb");
    useItem(g, "eject_usb");
    CHECK(logged(g, "USB PORT CLEARED"));
    g.livePet().upgrades.favouriteFood = g.content().item("dyno_nuggets");
    useItem(g, "dyno_nuggets");
    CHECK(logged(g, "FAV Dyno Nuggets"));
}

// A favourite already found stays found when its dish has left the game: no second is rolled.
void test_a_found_favourite_is_not_rolled_again() {
    Game g{StartMode::Hatched, "paypup"};
    g.livePet().upgrades.favouriteFound = true;
    g.livePet().upgrades.favouriteFood = nullptr;
    give(g, {"dyno_nuggets"});
    useItem(g, "dyno_nuggets");
    CHECK(g.petRecord().upgrades.favouriteFood == nullptr);
}

// An Epic dish's grant is told once, with what it came to.
void test_a_grant_for_life_is_told_once() {
    Game g{StartMode::Hatched, "paypup"};
    int told = 0;
    for (const ItemDef* d : g.content().allItems())
        for (const ItemEffect& e : d->effects) {
            if (e.kind != ItemEffect::Kind::BandwidthRegenBonusMin) continue;
            const std::string line = fmt("BW REGEN -%dMIN FOR LIFE", e.magnitude);
            for (int bite = 0; bite < 2; ++bite) {
                give(g, {d->id});
                useItem(g, d->id);
            }
            for (int i = 0; i < g.log().size(); ++i) told += line == g.log().at(i).text;
        }
    CHECK(told == 1);
}

// A log line is cut at its buffer, so each name leaves room for the longest words told with it.
void test_every_name_fits_its_log_line() {
    const ContentRegistry reg = ContentRegistry::embedded();
    const auto fits = [](const std::string& words, const char* name) {
        CHECK((words + name).size() < sizeof(LogEntry::text));
    };
    for (const ItemDef* d : reg.allItems()) {
        fits("GOT ", d->displayName);
        if (!itemIsMeal(*d)) fits("USED ", d->displayName);
        if (d->use == ItemDef::Use::OpenContainer) fits("OPENED ", d->displayName);
        if (d->spoil.into) fits(" SPOILED", d->displayName);
    }
    for (const ModDef* m : reg.allMods()) fits("NO ROOM ", m->displayName);
    for (const MoveDef* m : reg.allMoves()) fits("LEARNT ", m->displayName);
    for (int i = 0; i < kMergeRecipeCount; ++i) fits("GOT ", kMergeRecipes[i].displayName);
    for (int i = 0; i < kAchievementCount; ++i) fits("* ", kAchievements[i].displayName);
}

void test_a_pudding_never_overfills_the_pool() {
    Game g{StartMode::Hatched};
    g.setBandwidth(g.rig().bandwidthMax());
    give(g, {"tiramisudo"});
    useItem(g, "tiramisudo");
    CHECK(g.bandwidth() == g.rig().bandwidthMax());
}

// A crisis is no time for an item that leaves the pet locked out.
void test_a_lockout_only_takes_what_ends_it() {
    Game g{StartMode::Hatched};
    give(g, {"backup_drive", "decrypt_key", "dyno_nuggets"});
    CHECK(refusal(g, "backup_drive").empty());
    CHECK(refusal(g, "backup_drive", ItemUseFrom::Lockout) == "- WONT RESOLVE LOCKOUT -");
    CHECK(refusal(g, "decrypt_key", ItemUseFrom::Lockout).empty());
    CHECK(refusal(g, "dyno_nuggets", ItemUseFrom::Lockout).empty());
}

// With none left there is no page to go back to.
void test_the_last_helping_returns_to_the_list() {
    Game g{StartMode::Hatched};
    g.inventory().remove("dyno_nuggets", g.inventory().count("dyno_nuggets") - 1);
    enterSlot(g, SubmenuId::Items);
    tapB(g);
    CHECK(g.nav() == Game::Nav::Detail);
    tapB(g);
    CHECK(g.nav() == Game::Nav::ModalFeeding && g.inventory().count("dyno_nuggets") == 0);
    tapB(g);
    CHECK(g.nav() == Game::Nav::Submenu);
}

// Either picker's commit is told in the log and owed a save.
void test_a_point_changes_hands_once_and_is_saved() {
    MemSaveStore store;
    for (const bool shed : {true, false}) {
        Game g(StartMode::Hatched, "paypup", &store);
        g.livePet().level = 1;
        g.livePet().statPoints[0] = 1;
        const char* id = shed ? "rollback" : "repartition";
        give(g, {id});
        useItem(g, id);
        CHECK(g.saveNow() && !g.saveSchedule().dirty());
        tapB(g);
        if (!shed) tapB(g);
        CHECK(g.petRecord().statPoints[0] == 0 && g.petRecord().statPoints[1] == (shed ? 0 : 1));
        CHECK(g.saveSchedule().dirty());
        const std::string told = std::string(shed ? "ROLLBACK " : "MOVED ") + levelStatName(0) +
                                 (shed ? " -1" : std::string(">") + levelStatName(1));
        CHECK(logged(g, told.c_str()));
        store.clear();
    }
}

// A steps past a stat with nothing to give on the first question, and past none but the
// source on the second.
void test_a_point_can_only_leave_a_stat_that_has_one() {
    Game g{StartMode::Hatched};
    g.livePet().level = 2;
    g.livePet().statPoints[0] = g.livePet().statPoints[2] = 1;
    give(g, {"repartition"});
    useItem(g, "repartition");
    tapA(g);
    tapB(g);
    tapB(g);
    CHECK(g.petRecord().statPoints[0] == 1 && g.petRecord().statPoints[2] == 0 &&
          g.petRecord().statPoints[3] == 1);
}

// A crisis can cut in with a point half moved. The next Repartition asks its first question
// again, on a stat that can pay, rather than sending a point from the stat picked before.
void test_a_crisis_over_repartition_starts_it_afresh() {
    Game g{StartMode::Hatched};
    g.livePet().level = 2;
    g.livePet().statPoints[1] = g.livePet().statPoints[2] = 1;
    give(g, {"repartition", "decrypt_key"});
    useItem(g, "repartition");
    tapA(g);                                     // SPD pays
    tapB(g);
    g.model().setHunger(0);
    g.tick(kHeartbeatMs);
    CHECK(g.nav() == Game::Nav::ModalLockout);
    g.useItem(*g.content().item("decrypt_key"), ItemUseFrom::Lockout);
    useItem(g, "repartition");
    CHECK(g.nav() == Game::Nav::RepartitionPicker);
    tapB(g);                                     // the first stat with a point pays
    CHECK(g.nav() == Game::Nav::RepartitionPicker);
    tapB(g);                                     // and the next one along grows
    CHECK(g.petRecord().statPoints[1] == 0 && g.petRecord().statPoints[2] == 2);
}

// Whatever order the bag holds them in.
void test_the_best_dive_gear_is_the_deepest_held() {
    Game g = diver();
    give(g, {"kernel_bell", "backdoor_bell"});
    gearService(g, ServiceMode::On);
    g.enterEndlessZone(kDeepWebZone);
    CHECK(g.exploreWalk().streak == 64);
    CHECK(g.inventory().count("kernel_bell") == 1 && g.inventory().count("backdoor_bell") == 2);
}

// A Checkpoint starts a dive at this pet's record, so that is what it is worth.
void test_a_checkpoint_bids_the_pets_own_record() {
    for (const int record : {0, 20, 500}) {
        Game g = diver();
        g.livePet().bestDepth[kDeepWebZone] = record;
        give(g, {"zeroday_bell", "kernel_bell"});
        gearService(g, ServiceMode::On);
        g.enterEndlessZone(kDeepWebZone);
        CHECK(g.exploreWalk().streak == std::max(record, 64));
        CHECK(g.inventory().count("zeroday_bell") == (record > 64 ? 1 : 2));
    }
}

// A pick names one item: another in the same slot does not stand in for it, and once it runs
// out the row steps on from NONE.
void test_a_dive_pick_is_the_item_named() {
    Game g = diver();
    give(g, {"kernel_bell", "backdoor_bell"});
    pickBell(g, 3);                              // BEST, the kernel, then the backdoor
    g.enterEndlessZone(kDeepWebZone);
    tapB(g);
    CHECK(g.exploreWalk().streak == 16);
    CHECK(g.inventory().count("kernel_bell") == 2 && g.inventory().count("backdoor_bell") == 1);
    stopExplore(g);
    g.inventory().remove("backdoor_bell", 1);
    pickBell(g, 1);
    CHECK(g.operatorRecord().gear[kDeepWebZone].start.kind == GearPickKind::None);
}

// AUTO DIVE GEAR at NO outranks a loadout picked before it was turned there.
void test_no_dive_gear_means_none() {
    Game g = diver();
    give(g, {"kernel_bell"});
    g.liveOperator().gear[kDeepWebZone].start = {GearPickKind::Best, nullptr};
    gearService(g, ServiceMode::Off);
    g.enterEndlessZone(kDeepWebZone);
    CHECK(g.exploreWalk().inDive() && g.exploreWalk().streak == 0);
    CHECK(g.inventory().count("kernel_bell") == 2);
}

void test_a_sealed_dive_spends_no_gear() {
    Game g{StartMode::Hatched, "bruinforce"};
    give(g, {"kernel_bell"});
    gearService(g, ServiceMode::On);
    g.enterEndlessZone(kDeepWebZone);
    CHECK(!g.exploreWalk().active && g.inventory().count("kernel_bell") == 2);
}

// Neither with an accelerator the clock is past, nor with none in the bag, does an egg stop
// to ask.
void test_an_egg_past_hurrying_is_offered_nothing() {
    for (const bool held : {true, false}) {
        Game g;
        if (g.inLineSelect()) tapB(g);
        settleDecryption(g);
        if (held) g.livePet().bootHatchRemainMs = kHatchRevealMs;
        else g.inventory().remove("boot_accelerator", 1);
        g.tick(1000);
        CHECK(g.petRecord().eggOfferMade && g.nav() != Game::Nav::ItemOffer);
    }
    // The clock itself never runs backwards past the reveal window.
    Pet egg;
    egg.bootHatchRemainMs = kHatchRevealMs / 2;
    egg.cutIncubation(60000);
    CHECK(egg.bootHatchRemainMs == kHatchRevealMs / 2);
}

void test_the_dive_loadout_is_owed_a_save() {
    MemSaveStore store;
    Game g(StartMode::Hatched, "bruinforce", &store);
    for (int a = 0; a < kExplSectors; ++a) g.liveOperator().world.sectorCleared[a] = true;
    CHECK(g.saveNow() && !g.saveSchedule().dirty());
    pickBell(g, 1);
    CHECK(g.saveSchedule().dirty());
    CHECK(g.saveNow());
    g.toggleAutoRestart(kDeepWebZone);
    CHECK(g.saveSchedule().dirty());
}
