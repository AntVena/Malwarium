// test_listnav.cpp: how every list is walked (src/core/app/game/game_listnav.cpp). A steps forward
// and repeats when held, C cancels on a tap and walks BACKWARD when held, over the rows the focused
// screen draws.
//
// Driven through press edges, ticks and release edges, because what a press means is decided by how
// long it stays down.
#include "test_gates.h"

#include <functional>

#include "core/ui/layout.h"   // kMargin: the row budget these gates mirror

// A held A on a scrolling list steps once on the press and then REPEATS, so crossing a
// long bag costs a dwell rather than a tap per row. The repeat is bounded by the
// list (it wraps rather than running off the end), and stops dead on release.
void test_list_hold_a_repeats_the_step() {
    Game g{StartMode::Hatched};
    g.inventory().add("tortilla_chip", 1);
    g.inventory().add("dyno_nuggets", 1);
    g.inventory().add("polltatoes", 1);
    enterSubmenuId(g, SubmenuId::Items);
    uint32_t t = 0;
    g.tick(t);
    const int start = g.itemsMenu().row();

    // A press alone steps exactly one row: the repeat has not begun.
    g.onButton(press(Button::A));
    const int afterPress = g.itemsMenu().row();
    CHECK(afterPress != start);
    g.tick(t += kListRepeatDelayMs / 2);         // still inside the tap window
    CHECK(g.itemsMenu().row() == afterPress);            // ...so nothing has repeated yet

    // Past the delay the same held press keeps stepping, one row per interval.
    g.tick(t += kListRepeatDelayMs);
    const int afterFirstRepeat = g.itemsMenu().row();
    CHECK(afterFirstRepeat != afterPress);
    g.tick(t += kListRepeatMs);
    CHECK(g.itemsMenu().row() != afterFirstRepeat);

    // Release stops it: further ticks move nothing.
    g.onButton(lift(Button::A));
    const int parked = g.itemsMenu().row();
    g.tick(t += 10 * kListRepeatMs);
    CHECK(g.itemsMenu().row() == parked);
}

// C keeps its tap (Cancel is the one button whose meaning never bends), and puts the
// backward step on the HOLD. A tap leaves the list; a hold walks the cursor back up it
// and leaves nothing on release.
void test_list_hold_c_steps_back_tap_cancels() {
    // (a) A tap of C still backs out of the submenu, exactly as it always has.
    {
        Game g{StartMode::Hatched};
        enterSubmenuId(g, SubmenuId::Items);
        CHECK(g.nav() == Game::Nav::Submenu);
        tapC(g);
        CHECK(g.nav() == Game::Nav::Cursor);
    }
    // (b) A held C walks the cursor BACKWARD instead, and does not cancel on release.
    {
        Game g{StartMode::Hatched};
        g.inventory().add("tortilla_chip", 1);
        g.inventory().add("dyno_nuggets", 1);
        g.inventory().add("polltatoes", 1);
        enterSubmenuId(g, SubmenuId::Items);
        uint32_t t = 0;
        g.tick(t);
        g.onButton(press(Button::A));               // forward two rows
        g.onButton(lift(Button::A));
        g.onButton(press(Button::A));
        g.onButton(lift(Button::A));
        const int forward = g.itemsMenu().row();

        g.onButton(press(Button::C));               // arm: nothing happens yet
        CHECK(g.nav() == Game::Nav::Submenu);       // in particular, no cancel
        CHECK(g.itemsMenu().row() == forward);
        g.tick(t += kListRepeatDelayMs + kHeartbeatMs);   // cross into the hold
        CHECK(g.itemsMenu().row() != forward);              // ...and it stepped BACK
        const int back = g.itemsMenu().row();
        g.onButton(lift(Button::C));                // release after a step: no cancel
        CHECK(g.nav() == Game::Nav::Submenu);
        CHECK(g.itemsMenu().row() == back);
    }
    // (c) One press each way is a round trip: the overshoot this exists to undo.
    {
        Game g{StartMode::Hatched};
        g.inventory().add("tortilla_chip", 1);
        g.inventory().add("dyno_nuggets", 1);
        enterSubmenuId(g, SubmenuId::Items);
        uint32_t t = 0;
        g.tick(t);
        const int start = g.itemsMenu().row();
        g.onButton(press(Button::A));
        g.onButton(lift(Button::A));
        CHECK(g.itemsMenu().row() != start);
        g.onButton(press(Button::C));
        g.tick(t += kListRepeatDelayMs + kHeartbeatMs);
        g.onButton(lift(Button::C));
        CHECK(g.itemsMenu().row() == start);                // back where it started
    }
}

// The contract is scoped to LISTS. On a screen with no rows to walk (an inline
// confirm, a detail page) C is the plain instant cancel it has always been, and a
// held A repeats nothing.
void test_list_contract_skips_non_lists() {
    Game g{StartMode::Hatched};
    g.inventory().add("tortilla_chip", 2);
    enterSubmenuId(g, SubmenuId::Items);
    g.onButton(press(Button::B));                   // into the item DETAIL page
    CHECK(g.nav() == Game::Nav::Detail);

    // C cancels on the PRESS edge here: no release needed, no dwell.
    g.onButton(press(Button::C));
    CHECK(g.nav() == Game::Nav::Submenu);

    // And a detail page's A never repeats: park on one and hold A through the window.
    g.onButton(press(Button::B));
    CHECK(g.nav() == Game::Nav::Detail);
    uint32_t t = 0;
    g.tick(t);
    g.onButton(press(Button::A));
    g.tick(t += kListRepeatDelayMs + 20 * kListRepeatMs);
    CHECK(g.nav() == Game::Nav::Detail);            // still the same page
}

// A list walked for longer than the menus' idle spell stays up: a held step is a hand on
// the device, whichever way it walks.
void test_a_held_list_never_tucks_away() {
    for (const Button b : {Button::A, Button::C}) {
        Game g{StartMode::Hatched};
        enterSubmenuId(g, SubmenuId::Items);
        uint32_t t = 0;
        g.tick(t);
        g.onButton(press(b));
        while (t < 2 * kAutoDefocusMs) g.tick(t += kListRepeatMs);
        CHECK(g.nav() == Game::Nav::Submenu);
        g.onButton(lift(b));
        g.tick(t += 1);
        CHECK(g.nav() == Game::Nav::Submenu);
    }
}

// Every list walks back the way it came: a step on and a held C leave the screen as it was
// before either. Two games run side by side, since the clock moves what a screen draws.
void test_every_list_walks_back() {
    std::vector<std::function<void(Game&)>> lists;
    for (const SubmenuId id : {SubmenuId::Items, SubmenuId::Games, SubmenuId::Expl,
                               SubmenuId::Maint, SubmenuId::Mods, SubmenuId::Arch,
                               SubmenuId::Cfg})
        lists.push_back([id](Game& g) { enterSubmenuId(g, id); });
    for (const HackerSlotId id : {HackerSlotId::Crew, HackerSlotId::Shop, HackerSlotId::Vault})
        lists.push_back([id](Game& g) { enterHackerSlot(g, id); });
    for (const CfgScreen group : {CfgScreen::Device, CfgScreen::Radio})
        lists.push_back([group](Game& g) { enterCfgTarget(g, group); });
    for (int tab = 0; tab < 2; ++tab)
        lists.push_back([tab](Game& g) { enterLoadoutTab(g, tab); });
    lists.push_back([](Game& g) {
        g.liveOperator().rig.level[kRigRowItemPicker] = 1;
        enterSubmenuId(g, SubmenuId::Items);
    });
    for (int zone = 0; zone < kEndlessZoneCount; ++zone)
        lists.push_back([zone](Game& g) { g.enterEndlessZone(zone); });

    for (const auto& open : lists) {
        Game still{StartMode::Hatched}, walked{StartMode::Hatched};
        for (Game* g : {&still, &walked}) {
            for (const ItemDef* d : g->content().allItems()) g->inventory().add(d->id, 1);
            for (bool& cleared : g->liveOperator().world.sectorCleared) cleared = true;
            g->tick(0);
            open(*g);
            g->onButton(lift(Button::A));
            g->onButton(lift(Button::B));
        }
        CHECK(fbEqual(rendered(still), rendered(walked)));
        tapA(walked);
        CHECK(!fbEqual(rendered(still), rendered(walked)));
        walked.onButton(press(Button::C));
        for (Game* g : {&still, &walked}) g->tick(kListRepeatDelayMs);
        walked.onButton(lift(Button::C));
        CHECK(fbEqual(rendered(still), rendered(walked)));
    }
}

// On every list C waits for its release, since it may yet be a hold; on a page with nothing
// to step it leaves on the press.
void test_c_waits_only_on_lists() {
    using Nav = Game::Nav;
    for (const HackerSlotId slot : {HackerSlotId::Shop, HackerSlotId::Vault, HackerSlotId::Peers,
                                    HackerSlotId::Link, HackerSlotId::Merge}) {
        Game g{StartMode::Hatched, "goliauth"};
        g.liveOperator().bits = 100000;
        g.buyRigUpgrade(kRigRowMergeHub);
        enterHackerSlot(g, slot);
        g.onButton(lift(Button::A));
        CHECK(g.nav() == Nav::Submenu);
        g.onButton(press(Button::C));
        CHECK(g.nav() == Nav::Submenu);
        g.onButton(lift(Button::C));
        CHECK(g.nav() == Nav::Cursor);
    }
    Game g{StartMode::Hatched};
    enterSlot(g, SubmenuId::Stat);                 // a reader's page, not its index
    g.onButton(press(Button::C));
    CHECK(g.nav() == Nav::Cursor);
    g.onButton(lift(Button::C));

    // A tap that changes the list under it is drawn at once.
    enterSubmenuId(g, SubmenuId::Arch);
    tapA(g);
    tapB(g);
    CHECK(g.archScreen().view() == ArchView::List);
    uint32_t t = 0;
    g.tick(t += kHeartbeatMs);
    g.tick(t += 1);
    CHECK(!g.tick(t));
    g.onButton(press(Button::C));
    g.tick(t);
    g.onButton(lift(Button::C));
    CHECK(g.archScreen().view() == ArchView::Picker && g.tick(t));
}

// The MOD picker orders its rows fittable-first: everything the pet can put in this
// slot right now comes before everything it can't, so a grown pool never buries the
// usable half. Nothing is dropped: the locked rows are still all there, after.
void test_mod_picker_orders_fittable_first() {
    ContentRegistry r = ContentRegistry::embedded();
    ModSlots slots;
    ModPool pool;
    const ModHoldings load{slots, pool};
    for (const ModDef* m : r.allMods()) pool.grant(m->id, 1);

    // A level-1 pet can field only the mods whose rolled gate it has reached.
    const auto rows = ownedModList(r, load, /*petLevel=*/1, /*petLine=*/nullptr,
                                   /*slot=*/0);
    CHECK(rows.size() == r.allMods().size());       // nothing hidden

    bool seenLocked = false;
    int fittable = 0, locked = 0;
    for (const ModDef* m : rows) {
        const bool isLocked = modFit(*m, 1, nullptr, load.slots, 0).locked();
        if (isLocked) { seenLocked = true; ++locked; }
        else { CHECK(!seenLocked); ++fittable; }    // no fittable row after a locked one
    }
    CHECK(fittable > 0 && locked > 0);              // the gate is actually separating

    // Within each half the mod table's own order survives (std::stable_sort): a pool
    // that reshuffled as the pet levelled would move rows out from under a player for
    // no reason they could see. Checked as relative order against the table, since
    // which half a mod lands in is exactly what levelling is allowed to change.
    const auto& table = r.allMods();
    auto tableIndex = [&](const ModDef* m) {
        for (size_t i = 0; i < table.size(); ++i) if (table[i] == m) return (int)i;
        return -1;
    };
    int lastFittable = -1, lastLocked = -1;
    for (const ModDef* m : rows) {
        const int at = tableIndex(m);
        CHECK(at >= 0);
        int& last = modFit(*m, 1, nullptr, load.slots, 0).locked() ? lastLocked : lastFittable;
        CHECK(at > last);
        last = at;
    }
}

// The cursor and the rows must agree on the order. Both callers pass the same five
// arguments, so equipping from the picker equips the mod the row under the cursor
// NAMES: the failure this guards is silent and picks a different mod.
void test_mod_picker_cursor_matches_drawn_order() {
    Game g{StartMode::Hatched};
    ContentRegistry r = ContentRegistry::embedded();
    for (const ModDef* m : r.allMods()) g.liveOperator().modPool.grant(m->id, 1);

    const auto rows = ownedModList(r, g.modHoldings(), g.petRecord().level,
                                   g.pet() ? g.pet()->line : nullptr, /*slot=*/0);
    CHECK(!rows.empty());
    CHECK(!modFit(*rows[0], g.petRecord().level, g.pet() ? g.pet()->line : nullptr,
                  g.petRecord().mods, 0).locked());

    enterLoadoutTab(g, 0);                          // MODS slot list
    g.onButton(press(Button::B));                   // open slot 0's picker
    CHECK(g.nav() == Game::Nav::Detail);
    g.onButton(press(Button::B));                   // drill into the focused row
    CHECK(g.loadoutScreen().modDetailId() != nullptr);
    CHECK(std::strcmp(g.loadoutScreen().modDetailId(), rows[0]->id) == 0);   // the row the cursor drew
}

// Row text can never print through the column beside it. Both pickers hand their name
// a measured budget (drawLabelValue) rather than the full row width, so the guard that
// matters is that the budget is never squeezed to nothing by an over-wide tag: every
// shipped mod and move must leave its name room to say something.
void test_list_rows_leave_room_for_the_name() {
    ContentRegistry r = ContentRegistry::embedded();
    // The picker rows start their name at x=22 and right-align the tag at
    // kActiveW - kMargin, with a margin's gap between the two (drawLabelValue).
    constexpr int kNameX = 22;
    constexpr int kMinNameChars = 4;

    for (const ModDef* m : r.allMods()) {
        // The widest thing that column ever holds for a mod: its effect tag, or the
        // "SLOT n" the one-slot-per-pet gate swaps in.
        const int tagW = std::max(textWidth(m->effectTag), textWidth("SLOT 4"));
        const int room = kActiveW - kMargin - tagW - kMargin - kNameX;
        CHECK(room >= kMinNameChars * kFontAdvance);
    }
    for (const MoveDef* m : r.allMoves()) {
        // Widest for a move: the EVO-{stage} gate tag, the ON + kind pair, or a SLOT n.
        int tagW = std::max(textWidth("SLOT 4"), textWidth(moveKindTag(m->kind)));
        char evo[20];
        std::snprintf(evo, sizeof(evo), "EVO %s", stageName(m->minStage));
        tagW = std::max(tagW, textWidth(evo));
        char on[20];
        std::snprintf(on, sizeof(on), "ON %s", moveKindTag(m->kind));
        tagW = std::max(tagW, textWidth(on));
        const int room = kActiveW - kMargin - tagW - kMargin - kNameX;
        CHECK(room >= kMinNameChars * kFontAdvance);
    }
}

// The shared row step wraps both ways, leaves an empty list alone, and with a filter
// stops only on accepted rows, staying put when none is.
void test_step_row_wraps_and_skips() {
    CHECK(stepRow(4, 5, +1) == 0 && stepRow(0, 5, -1) == 4 && stepRow(2, 0, +1) == 2);
    const auto even = [](int r) { return r % 2 == 0; };
    CHECK(stepRow(0, 5, +1, even) == 2 && stepRow(4, 5, +1, even) == 0);
    CHECK(stepRow(0, 5, -1, even) == 4);
    CHECK(stepRow(3, 5, +1, [](int) { return false; }) == 3);
}

// The shared confirm opens on the safe choice, A flips it, and B answers and closes it
// with the highlighted choice, while C closes it as a back-out distinct from B's NO.
void test_inline_confirm_answers() {
    InlineConfirm c;
    CHECK(!c.isOpen());
    c.open();
    CHECK(c.isOpen() && c.choice() == 0);
    CHECK(c.onButton(press(Button::B)) == InlineConfirm::Answer::No && !c.isOpen());
    c.open();
    CHECK(c.onButton(press(Button::A)) == InlineConfirm::Answer::Pending && c.choice() == 1);
    CHECK(c.onButton(press(Button::B)) == InlineConfirm::Answer::Yes && !c.isOpen());
    c.open();
    c.onButton(press(Button::A));
    CHECK(c.onButton(press(Button::C)) == InlineConfirm::Answer::Back && !c.isOpen());
    c.open();
    CHECK(c.choice() == 0);   // reopening forgets the last answer
}

// A press repaints, and so does the release that makes C a tap. No screen has to ask.
void test_a_press_repaints_by_itself() {
    Game g{StartMode::Hatched, "paypup"};
    enterSubmenuId(g, SubmenuId::Cfg);
    const uint32_t now = g.nowMs();
    const auto settled = [&] {
        g.tick(now);
        return !g.tick(now);
    };
    CHECK(settled());
    g.onButton(press(Button::A));
    CHECK(g.tick(now) && settled());
    g.onButton(press(Button::C));
    CHECK(settled());
    g.onButton(lift(Button::C));
    CHECK(g.nav() == Game::Nav::Cursor && g.tick(now));
}

// What time does to the screen is drawn on the tick it happens, not on the next beat.
void test_what_time_changes_is_drawn_that_tick() {
    struct Case { const char* name; void (*open)(Game&); uint32_t quietMs; uint32_t watchMs; };
    static const Case kCases[] = {
        {"a held B", [](Game& g) {
             enterLoadoutTab(g, 1);
             tapB(g);                             // MOVES -> the picker
             g.onButton(press(Button::B));        // ...held, for the full roster
         }, kScreenHoldMs - 5, 10},
        {"a held A", [](Game& g) {
             enterSubmenuId(g, SubmenuId::Cfg);
             g.onButton(press(Button::A));
         }, kListRepeatDelayMs - 5, 10},
        {"a story page", [](Game& g) {
             const StoryChapterDef* chapter = storyChapter(0, StoryBeat::AreaIntro);
             g.openStoryChapter(chapter, nullptr, StoryThen::Walk, -1);
         }, kStoryPanelMs - 5, 10},
        {"a lockout", [](Game& g) { g.model().setHunger(0); }, 0, 100},
        {"an idle menu", [](Game& g) { enterSubmenuId(g, SubmenuId::Cfg); },
         kAutoDefocusMs - 5, 10},
    };
    for (const Case& c : kCases) {
        Game g{StartMode::Hatched};
        uint32_t t = 1000;
        g.tick(t);
        c.open(g);
        if (c.quietMs > 0) g.tick(t += c.quietMs);
        const Framebuffer before = rendered(g);
        bool drawn = false, changed = false;
        for (const uint32_t end = t + c.watchMs; t < end && !changed;) {
            drawn = g.tick(t += 10);
            changed = regionDiffers(before, rendered(g), 0, 0, kActiveW, kActiveH);
        }
        if (!drawn) std::printf("  %s was not drawn\n", c.name);
        CHECK(changed && drawn);
    }
}

// Letting go of B is what turns the page, so that is what is drawn.
void test_a_let_go_b_repaints() {
    Game g{StartMode::Hatched};
    g.tick(1000);
    enterLoadoutTab(g, 1);
    tapB(g);                                      // MOVES -> the picker
    tapA(g);
    g.onButton(press(Button::B));
    g.tick(1001);
    CHECK(!g.tick(1001));
    const Framebuffer picker = rendered(g);
    g.onButton(lift(Button::B));                  // the row's own page
    CHECK(regionDiffers(picker, rendered(g), 0, 0, kActiveW, kActiveH) && g.tick(1001));
}

// A list can shrink while the cursor is far down it, and then it starts again at the top.
void test_a_list_that_shrank_starts_at_its_top() {
    CHECK(rowInList(2, 3) == 2 && rowInList(3, 3) == 0 && rowInList(9, 3) == 0);
    CHECK(rowInList(0, 0) == 0);

    Game g{StartMode::Hatched};
    g.inventory().add("sealed_cache_common", 1);
    g.inventory().add("sealed_cache_epic", 1);
    enterHackerSlot(g, HackerSlotId::Vault);
    g.onButton(lift(Button::A));
    tapA(g);                                      // Common, the last row
    tapB(g);
    tapC(g);
    CHECK(g.inventory().count("sealed_cache_common") == 0);
    tapB(g);
    CHECK(g.inventory().count("sealed_cache_epic") == 0);
}

// A held A walks what is a list, and leaves the pages that are none alone.
void test_a_held_a_walks_lists_and_not_pages() {
    const auto holdA = [](Game& g) {
        g.tick(g.nowMs() + 1);
        g.onButton(press(Button::A));
        g.tick(g.nowMs() + kListRepeatDelayMs);
        g.tick(g.nowMs() + 1);
        g.onButton(lift(Button::A));
    };
    Game m{StartMode::Hatched, "malbear"};
    enterLoadoutTab(m, 1);
    tapB(m);
    tapA(m);
    tapB(m);                                      // the first move's own page
    CHECK(!m.loadoutScreen().movePickerUp());
    const Framebuffer page = rendered(m);
    holdA(m);
    CHECK(sameFrame(page, rendered(m)));

    Game s{StartMode::Hatched};
    for (const int row : {kRigRowAutoBackup, kRigRowDiskMaintenance, kRigRowContinuousBackup})
        s.liveOperator().rig.level[row] = 1;
    enterHackerSlot(s, HackerSlotId::Shop);
    while (s.rigShopScreen().slot() != kRigSlotServices) tapA(s);
    tapB(s);
    holdA(s);
    CHECK(s.rigShopScreen().serviceRow() == 2);
    tapC(s);
    tapB(s);                                      // and the board opens at its top again
    CHECK(s.rigShopScreen().serviceRow() == 0);
}
