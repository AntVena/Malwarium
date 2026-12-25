// test_offer.cpp: the ITEM OFFER and DIVE PREP (game_offer.cpp), AUTO DIVE GEAR, AUTO-REDIVE
// and the DIVE PAY
// bonus a bell or Deep-Learning device carries.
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
    CHECK(g.diveRewardBonusPct() == 0);       // armed, but nothing to pay yet
    g.startDeepWebDive();
    CHECK(g.exploreWalk().inDive());
    CHECK(g.diveRewardBonusPct() == 150);
    stopExplore(g);
    CHECK(g.diveRewardBonusPct() == 0);
    g.startDeepWebDive();                     // a fresh dive, nothing re-armed
    CHECK(g.diveRewardBonusPct() == 0);
}

// The walk's XP rate counts DIVE PAY. Both dives start at the same depth, so the pay is all
// that parts them, to within the rounding of one win's XP.
void test_dive_pay_shows_in_the_xp_rate() {
    Game g = divingReadyGame();
    g.startDeepWebDive();
    const int bare = g.exploreXpEfficiencyPct();
    stopExplore(g);
    g.inventory().add("deep_learning_module", 1);  // +50
    useItem(g, "deep_learning_module");
    g.startDeepWebDive();
    CHECK(g.diveRewardBonusPct() == 50);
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
        g.offerThenDive();
        CHECK(g.nav() == Game::Nav::DivePrep);
        Framebuffer fb(kActiveW, kActiveH);
        g.render(fb);
        CHECK(hasDarkInk(fb, 0, 0, kActiveW, kActiveH));
        for (int i = 0; i < kDivePrepRows; ++i) g.onButton(press(Button::A));
        tapB(g);                                   // wrapped back round to DIVE NOW
        CHECK(g.exploreWalk().inDive());
        CHECK(g.inventory().count("kernel_bell") == 1);
        CHECK(g.diveRewardBonusPct() == 0);
    }
    {
        Game g = divingReadyGame();
        g.inventory().add("backdoor_bell", 1);
        g.offerThenDive();
        tapC(g);
        CHECK(g.nav() != Game::Nav::DivePrep);
        CHECK(!g.exploreWalk().inDive());
        CHECK(g.inventory().count("backdoor_bell") == 1);
    }
    {
        // Nothing held: the screen still opens, since AUTO-REDIVE lives on it.
        Game g = divingReadyGame();
        g.offerThenDive();
        CHECK(g.nav() == Game::Nav::DivePrep);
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
        g.offerThenDive();
        g.onButton(press(Button::A));              // BELL
        tapB(g);                                   // NONE -> BEST
        CHECK(g.operatorRecord().dive.bell.kind == DivePickKind::Best);
        g.onButton(press(Button::A));              // DEVICE
        tapB(g);                                   // NONE -> BEST
        tapB(g);                                   // BEST -> the module
        CHECK(g.operatorRecord().dive.device.kind == DivePickKind::Item);
        CHECK(std::strcmp(g.operatorRecord().dive.device.item->id, "deep_learning_module") == 0);
        tapC(g);                                   // backing out keeps the picks
        CHECK(!g.exploreWalk().inDive());
        CHECK(g.inventory().count("kernel_bell") == 2);

        g.offerThenDive();
        CHECK(g.nav() == Game::Nav::DivePrep);
        tapB(g);                                   // lands on DIVE NOW again
        CHECK(g.exploreWalk().inDive());
        CHECK(g.inventory().count("kernel_bell") == 1);
        CHECK(g.inventory().count("backdoor_bell") == 1);
        CHECK(g.inventory().count("deep_learning_module") == 0);
        CHECK(g.diveRewardBonusPct() == 100 + 50);
        stopExplore(g);

        g.offerThenDive();                         // the module is gone: the bell alone
        tapB(g);
        CHECK(g.inventory().count("kernel_bell") == 0);
        CHECK(g.diveRewardBonusPct() == 100);
        stopExplore(g);
        g.tick(kSaveAutosaveMs + kHeartbeatMs);
    }
    Game g2(StartMode::Hatched, "bruinforce", &store);
    CHECK(g2.operatorRecord().dive.bell.kind == DivePickKind::Best);
    CHECK(g2.operatorRecord().dive.device.kind == DivePickKind::Item);
    CHECK(std::strcmp(g2.operatorRecord().dive.device.item->id, "deep_learning_module") == 0);
}

// Dive far below the pet's depth and lose, leaving `g` on the loss's readout.
static void loseADive(Game& g, uint32_t& t) {
    g.livePet().armed.deepWebStartDepth = 4096;
    g.startDeepWebDive();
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
    g.toggleAutoRedive();
    uint32_t t = 0;
    loseADive(g, t);
    g.model().setHunger(0);
    g.tick(t += kHeartbeatMs);
    CHECK(g.nav() == Game::Nav::ModalLockout);
    g.useItem(*g.content().item("decrypt_key"), ItemUseFrom::Lockout);
    CHECK(g.nav() == Game::Nav::Idle);
    g.startSubAreaBoss(0, 0);
    CHECK(g.nav() == Game::Nav::Combat);
    for (int i = 0; i < 900 && g.combat().outcome() == Combat::Outcome::Ongoing; ++i)
        g.tick(t += kHeartbeatMs);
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
            g.offerThenDive();
            for (int i = 0; i < 3; ++i) g.onButton(press(Button::A));
            tapB(g);                               // AUTO-REDIVE on
            CHECK(g.operatorRecord().dive.autoRedive);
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
        g.startDeepWebDive();
        CHECK(!g.operatorRecord().dive.autoRedive);
        g.toggleAutoRedive();
        CHECK(g.operatorRecord().dive.autoRedive);
        CHECK(g.operatorRecord().autoProgress);  // the walk's own AUTO is untouched
    }
}

// AUTO-REDIVE without the rig's AUTO DIVE GEAR arms the standing loadout: with nothing picked,
// a bell in the bag stays there.
void test_a_redive_spends_only_what_the_loadout_says() {
    for (const DivePickKind pick : {DivePickKind::None, DivePickKind::Best}) {
        Game g{StartMode::Hatched, "phishlet"};
        g.seedRng(1);
        markEveryStoryRead(g);
        for (int a = 0; a < kExplSectors; ++a) g.liveOperator().world.sectorCleared[a] = true;
        g.toggleAutoRedive();
        g.inventory().add("backdoor_bell", 1);
        g.liveOperator().dive.bell.kind = pick;
        uint32_t t = 0;
        loseADive(g, t);
        g.onButton(press(Button::B));
        const bool armed = pick == DivePickKind::Best;
        CHECK(g.exploreWalk().inDive() && (g.exploreWalk().streak > 0) == armed);
        CHECK(g.inventory().count("backdoor_bell") == (armed ? 0 : 1));
    }
}

// Each row says what it would do now, and C goes back where the screen was opened from.
void test_dive_prep_says_what_it_would_arm() {
    Game g = divingReadyGame();
    enterSubmenuId(g, SubmenuId::Expl);
    g.offerThenDive();
    CHECK(shows(g, "NOTHING ARMED") && shows(g, "A LOSS ENDS IT"));
    CHECK(!shows(g, "CHANGE"));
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
    CHECK(g.operatorRecord().dive.device.kind == DivePickKind::Item);
    g.inventory().remove("deep_learning_module", 1);
    CHECK(shows(g, "SET") && shows(g, "Deep-Learning Module x0"));
    tapA(g);
    tapB(g);
    CHECK(shows(g, "A LOSS DIVES AGAIN") && shows(g, "ON"));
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
        CHECK(g.operatorRecord().rig.serviceMode(kRigRowAutoDiveGear) == Game::ServiceMode::On);
        CHECK(std::strcmp(g.operatorRecord().rig.serviceWord(kRigRowAutoDiveGear), "YES") == 0);
        g.inventory().add("backdoor_bell", 1);
        g.inventory().add("kernel_bell", 1);
        g.inventory().add("deep_learning_module", 1);

        g.offerThenDive();                    // YES
        CHECK(g.exploreWalk().inDive());
        CHECK(g.inventory().count("kernel_bell") == 0);
        CHECK(g.inventory().count("backdoor_bell") == 1);
        CHECK(g.inventory().count("deep_learning_module") == 0);
        CHECK(g.diveRewardBonusPct() == 100 + 50);
        stopExplore(g);

        g.toggleRigService(kRigRowAutoDiveGear);   // -> ASK
        CHECK(g.operatorRecord().rig.serviceMode(kRigRowAutoDiveGear) == Game::ServiceMode::Ask);
        g.offerThenDive();
        CHECK(g.nav() == Game::Nav::DivePrep);
        tapC(g);

        g.toggleRigService(kRigRowAutoDiveGear);   // -> NO
        CHECK(g.operatorRecord().rig.serviceMode(kRigRowAutoDiveGear) == Game::ServiceMode::Off);
        g.offerThenDive();
        CHECK(g.exploreWalk().inDive());
        CHECK(g.inventory().count("backdoor_bell") == 1);
        CHECK(g.diveRewardBonusPct() == 0);
        stopExplore(g);

        g.toggleRigService(kRigRowAutoDiveGear);   // NO -> YES
        CHECK(g.operatorRecord().rig.serviceMode(kRigRowAutoDiveGear) == Game::ServiceMode::On);
        g.toggleRigService(kRigRowAutoDiveGear);   // -> ASK, and keep it there
        g.tick(kSaveAutosaveMs + kHeartbeatMs);
    }
    Game g2(StartMode::Hatched, "bruinforce", &store);
    CHECK(g2.operatorRecord().rig.serviceMode(kRigRowAutoDiveGear) == Game::ServiceMode::Ask);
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
