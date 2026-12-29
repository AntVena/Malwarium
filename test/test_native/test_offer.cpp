// test_offer.cpp: the ITEM OFFER and the endless zones' prep screen (game_offer.cpp), AUTO
// DIVE GEAR, AUTO-REDIVE and the pay bonus depth gear carries.
#include "test_gates.h"

using namespace mal;

namespace {
Game divingReadyGame(MemSaveStore* store = nullptr) {
    Game g{StartMode::Hatched, "bruinforce", store};
    for (int a = 0; a < kExplSectors; ++a) g.liveOperator().world.sectorCleared[a] = true;
    return g;
}
}  // namespace

// A bell and a device armed together pay their DIVE PAY added, for the dive they were
// armed for and only while it runs: a dive started with nothing armed pays nothing.
void test_dive_gear_pays_a_bonus() {
    Game g = divingReadyGame();
    g.inventory().add("kernel_bell", 1);           // +100
    g.inventory().add("deep_learning_module", 1);  // +50
    useItem(g, "kernel_bell");
    useItem(g, "deep_learning_module");
    CHECK(g.gearPayPct() == 0);       // armed, but nothing to pay yet
    g.startEndlessZone(kDeepWebZone);
    CHECK(g.exploreWalk().inDive());
    CHECK(g.gearPayPct() == 150);
    stopExplore(g);
    CHECK(g.gearPayPct() == 0);
    g.startEndlessZone(kDeepWebZone);                     // a fresh dive, nothing re-armed
    CHECK(g.gearPayPct() == 0);
}

// The walk's XP rate counts DIVE PAY. Both dives start at the same depth, so the pay is all
// that parts them, to within the rounding of one win's XP.
void test_dive_pay_shows_in_the_xp_rate() {
    Game g = divingReadyGame();
    g.startEndlessZone(kDeepWebZone);
    const int bare = g.exploreXpEfficiencyPct();
    stopExplore(g);
    g.inventory().add("deep_learning_module", 1);  // +50
    useItem(g, "deep_learning_module");
    g.startEndlessZone(kDeepWebZone);
    CHECK(g.gearPayPct() == 50);
    CHECK(std::abs(g.exploreXpEfficiencyPct() * 2 - bare * 3) <= 30);
}

// Without AUTO DIVE GEAR, starting a dive opens DIVE PREP on DIVE NOW, whatever the bag
// holds: four rows, so stocking more dive items adds nothing to press past. The default
// loadout arms nothing, so one B dives with nothing spent. C backs out with no dive.
void test_dive_prep_offer() {
    {
        Game g = divingReadyGame();
        g.inventory().add("backdoor_bell", 1);
        g.inventory().add("rootkit_bell", 1);
        g.inventory().add("kernel_bell", 1);
        g.inventory().add("deep_learning_module", 1);
        g.enterEndlessZone(kDeepWebZone);
        CHECK(g.nav() == Game::Nav::GearPrep);
        Framebuffer fb(kActiveW, kActiveH);
        g.render(fb);
        CHECK(hasDarkInk(fb, 0, 0, kActiveW, kActiveH));
        for (int i = 0; i < kGearPrepRows; ++i) g.onButton(press(Button::A));
        tapB(g);                                   // wrapped back round to DIVE NOW
        CHECK(g.exploreWalk().inDive());
        CHECK(g.inventory().count("kernel_bell") == 1);
        CHECK(g.gearPayPct() == 0);
    }
    {
        Game g = divingReadyGame();
        g.inventory().add("backdoor_bell", 1);
        g.enterEndlessZone(kDeepWebZone);
        tapC(g);
        CHECK(g.nav() != Game::Nav::GearPrep);
        CHECK(!g.exploreWalk().inDive());
        CHECK(g.inventory().count("backdoor_bell") == 1);
    }
    {
        // Nothing held: the screen still opens, since AUTO-REDIVE lives on it.
        Game g = divingReadyGame();
        g.enterEndlessZone(kDeepWebZone);
        CHECK(g.nav() == Game::Nav::GearPrep);
        tapB(g);
        CHECK(g.exploreWalk().inDive());
    }
}

// The loadout stands: set once, it arms every later dive and survives a reboot. BEST is
// the deepest bell held; an item pick arms that item while it lasts and nothing after.
void test_dive_loadout_stands() {
    MemSaveStore store;
    {
        Game g = divingReadyGame(&store);
        g.inventory().add("backdoor_bell", 1);
        g.inventory().add("kernel_bell", 2);
        g.inventory().add("deep_learning_module", 1);
        g.enterEndlessZone(kDeepWebZone);
        g.onButton(press(Button::A));              // BELL
        tapB(g);                                   // NONE -> BEST
        CHECK(g.operatorRecord().gear[kDeepWebZone].start.kind == GearPickKind::Best);
        g.onButton(press(Button::A));              // DEVICE
        tapB(g);                                   // NONE -> BEST
        tapB(g);                                   // BEST -> the module
        CHECK(g.operatorRecord().gear[kDeepWebZone].device.kind == GearPickKind::Item);
        CHECK(std::strcmp(g.operatorRecord().gear[kDeepWebZone].device.item->id, "deep_learning_module") == 0);
        tapC(g);                                   // backing out keeps the picks
        CHECK(!g.exploreWalk().inDive());
        CHECK(g.inventory().count("kernel_bell") == 2);

        g.enterEndlessZone(kDeepWebZone);
        CHECK(g.nav() == Game::Nav::GearPrep);
        tapB(g);                                   // lands on DIVE NOW again
        CHECK(g.exploreWalk().inDive());
        CHECK(g.inventory().count("kernel_bell") == 1);
        CHECK(g.inventory().count("backdoor_bell") == 1);
        CHECK(g.inventory().count("deep_learning_module") == 0);
        CHECK(g.gearPayPct() == 100 + 50);
        stopExplore(g);

        g.enterEndlessZone(kDeepWebZone);  // the module is gone: the bell alone
        tapB(g);
        CHECK(g.inventory().count("kernel_bell") == 0);
        CHECK(g.gearPayPct() == 100);
        stopExplore(g);
        g.tick(kSaveAutosaveMs + kHeartbeatMs);
    }
    Game g2(StartMode::Hatched, "bruinforce", &store);
    CHECK(g2.operatorRecord().gear[kDeepWebZone].start.kind == GearPickKind::Best);
    CHECK(g2.operatorRecord().gear[kDeepWebZone].device.kind == GearPickKind::Item);
    CHECK(std::strcmp(g2.operatorRecord().gear[kDeepWebZone].device.item->id, "deep_learning_module") == 0);
}

// Dive far below the pet's depth and lose, leaving `g` on the loss's readout.
static void loseADive(Game& g, uint32_t& t) {
    g.livePet().armed.gear[kDeepWebZone].startDepth = 4096;
    g.startEndlessZone(kDeepWebZone);
    CHECK(g.exploreWalk().streak == 4096);
    for (int i = 0; i < 400 && g.nav() != Game::Nav::Combat; ++i) {
        if (g.nav() == Game::Nav::Idle) pingExplore(g);
        else if (g.nav() == Game::Nav::Shop || g.nav() == Game::Nav::ModShop) tapC(g);
        else g.onButton(press(Button::B));
    }
    CHECK(g.nav() == Game::Nav::Combat);
    for (int i = 0; i < 600 && g.nav() == Game::Nav::Combat; ++i) g.tick(t += kHeartbeatMs);
    CHECK(g.combat().lostOrDrawn());
    CHECK(g.nav() == Game::Nav::PostEncounter && !g.exploreWalk().active);
}

// A crisis over the loss's readout ends AUTO-REDIVE's claim on the walk with everything
// else the walk held: no later fight starts a dive nobody asked for.
void test_a_crisis_calls_off_the_redive() {
    Game g{StartMode::Hatched, "phishlet"};
    g.seedRng(1);
    markEveryStoryRead(g);
    for (int a = 0; a < kExplSectors; ++a) g.liveOperator().world.sectorCleared[a] = true;
    g.toggleAutoRestart(kDeepWebZone);
    uint32_t t = 0;
    loseADive(g, t);
    g.model().setHunger(0);
    g.tick(t += kHeartbeatMs);
    CHECK(g.nav() == Game::Nav::ModalLockout);
    g.useItem(*g.content().item("decrypt_key"), ItemUseFrom::Lockout);
    CHECK(g.nav() == Game::Nav::Idle);
    g.startSubAreaBoss(0, 0);
    CHECK(g.nav() == Game::Nav::Combat);
    fightOut(g); t = g.nowMs();
    tapB(g);                                         // dismiss the verdict
    CHECK(g.nav() == Game::Nav::Idle && !g.exploreWalk().active);
}

// AUTO-REDIVE: a dive lost with it on starts the next one, geared by the loadout, as the
// loss's readout closes. Off, the loss ends it. A start far below the pet's depth is the
// deterministic loss. The walk overlay's AUTO row is the same switch while diving.
void test_auto_redive() {
    for (const bool on : {true, false}) {
        Game g{StartMode::Hatched, "phishlet"};
        g.seedRng(1);
        markEveryStoryRead(g);
        for (int a = 0; a < kExplSectors; ++a) g.liveOperator().world.sectorCleared[a] = true;
        if (on) {
            g.enterEndlessZone(kDeepWebZone);
            for (int i = 0; i < 3; ++i) g.onButton(press(Button::A));
            tapB(g);                               // AUTO-REDIVE on
            CHECK(g.operatorRecord().gear[kDeepWebZone].autoRestart);
            tapC(g);
        }
        uint32_t t = 0;
        loseADive(g, t);
        g.onButton(press(Button::B));              // close the readout
        CHECK(g.nav() == Game::Nav::Idle);
        CHECK(g.exploreWalk().inDive() == on);
        if (on) CHECK(g.exploreWalk().streak == 0);     // a fresh dive, no bell armed
    }
    {
        Game g = divingReadyGame();
        g.startEndlessZone(kDeepWebZone);
        CHECK(!g.operatorRecord().gear[kDeepWebZone].autoRestart);
        g.toggleAutoRestart(kDeepWebZone);
        CHECK(g.operatorRecord().gear[kDeepWebZone].autoRestart);
        CHECK(g.operatorRecord().autoProgress);  // the walk's own AUTO is untouched
    }
}

// AUTO-REDIVE without the rig's AUTO DIVE GEAR arms the standing loadout: with nothing picked,
// a bell in the bag stays there.
void test_a_redive_spends_only_what_the_loadout_says() {
    for (const GearPickKind pick : {GearPickKind::None, GearPickKind::Best}) {
        Game g{StartMode::Hatched, "phishlet"};
        g.seedRng(1);
        markEveryStoryRead(g);
        for (int a = 0; a < kExplSectors; ++a) g.liveOperator().world.sectorCleared[a] = true;
        g.toggleAutoRestart(kDeepWebZone);
        g.inventory().add("backdoor_bell", 1);
        g.liveOperator().gear[kDeepWebZone].start.kind = pick;
        uint32_t t = 0;
        loseADive(g, t);
        g.onButton(press(Button::B));
        const bool armed = pick == GearPickKind::Best;
        CHECK(g.exploreWalk().inDive() && (g.exploreWalk().streak > 0) == armed);
        CHECK(g.inventory().count("backdoor_bell") == (armed ? 0 : 1));
    }
}

// Each row says what it would do now, and C goes back where the screen was opened from.
void test_dive_prep_says_what_it_would_arm() {
    Game g = divingReadyGame();
    enterSubmenuId(g, SubmenuId::Expl);
    g.enterEndlessZone(kDeepWebZone);
    CHECK(shows(g, "NOTHING ARMED") && shows(g, "A LOSS ENDS IT"));
    CHECK(shows(g, "NONE") && !shows(g, "NONE HELD"));   // not asked for, which is not run out
    CHECK(!shows(g, "CHANGE"));
    // Every row can be used, so none is greyed for not being the one in focus.
    CHECK(says(g, "DIVE NOW", Pal::INK) && says(g, "DEVICE", Pal::INK));
    g.inventory().add("backdoor_bell", 2);
    tapA(g);
    tapB(g);                                       // BELL: BEST
    CHECK(shows(g, "CHANGE") && shows(g, "Backdoor Bell x2"));
    CHECK(shows(g, "ARMS THE BELL") && !shows(g, "NONE HELD"));
    CHECK(!shows(g, "B steps the pick"));          // the bell's own words instead
    tapA(g);
    tapB(g);                                       // DEVICE: BEST, and none in the bag
    CHECK(shows(g, "NONE HELD") && shows(g, "ARMS THE BELL"));
    CHECK(shows(g, "B steps the pick"));
    g.inventory().add("deep_learning_module", 1);
    CHECK(shows(g, "ARMS BELL + DEVICE"));
    tapB(g);                                       // the module by name, then spent
    CHECK(g.operatorRecord().gear[kDeepWebZone].device.kind == GearPickKind::Item);
    g.inventory().remove("deep_learning_module", 1);
    CHECK(shows(g, "SET") && shows(g, "Deep-Learning Module x0"));
    tapA(g);
    tapB(g);
    CHECK(shows(g, "A LOSS STARTS AGAIN") && shows(g, "ON"));
    tapC(g);
    CHECK(g.nav() == Game::Nav::Submenu);
}

// AUTO DIVE GEAR's three positions. YES arms the deepest bell and the strongest device
// with no screen, leaving the shallower bell in the bag; ASK is DIVE PREP; NO dives
// with nothing armed. The position survives a reboot.
void test_auto_dive_gear_modes() {
    MemSaveStore store;
    {
        Game g = divingReadyGame(&store);
        g.liveOperator().bits = kRigAutoDiveGearCost;
        g.buyRigUpgrade(kRigRowAutoDiveGear);
        CHECK(g.rig().serviceMode(kRigRowAutoDiveGear) == ServiceMode::On);
        CHECK(std::strcmp(g.rig().serviceWord(kRigRowAutoDiveGear), "YES") == 0);
        g.inventory().add("backdoor_bell", 1);
        g.inventory().add("kernel_bell", 1);
        g.inventory().add("deep_learning_module", 1);

        g.enterEndlessZone(kDeepWebZone);                    // YES
        CHECK(g.exploreWalk().inDive());
        CHECK(g.inventory().count("kernel_bell") == 0);
        CHECK(g.inventory().count("backdoor_bell") == 1);
        CHECK(g.inventory().count("deep_learning_module") == 0);
        CHECK(g.gearPayPct() == 100 + 50);
        stopExplore(g);

        g.toggleRigService(kRigRowAutoDiveGear);   // -> ASK
        CHECK(g.rig().serviceMode(kRigRowAutoDiveGear) == ServiceMode::Ask);
        g.enterEndlessZone(kDeepWebZone);
        CHECK(g.nav() == Game::Nav::GearPrep);
        tapC(g);

        g.toggleRigService(kRigRowAutoDiveGear);   // -> NO
        CHECK(g.rig().serviceMode(kRigRowAutoDiveGear) == ServiceMode::Off);
        g.enterEndlessZone(kDeepWebZone);
        CHECK(g.exploreWalk().inDive());
        CHECK(g.inventory().count("backdoor_bell") == 1);
        CHECK(g.gearPayPct() == 0);
        stopExplore(g);

        g.toggleRigService(kRigRowAutoDiveGear);   // NO -> YES
        CHECK(g.rig().serviceMode(kRigRowAutoDiveGear) == ServiceMode::On);
        g.toggleRigService(kRigRowAutoDiveGear);   // -> ASK, and keep it there
        g.tick(kSaveAutosaveMs + kHeartbeatMs);
    }
    Game g2(StartMode::Hatched, "bruinforce", &store);
    CHECK(g2.rig().serviceMode(kRigRowAutoDiveGear) == ServiceMode::Ask);
}

// An egg at rest offers the Boot Accelerator once: B spends it and cuts the row's own
// minutes off the clock; C is "not now", and the egg doesn't ask again.
void test_egg_offers_the_accelerator() {
    {
        Game g;
        if (g.inLineSelect()) g.onButton(press(Button::B));
        settleDecryption(g);
        CHECK(g.inventory().count("boot_accelerator") == 1);   // the starting kit
        g.tick(1000);
        CHECK(g.nav() == Game::Nav::ItemOffer);
        const uint32_t before = g.petRecord().bootHatchRemainMs;
        tapB(g);
        CHECK(g.inventory().count("boot_accelerator") == 0);
        CHECK(g.petRecord().bootHatchRemainMs == before - 10u * 60u * 1000u);
        CHECK(g.nav() == Game::Nav::Idle);
    }
    {
        Game g;
        if (g.inLineSelect()) g.onButton(press(Button::B));
        settleDecryption(g);
        g.tick(1000);
        CHECK(g.nav() == Game::Nav::ItemOffer);
        tapC(g);
        CHECK(g.nav() == Game::Nav::Idle);
        g.tick(2000);
        CHECK(g.nav() == Game::Nav::Idle);
        CHECK(g.inventory().count("boot_accelerator") == 1);
    }
}

// Each endless zone has gear of its own: a spool and a harness arm the Crawl and leave the
// Dive as it was, CRAWL PREP offers only them, and its loadout and AUTO-RECRAWL stand apart
// from the Dive's across a reload.
void test_the_crawl_has_its_own_gear() {
    MemSaveStore store;
    Game g = divingReadyGame(&store);
    g.livePet().bestDepth[kDarkWebZone] = 90;
    for (const char* id : {"kernel_bell", "deep_learning_core", "proxy_spool", "bookmark_spool",
                           "dual_thread_harness"})
        g.inventory().add(id, 1);
    useItem(g, "bookmark_spool");
    useItem(g, "dual_thread_harness");
    CHECK(g.armedStartDepth(kDarkWebZone) == 90 && g.armedStartDepth(kDeepWebZone) == -1);
    useItem(g, "proxy_spool");                       // shallower than what is armed: refused
    CHECK(g.inventory().count("proxy_spool") == 1);
    useItem(g, "kernel_bell");                       // the other zone's, so nothing to beat
    CHECK(g.inventory().count("kernel_bell") == 0);

    g.startEndlessZone(kDeepWebZone);
    CHECK(g.exploreWalk().streak == 64 && g.exploreWalk().arming.depthMultiplier == 1);
    stopExplore(g);
    g.startEndlessZone(kDarkWebZone);
    CHECK(g.exploreWalk().streak == 90 && g.exploreWalk().arming.depthMultiplier == 2);
    CHECK(g.gearPayPct() == 100 + 50);
    stopExplore(g);

    g.enterEndlessZone(kDarkWebZone);
    CHECK(g.nav() == Game::Nav::GearPrep);
    tapA(g);
    tapB(g);                                         // SPOOL: BEST
    tapA(g);
    tapB(g);                                         // HARNESS: BEST, and none is held
    tapA(g);
    tapB(g);                                         // AUTO-RECRAWL
    CHECK(g.operatorRecord().gear[kDeepWebZone].start.kind == GearPickKind::None);
    CHECK(!g.operatorRecord().gear[kDeepWebZone].autoRestart);
    CHECK(g.saveNow());
    const Game back(StartMode::Hatched, "paypup", &store);
    CHECK(back.operatorRecord().gear[kDarkWebZone].start.kind == GearPickKind::Best);
    CHECK(back.operatorRecord().gear[kDarkWebZone].autoRestart);
    tapA(g);
    tapB(g);                                         // CRAWL NOW
    CHECK(g.exploreWalk().zone() == &kDarkWebCrawl && g.exploreWalk().streak == 16);
}

// Each zone's auto-gear service is bought on its own and gears its own zone alone.
void test_auto_gear_is_bought_per_zone() {
    for (const int owned : {kDeepWebZone, kDarkWebZone}) {
        Game g = divingReadyGame();
        for (const char* id : {"backdoor_bell", "proxy_spool"}) g.inventory().add(id, 1);
        g.liveOperator().bits = kRigAutoDiveGearCost + kRigAutoCrawlGearCost;
        g.buyRigUpgrade(kAutoGearRows[owned]);
        const int other = owned == kDeepWebZone ? kDarkWebZone : kDeepWebZone;
        CHECK(!g.rig().serviceOwned(kAutoGearRows[other]));
        g.enterEndlessZone(other);
        CHECK(g.nav() == Game::Nav::GearPrep);
        tapC(g);
        g.enterEndlessZone(owned);
        CHECK(g.exploreWalk().zone() == kEndlessZones[owned] && g.exploreWalk().streak == 16);
    }
}

// A pet whose record is exactly the bell's depth has two starts worth the same, and BEST must
// not flicker between them: the first in the bag is the one spent.
void test_two_equal_starts_arm_the_first_held() {
    const ContentRegistry reg = ContentRegistry::embedded();
    const ItemDef* bell = reg.item("kernel_bell");         // starts at 64
    const ItemDef* checkpoint = reg.item("zeroday_bell");  // starts at the record
    CHECK(bell && checkpoint);
    if (!bell || !checkpoint) return;
    const GearChoices::For start{kDeepWebZone, GearSlot::Start, 64};
    CHECK(GearChoices({bell, checkpoint}, start).best() == bell);
    CHECK(GearChoices({checkpoint, bell}, start).best() == checkpoint);
}
