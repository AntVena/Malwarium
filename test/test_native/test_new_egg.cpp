// test_new_egg.cpp: native gates for the way from one pet to the next egg: what a reset
// keeps and forgets, the choice of a line, and each screen opening afresh for the new egg
// (game_reset.cpp, game_hatch.cpp, line_select_screen.cpp, item_offer_screen.cpp).
#include "test_gates.h"

#include "duel_pair.h"

using namespace mal;
using Nav = Game::Nav;

namespace {

// Lay the first line's egg and settle its board.
void layFirst(Game& g, uint32_t& t) {
    pickFirstEggLine(g);
    g.tick(t += 1);
    CHECK(g.nav() == Nav::Idle && g.petRecord().inEggPhase());
}

void crackOpen(Game& g, uint32_t& t) {
    g.accelerateEggHatch(g.petRecord().bootHatchRemainMs - kHatchRevealMs / 2);
    while (g.achBannerHeld()) g.dismissAchievementBanner();
    g.onButton(chordAC());
    CHECK(g.nav() == Nav::ModalHatchReveal);
}

}  // namespace

// Power lost while a line is being chosen costs nothing: the operator is on flash, and the
// boot comes back to the choice.
void test_a_reset_is_safe_at_the_choice_of_line() {
    MemSaveStore store;
    Game g(StartMode::Hatched, "paypup", &store);
    earnEveryLine(g);
    g.liveOperator().bits = 4321;
    CHECK(g.setHackerTag("NEO"));
    g.executeFactoryReset(FactoryScope::ResetPet);
    CHECK(g.nav() == Nav::ModalLineSelect);
    Game after(StartMode::Hatched, "paypup", &store);
    CHECK(after.nav() == Nav::ModalLineSelect && !after.pet());
    CHECK(after.operatorRecord().bits == 4321);
    CHECK(std::strcmp(after.operatorRecord().hackerTag, "NEO") == 0);
}

// Both resets start the pet's side over; the wipe leaves nothing of the operator's either,
// down to a banner still up and the copy on flash when no write can land.
void test_a_wipe_leaves_nothing_behind() {
    RefusingSaveStore store;
    Game g(StartMode::Hatched, "paypup", &store);
    uint32_t t = 0;
    g.setLinkMode(LinkMode::On);
    g.inventory().add("kernel_bell", 3);
    g.livePet().mods = ModSlots{};
    g.airwaves().handshakes().insert(7);
    g.forceDefragFailure();
    earnEveryLine(g);
    g.unlockAchievement(ach::kFlawlessRun);
    for (int i = 0; i < 40 && !g.achBanner(); ++i) g.tick(t += kHeartbeatMs);
    CHECK(g.achBanner() && logged(g, "FAILED DEFRAG") && g.saveNow());
    store.refuse = true;
    g.executeFactoryReset(FactoryScope::WipeEverything);
    CHECK(store.bytes().empty());
    CHECK(!g.airwaves().handshakes().contains(7));
    CHECK(!g.achBanner() && g.settingsRecord().link == LinkMode::Off);
    CHECK(g.inventory().count("kernel_bell") == 0 && !logged(g, "FAILED DEFRAG"));
    const ModSlots kit = ModSlots::starting();
    for (int i = 0; i < kModSlots; ++i)
        CHECK(g.petRecord().mods.equipped(i) == kit.equipped(i));
}

void test_the_line_choice_names_the_way_back() {
    Game g{StartMode::Hatched, "paypup"};
    earnEveryLine(g);
    g.resetToHatch();
    CHECK(shows(g, "HATCH") && !shows(g, "BACK"));
    tapC(g);
    CHECK(g.nav() == Nav::ModalLineSelect);
    // The marked line is the one B lays.
    CHECK(finds(rendered(g), "RANSOMWARE", palColor(Pal::INK)));
    tapA(g);
    CHECK(finds(rendered(g), "RANSOMWARE", palColor(Pal::INK_DIM)));

    Game racked{StartMode::Hatched, "paypup"};
    earnEveryLine(racked);
    enterArchNewEgg(racked);
    CHECK(shows(racked, "HATCH") && shows(racked, "BACK"));
    tapC(racked);
    CHECK(racked.nav() == Nav::Submenu);
}

// What the last egg left on a screen is not where the next one starts.
void test_each_egg_starts_its_screens_afresh() {
    Game g{StartMode::Hatched, "paypup"};
    uint32_t t = 0;
    earnEveryLine(g);
    for (int egg = 0; egg < 2; ++egg) {
        g.resetToHatch();
        tapA(g);                                     // left on the second line
        g.resetToHatch();
        CHECK(g.nav() == Nav::ModalLineSelect);
        CHECK(finds(rendered(g), "RANSOMWARE", palColor(Pal::INK)));   // the first line, marked
        tapA(g);
        CHECK(!finds(rendered(g), "RANSOMWARE", palColor(Pal::INK)));
        tapC(g);                                     // no pet to go back to: still here
        for (int i = 0; !finds(rendered(g), "RANSOMWARE", palColor(Pal::INK)); ++i) {
            CHECK(i < 8);
            if (i == 8) return;
            tapA(g);
        }
        tapB(g);
        settleDecryption(g);
        g.tick(t += 1);
        CHECK(g.nav() == Nav::ItemOffer && shows(g, "USE"));
        tapA(g);                                     // NOT NOW, and B there leaves
        CHECK(shows(g, "GO") && !shows(g, "USE"));
        tapB(g);
        CHECK(g.nav() == Nav::Idle && g.inventory().count("boot_accelerator") == 1);
        crackOpen(g, t);
        CHECK(g.hatchRevealFrame() == 0);
        for (int i = 0; i < 40 && g.petRecord().inEggPhase(); ++i) g.tick(t += kHeartbeatMs);
        CHECK(g.petRecord().hatched());
    }
}

// The line picker names every line, one under another, with the marked one in the brighter ink
// behind a cursor.
void test_line_picker_marks_one_line() {
    Game g{StartMode::Hatched, "paypup"};
    earnEveryLine(g);
    g.resetToHatch();
    const auto lines = g.operatorRecord().eggLines(g.content());
    CHECK(lines.size() > 1);
    for (std::size_t on = 0; on < lines.size(); ++on, tapA(g)) {
        const Framebuffer fb = rendered(g);
        CHECK(finds(fb, "NEW SPECIMEN", palColor(Pal::INK)));
        CHECK(finds(fb, "CHOOSE A LINE TO DECRYPT", palColor(Pal::INK_DIM)));
        int last = 0;
        for (std::size_t i = 0; i < lines.size(); ++i) {
            int y = 0;
            CHECK(finds(fb, lines[i]->displayName, palColor(i == on ? Pal::INK : Pal::INK_DIM),
                        nullptr, &y));
            CHECK(y > last && onRow(fb, ">", Pal::ACCENT, y) == (i == on));
            last = y;
        }
    }
    // It has the panel to itself, whatever was on it.
    Framebuffer over(kActiveW, kActiveH);
    over.clear(palColor(Pal::HOT));
    g.render(over);
    CHECK(sameFrame(over, rendered(g)));
}

// Every accelerator held is a row, the cursor's on its own strip, and using one goes back to
// the top of what is left.
void test_egg_offer_lists_what_is_held() {
    Game g;
    uint32_t t = 0;
    settleDecryption(g);
    std::vector<const ItemDef*> items;
    for (const ItemDef* d : g.content().allItems()) {
        g.inventory().add(d->id, 2);
        if (d->use == ItemDef::Use::DecryptEgg) items.push_back(d);
    }
    g.tick(t += 1);
    CHECK(g.nav() == Nav::ItemOffer);
    CHECK(!items.empty());
    const auto marked = [&](const std::string& row) {
        const Framebuffer fb = rendered(g);
        int y = 0;
        return finds(fb, row.c_str(), palColor(Pal::INK), nullptr, &y) &&
               fb.get(5, y - 2) == palColor(Pal::TRACK) &&
               fb.get(5, y - 5) == palColor(Pal::PAPER) &&
               painted(fb, [&](Framebuffer& f) {
                   drawRowCursor(f, kMargin, y, palColor(Pal::ACCENT));
               });
    };
    const auto rowOf = [&](const ItemDef* d) {
        return fmt("%s x%d", d->displayName, g.inventory().count(d->id));
    };
    CHECK(titled(rendered(g), "EGG") && says(g, "SPEED UP THE EGG?", Pal::INK_DIM));
    CHECK(says(g, "NOT NOW", Pal::INK));             // usable, so bright before A reaches it
    for (const ItemDef* d : items) {
        CHECK(marked(rowOf(d)));
        tapA(g);
    }
    CHECK(marked("NOT NOW"));
    tapA(g);
    CHECK(marked(rowOf(items[0])));
    for (std::size_t i = 1; i < items.size(); ++i) tapA(g);
    tapB(g);
    if (g.nav() == Nav::ItemOffer) CHECK(marked(rowOf(items[0])));
}

// The shell can reach its last stretch with the offer still up, where no accelerator is any
// use: the list shrinks to its way out, under a cursor that was past it.
void test_an_offer_outlived_by_its_egg_still_leaves() {
    Game g;
    uint32_t t = 0;
    settleDecryption(g);
    g.tick(t += 1);
    CHECK(g.nav() == Nav::ItemOffer);
    tapA(g);
    g.accelerateEggHatch(g.petRecord().bootHatchRemainMs - kHatchRevealMs / 2);
    CHECK(shows(g, "NOT NOW") && shows(g, "GO"));
    tapB(g);
    CHECK(g.nav() == Nav::Idle && g.inventory().count("boot_accelerator") == 1);
}

void test_the_first_hatch_says_what_it_gave() {
    Game g;
    uint32_t t = 0;
    layFirst(g, t);
    g.tick(t += kBootHatchMs + kHeartbeatMs);
    CHECK(g.petRecord().hatched() && logged(g, "GOT A DEFRAG TOOL"));
}

// The next player finds the cabinets' dial where a new device has it.
void test_a_reset_puts_the_dial_back() {
    Game g{StartMode::Hatched, "paypup"};
    const ArcadeDifficulty fresh = g.arcadeScreen().difficulty();
    enterArcadeCabinet(g, arcadeGameIndexById("clutch"), ArcadeDifficulty::Hard);
    CHECK(g.arcadeScreen().difficulty() != fresh);
    g.resetToHatch();
    CHECK(g.arcadeScreen().difficulty() == fresh);
}

// A clutch played at a cabinet ends at its till, whatever pet is out.
void test_a_cabinets_clutch_goes_to_the_till() {
    Game g{StartMode::Hatched, "paypup"};
    const int row = arcadeGameIndexById("clutch");
    g.startArcadeRun(row, ArcadeDifficulty::Easy);
    CHECK(g.nav() == Nav::ModalEggPick);
    for (int i = 0; i < 16 && !g.eggPick()->resolved; ++i) tapB(g);
    CHECK(g.eggPick()->resolved);
    tapB(g);
    CHECK(g.nav() == Nav::ArcadeResult && arcadeTally(g, row).plays == 1 && !g.inArcadeRun());
}
