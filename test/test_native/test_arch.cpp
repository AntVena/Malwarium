// test_arch.cpp: native gates for moving pets on and off the ARCH rack, and for the screen
// that does it.
#include "test_gates.h"

using namespace mal;
using Nav = Game::Nav;

namespace {

// Open the group holding `creatureId` and stand on its first row.
void openShelfOf(Game& g, const char* creatureId) {
    enterArchStoredPet(g, creatureId);
    tapC(g);
    CHECK(g.nav() == Nav::Submenu && g.archScreen().view() == ArchView::List);
}

int cursorOf(const Game& g) {
    // The rack is read for the pet's own level, which each gate here makes unique.
    return g.archSaleSheet().level;
}

}  // namespace

// What a swap, a release or a sale did to the rack is on flash before the player can pull
// the plug, not at the next autosave.
void test_moving_a_pet_off_the_rack_is_saved_at_once() {
    struct Move { const char* name; void (*act)(Game&); const char* active; int racked; };
    static const Move kMoves[] = {
        {"deploy", [](Game& g) { enterArchStoredPet(g, "goliauth"); }, "goliauth", 1},
        {"release", [](Game& g) { enterArchStoredPet(g, "goliauth"); tapA(g); }, "paypup", 0},
        {"sell", [](Game& g) { enterArchSale(g, "goliauth"); }, "paypup", 0},
    };
    for (const Move& m : kMoves) {
        MemSaveStore store;
        Game g(StartMode::Hatched, "paypup", &store);
        g.stockRack("goliauth");
        CHECK(g.saveNow());
        m.act(g);
        archConfirmAction(g);
        const Game after(StartMode::FreshHatch, "paypup", &store);
        if (!after.pet() || std::strcmp(after.pet()->id, m.active) != 0 ||
            after.rackCount() != m.racked)
            std::printf("  %s was not saved\n", m.name);
        CHECK(after.pet() && std::strcmp(after.pet()->id, m.active) == 0);
        CHECK(after.rackCount() == m.racked);
    }
}

// A swap can put the active pet down beside a twin, and that pair counts like any other.
void test_a_swap_that_makes_a_pair_counts_as_one() {
    Game g{StartMode::Hatched, "paypup"};
    g.stockRack("paypup");
    g.stockRack("goliauth");
    CHECK(!earned(g, ach::kSecondInstance));
    enterArchStoredPet(g, "goliauth");
    archConfirmAction(g);
    CHECK(g.rackCount() == 2 && earned(g, ach::kSecondInstance));
}

// The Script a Reimage hands back starts its stage over, with nothing left in the port to
// steer it: neither the Daemon's hours nor its spent device decide the retry.
void test_a_reimaged_pet_starts_its_script_over() {
    Game g{StartMode::Hatched, "extorgi"};
    uint32_t t = 0;
    for (int i = 0; i < 4; ++i) {
        g.model().setHunger(100);
        g.tick(t += 60000);
    }
    g.livePet().usb = {UsbDevice::Halt};
    g.stockRack("extorgi");
    enterArchSale(g, "extorgi");
    tapA(g);
    archConfirmAction(g);
    CHECK(g.pet() && std::strcmp(g.pet()->id, "barkmail") == 0);
    CHECK(g.petRecord().stageEnteredMs == t);
    CHECK(g.petRecord().usb.empty());
}

// The headstone a sale leaves carries the pet's own generation.
void test_a_sold_daemons_record_keeps_its_generation() {
    Game g{StartMode::Hatched, "goliauth"};
    g.livePet().generation = 7;
    enterArchNewEgg(g);
    pickFirstEggLine(g);
    enterArchSale(g, "goliauth");
    archConfirmAction(g);
    CHECK(g.operatorRecord().arch.records.size() == 1);
    CHECK(g.operatorRecord().arch.records[0].generation == 7);
}

// Release throws a pet away, so it is never what a freshly opened page is standing on, even
// when it was chosen on the last one. The SELL page goes back to Bits the same way.
void test_every_arch_page_opens_on_its_safe_action() {
    Game g{StartMode::Hatched, "paypup"};
    g.stockRack("goliauth");
    enterArchStoredPet(g, "goliauth");
    tapA(g);                                      // Deploy -> Release, then think better of it
    tapC(g);
    tapB(g);
    archConfirmAction(g);
    CHECK(g.pet() && std::strcmp(g.pet()->id, "goliauth") == 0 && g.rackCount() == 1);

    g.stockRack("goliauth");
    enterArchSale(g, "goliauth");
    tapA(g);
    CHECK(g.archSaleSheet().focus == SaleOffer::Reimage);
    tapC(g);
    tapB(g);
    CHECK(g.archSaleSheet().focus == SaleOffer::Bits);
}

// A full rack has nowhere to set the active pet aside, so neither page that would do it
// offers a confirm. With no active pet nothing needs setting aside, and the egg is laid.
void test_a_full_rack_opens_no_confirm_it_cannot_keep() {
    Game g{StartMode::Hatched, "paypup"};
    while (g.rackCount() < g.rig().rackSlots()) g.stockRack("cryptoshell");
    Framebuffer before(kActiveW, kActiveH), after(kActiveW, kActiveH);
    const auto refuses = [&] {
        g.render(before);
        tapB(g);
        g.render(after);
        CHECK(g.nav() == Nav::Detail);
        CHECK(std::memcmp(before.data(), after.data(), kActiveW * kActiveH * 2) == 0);
    };
    enterArchActivePet(g);
    refuses();
    archBackToIdle(g);
    enterSubmenuId(g, SubmenuId::Arch);
    tapB(g);                                      // NEW EGG
    refuses();

    Game parked{StartMode::Hatched, "paypup"};
    parked.unlockAchievement(ach::kDeepWebDepth8);   // a choice of line, so C can back out
    while (parked.rackCount() < parked.rig().rackSlots() - 1) parked.stockRack("cryptoshell");
    enterArchNewEgg(parked);
    tapC(parked);
    CHECK(!parked.pet() && parked.rackCount() == parked.rig().rackSlots());
    tapB(parked);
    archConfirmAction(parked);
    CHECK(parked.inLineSelect());
}

// The list's cursor: a held A walks it, and it is back on the first row whenever the list it
// was walking is no longer the one on screen.
void test_the_arch_cursor_follows_the_list_it_is_on() {
    Game g{StartMode::Hatched, "paypup"};
    for (const int level : {11, 12, 13}) g.stockRack("goliauth", level);
    uint32_t t = 0;
    g.tick(t);
    enterArchSellList(g);
    CHECK(cursorOf(g) == 11);
    g.onButton(press(Button::A));
    g.tick(t += kListRepeatDelayMs);
    g.tick(t += 1);
    g.onButton(lift(Button::A));
    CHECK(cursorOf(g) == 13);
    tapB(g);
    archConfirmAction(g);                         // the last row sold: the list is shorter
    CHECK(g.rackCount() == 2 && cursorOf(g) == 11);
    tapA(g);
    tapC(g);
    tapB(g);                                      // out to the picker and back in
    CHECK(cursorOf(g) == 11);

    openShelfOf(g, "goliauth");
    tapA(g);
    tapB(g);
    tapA(g);
    archConfirmAction(g);                         // Release the last row of a family's shelf
    CHECK(g.rackCount() == 1 && g.nav() == Nav::Submenu && g.archFocusedPetId());
}

// C leaves every page ARCH opens, whatever its row turned out to hold.
void test_c_backs_out_of_every_arch_page() {
    Game g{StartMode::Hatched, "paypup"};
    g.stockRack("goliauth");
    const auto leaves = [&](int pickRow) {
        archBackToIdle(g);
        enterSubmenuId(g, SubmenuId::Arch);
        for (int i = 0; i < pickRow; ++i) tapA(g);
        tapB(g);
        if (g.nav() != Nav::Detail) tapB(g);
        if (g.nav() != Nav::Detail) return false;   // an empty shelf opens no page
        tapC(g);
        CHECK(g.nav() == Nav::Submenu);
        return true;
    };
    int pages = 0;
    for (int i = 0; i < g.archPickRowCount(); ++i) pages += leaves(i);
    CHECK(pages == 4);                              // NEW EGG, ACTIVE, one family, SELL
    enterArchSale(g, "goliauth");
    archConfirmAction(g);
    pages = 0;
    for (int i = 0; i < g.archPickRowCount(); ++i) pages += leaves(i);
    CHECK(pages == 3);                              // NEW EGG, ACTIVE, RECORDS
}

// Whichever Daemon is active, its twin can be spent to take it back to a Script it grew from.
void test_every_daemon_has_a_script_to_go_back_to() {
    const ContentRegistry reg = ContentRegistry::embedded();
    for (const CreatureDef* d : reg.allCreatures()) {
        if (d->stage != Stage::Daemon) continue;
        Game g{StartMode::Hatched, d->id};
        g.stockRack(d->id);
        enterArchSale(g, d->id);
        tapA(g);
        CHECK(g.archSaleSheet().focus == SaleOffer::Reimage);
        archConfirmAction(g);
        CHECK(g.pet()->stage == Stage::Script);
    }
}

// Within its line a reimaged pet keeps a move a Script may still hold, where the player put it.
void test_a_reimaged_pet_keeps_the_moves_it_can_hold() {
    Game g{StartMode::Hatched, "extorgi"};
    g.livePet().moves.grant("double_extortion");
    g.livePet().moves.equip(0, "double_extortion");
    g.stockRack("extorgi");
    enterArchSale(g, "extorgi");
    tapA(g);
    archConfirmAction(g);
    CHECK(g.pet()->stage == Stage::Script);
    CHECK(std::strcmp(g.petRecord().moves.equipped(0), "double_extortion") == 0);
}

// An egg has no care errors to clear, and the counter says that is why.
void test_a_hotfix_needs_a_pet_and_not_an_egg() {
    Game g{StartMode::Hatched, "goliauth"};
    enterArchNewEgg(g);
    pickFirstEggLine(g);
    CHECK(g.petRecord().inEggPhase());
    enterArchSale(g, "goliauth");
    const auto offer = g.archSaleSheet().offers[static_cast<int>(SaleOffer::Hotfix)];
    CHECK(!offer.available && std::strcmp(offer.value, "NO ACTIVE PET") == 0);
}

// A shelf says how full the rack is and which row it is on, and the SELL page what each trade
// pays, who gets the patch, and which answer the confirm is standing on.
void test_arch_pages_say_what_is_on_the_table() {
    Game g{StartMode::Hatched, "paypup"};
    for (const int level : {11, 12}) g.stockRack("goliauth", level);
    g.model().addCareMistake();
    enterArchSellList(g);
    CHECK(shows(g, fmt("SLOTS 2/%d", g.rig().rackSlots()).c_str()));
    CHECK(shows(g, "LV 11") && shows(g, "LV 12") && !shows(g, "FROZEN"));
    const Framebuffer first = rendered(g);
    tapA(g);
    CHECK(!sameFrame(first, rendered(g)));
    tapB(g);
    CHECK(shows(g, "LV 12"));
    CHECK(says(g, fmt("+%d B", daemonSaleBits(12)).c_str(), Pal::INK_DIM));
    CHECK(says(g, fmt("FOR %s", g.pet()->displayName).c_str(), Pal::INK_DIM));
    tapB(g);
    CHECK(says(g, "FOR BITS?", Pal::INK));
    const Framebuffer cancel = rendered(g);
    tapA(g);
    CHECK(!sameFrame(cancel, rendered(g)));

    openShelfOf(g, "goliauth");
    CHECK(shows(g, "FROZEN") && !shows(g, "LV 11"));
    g.livePet().generation = 7;
    enterArchActivePet(g);
    CHECK(shows(g, "GEN 7"));
    tapB(g);
    const Framebuffer keep = rendered(g);
    tapA(g);
    CHECK(!sameFrame(keep, rendered(g)));
}
