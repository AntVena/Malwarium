// test_shelf_screens.cpp: native gates for the screens that list things to use, buy or open
// (core/ui/items_screen.h, core/ui/storefront_screen.h, walk_screens.h's SHORTCUT picker, and
// the Hacker face's SHOP): what a row says is looked for in the drawn frame.
#include "test_gates.h"

#include "core/ui/item_rows.h"
#include "core/app/game/vault_screen.h"
#include "core/ui/storefront_screen.h"
#include "core/ui/walk_screens.h"
#include "core/ui/items_screen.h"
#include "core/ui/theme.h"
#include "core/ui/widgets.h"

namespace {

const ContentRegistry& content() {
    static const ContentRegistry reg = ContentRegistry::embedded();
    return reg;
}

Rgb565 ink() { return palColor(Pal::INK); }
Rgb565 dim() { return palColor(Pal::INK_DIM); }
Rgb565 accent() { return palColor(Pal::ACCENT); }

Framebuffer canvas() { return Framebuffer(kActiveW, kActiveH); }

// Both words drawn, on one line.
bool beside(const Framebuffer& fb, const char* a, Rgb565 ac, const char* b, Rgb565 bc) {
    int ay = -1, by = -2;
    return finds(fb, a, ac, nullptr, &ay) && finds(fb, b, bc, nullptr, &by) && ay == by;
}

// The y of the drawn row cursor, or -1. Its first column is a solid bar as tall as
// the triangle, which nothing else in the accent colour draws there.
int cursorY(const Framebuffer& fb, int x) {
    constexpr int kCursorH = 7;
    for (int y = kHeaderRule + 1; y + kCursorH <= kActiveH - kHintBandH; ++y) {
        bool bar = true;
        for (int j = 0; j < kCursorH && bar; ++j) bar = fb.get(x, y + j) == accent();
        if (bar) return y;
    }
    return -1;
}

// The one line of text at `y`, alone, to ask what a given row says.
Framebuffer lineAt(const Framebuffer& fb, int y) {
    Framebuffer line = canvas();
    line.clear(0);
    for (int j = 0; j < kFontH; ++j)
        for (int x = 0; x < kActiveW; ++x) line.set(x, j, fb.get(x, y + j));
    return line;
}


}  // namespace

// --- Gate: a storefront offers the keys that do something ---
void test_shelf_storefront_offers_live_keys() {
    ShopRowView rows[2];
    rows[0].name = "FIRST";
    rows[0].bitsPrice = 40;
    rows[0].stock = 2;
    rows[1].name = "SECOND";
    rows[1].costCount = 1;
    rows[1].costName[0] = "BYTE";
    rows[1].costQty[0] = 3;
    rows[1].held = rows[1].heldCap = 4;
    StorefrontView v;
    v.storeName = "SHOP";
    v.walletBits = 77;
    v.rows = rows;
    v.statusLine = "SOLD OUT";
    for (const int n : {1, 2})
        for (const bool can : {false, true}) {
            v.rowCount = n;
            v.canBuy = can;
            Framebuffer fb = canvas();
            drawShop(fb, v);
            CHECK(hints(fb, "B BUY", Pal::INK) == can);
            CHECK(hints(fb, "A NEXT", Pal::INK) == (n > 1));
            CHECK(hints(fb, "C LEAVE", Pal::INK));
        }
    Framebuffer fb = canvas();
    drawShop(fb, v);
    CHECK(finds(fb, "77B", accent()) && finds(fb, "SOLD OUT", dim()));
    CHECK(beside(fb, "PAY 40B", dim(), "STOCK 2", palColor(Pal::CALM)));
    // A price in goods alone leaves the Bits out, and an empty shelf and a full pool warn.
    CHECK(beside(fb, "PAY 3x BYTE", dim(), "STOCK 0", palColor(Pal::WARN)));
    CHECK(beside(fb, "SECOND", ink(), "HAVE 4/4", palColor(Pal::WARN)));
    CHECK(!finds(fb, "HAVE 0/0", dim()));

    // The banner is the store's own, and a price in several goods names each.
    rows[1].costCount = 2;
    rows[1].costName[0] = "A";
    rows[1].costName[1] = "B";
    rows[1].costQty[1] = 7;
    v.storeName = "THE STALL";
    fb = canvas();
    drawShop(fb, v);
    CHECK(finds(fb, "PAY 3x A, 7x B", dim()));
    Framebuffer title = canvas();
    drawHeaderBand(title, "THE STALL", "77B", accent());
    CHECK(!regionDiffers(title, fb, 0, 0, kActiveW, kHeaderRule));
}

// --- Gate: ...and the shop on the walk says so of its own listing ---
void test_shelf_storefront_follows_the_wallet() {
    Game g{StartMode::Hatched, "paypup"};
    enterWalk(g);
    uint32_t now = 0;
    for (int i = 0; i < 20000 && g.nav() != Game::Nav::Shop; ++i) {
        if (g.nav() == Game::Nav::Idle && !g.exploreWalk().active) enterWalk(g);
        else if (g.nav() == Game::Nav::Idle) {
            g.setBandwidth(g.rig().bandwidthMax());
            pingExplore(g);
        }
        else if (g.nav() == Game::Nav::Combat) g.tick(now += kHeartbeatMs);
        else if (i % 2) tapC(g);
        else tapB(g);
    }
    CHECK(g.nav() == Game::Nav::Shop);
    g.liveOperator().bits = 0;
    Framebuffer broke = rendered(g);
    CHECK(finds(broke, "NOT ENOUGH BITS", dim()) && !hints(broke, "B BUY", Pal::INK));
    g.liveOperator().bits = 1 << 20;
    Framebuffer flush = rendered(g);
    CHECK(!finds(flush, "NOT ENOUGH BITS", dim()));
}

// --- Gate: the SHOP scrolls the name under the cursor and holds the rest still ---
void test_shelf_rig_shop_scrolls_only_the_focused_name() {
    Game g{StartMode::Hatched, "paypup"};
    g.liveOperator().bits = 1 << 20;
    enterHackerSlot(g, HackerSlotId::Shop);
    const int rows = kRigRowTop + kRigVisibleRows * kRigRowPitch;
    const Framebuffer before = rendered(g);
    CHECK(cursorY(before, 3) == kRigRowTop);
    bool moved = false;
    uint32_t t = 0;
    for (int i = 0; i < 40; ++i) {
        g.tick(t += kHeartbeatMs);
        const Framebuffer now = rendered(g);
        moved |= regionDiffers(before, now, 0, kRigRowTop, kActiveW, kRigRowTop + kFontH);
        CHECK(!regionDiffers(before, now, 0, kRigRowTop + kRigRowPitch, kActiveW, rows - 8));
    }
    CHECK(moved);
}

// --- Gate: a list says what all three buttons do ---
void test_shelf_lists_name_all_three_buttons() {
    Game games{StartMode::Hatched, "paypup"};
    enterSubmenuId(games, SubmenuId::Games);
    CHECK(hints(games, "A NEXT  B OPEN  C BACK", Pal::INK));

    for (const HackerSlotId slot : {HackerSlotId::Crew, HackerSlotId::Shop, HackerSlotId::Vault}) {
        Game g{StartMode::Hatched, "paypup"};
        g.liveOperator().bits = 1 << 20;
        g.inventory().add("sealed_cache_rare", 1);
        enterHackerSlot(g, slot);
        const char* verb = slot == HackerSlotId::Crew   ? "A NEXT  B OPEN  C BACK"
                           : slot == HackerSlotId::Shop ? "A NEXT  B BUY  C BACK"
                                                        : "A NEXT  B DECRYPT  C BACK";
        CHECK(hints(g, verb, Pal::INK));
    }
}

// --- Gate: a focused row's strip holds its caption whole ---
void test_row_strip_holds_its_caption() {
    Framebuffer fb = canvas();
    fb.clear(palColor(Pal::PAPER));
    drawCaptionedIconRow(fb, kRowTop, RowFocus::Focused, nullptr, "NAME", "CAPTION", {}, 0);
    int y = 0;
    CHECK(finds(fb, "CAPTION", dim(), nullptr, &y));
    const auto strip = [&](int row) { return fb.get(kActiveW / 2, row) == palColor(Pal::TRACK); };
    CHECK(strip(y - 1) && strip(y + kFontH));
    CHECK(finds(fb, "NAME", ink(), nullptr, &y) && strip(y - 1));
}

// --- Gate: the SHOP opens on a row it drew, and says what B does there ---
void test_shelf_rig_shop_opens_on_a_listed_row() {
    Game g{StartMode::Hatched, "paypup"};
    g.liveOperator().bits = 0;
    enterHackerSlot(g, HackerSlotId::Shop);
    CHECK(g.rigShopScreen().slot() == 0);
    CHECK(cursorY(rendered(g), 3) == kRigRowTop);
    CHECK(finds(rendered(g), "NOT ENOUGH BITS", dim()) && hints(g, "A NEXT  C BACK", Pal::INK));
    // Every row is for sale, so none is greyed for not being the one in focus.
    for (const int row : {0, 1, 2})
        CHECK(finds(rendered(g), std::string(kRigUpgrades[row].displayName, 12).c_str(), ink()));
    g.liveOperator().bits = 1 << 20;
    CHECK(!finds(rendered(g), "NOT ENOUGH BITS", dim()) && hints(g, "B BUY", Pal::INK));

    // With its first row bought out it opens on the next one down, not on nothing.
    g.liveOperator().rig.level[0] = kRigUpgrades[0].maxLevel;
    g.liveOperator().rig.level[kRigRowAutoBackup] = 1;
    g.liveOperator().rig.level[kRigRowDiskMaintenance] = 1;
    g.liveOperator().rig.toggleService(kRigRowAutoBackup);
    tapC(g);
    tapB(g);
    CHECK(g.rigShopScreen().slot() == 1);
    CHECK(hints(g, "B BUY", Pal::INK) && cursorY(rendered(g), 3) >= 0);

    // Every step round the list stays on a row the screen drew, and the SERVICES head slot
    // counts what is running of what is owned.
    bool sawHead = false;
    for (int i = 0; i <= kRigUpgradeCount; ++i) {
        tapA(g);
        const Framebuffer fb = rendered(g);
        const int y = cursorY(fb, 3);
        CHECK(y >= 0);
        if (g.rigShopScreen().slot() != kRigSlotServices) continue;
        sawHead = true;
        CHECK(y == kRigRowTop && beside(fb, "SERVICES", ink(), "1/2 ON", ink()));
        CHECK(hints(fb, "A NEXT  B OPEN  C BACK", Pal::INK));
    }
    CHECK(sawHead);
}

// --- Gate: an item row says its count, its tier and what this pet has had of it ---
void test_shelf_item_row_says_what_it_holds() {
    const auto rowsOf = [](const char* id, int qty) {
        Inventory inv;
        inv.add(id, qty);
        return buildInventoryRows(content(), inv);
    };
    const auto draw = [](const std::vector<InvRow>& rows, ItemsListView v) {
        v.cursor = firstSelectableRow(rows);
        Framebuffer fb = canvas();
        drawItemsList(fb, rows, v);
        return fb;
    };
    // One ladder cell per tier: counted across the row, not told by its colour.
    int tiers = 0;
    for (const ItemDef* d : content().allItems()) {
        const auto rows = rowsOf(d->id, 3);
        const int at = firstSelectableRow(rows);
        const Framebuffer fb = draw(rows, {});
        const int y = kItemsRowTop + at * kRowH;
        CHECK(finds(fb, "x3", ink()));
        int lit = 0;
        const int top = y + (kRowH - kFontH) / 2;
        for (int x = kActiveW / 2; x < kActiveW; ++x) {
            const auto bar = [&](int cx) {
                for (int j = 0; j < kFontH; ++j)
                    if (fb.get(cx, top + j) != rarityColor(d->rarity)) return false;
                return true;
            };
            if (bar(x) && !bar(x - 1)) ++lit;
        }
        if (rarityColor(d->rarity) == ink()) continue;   // the name's own strokes would count
        CHECK(lit == static_cast<int>(d->rarity) + 1);
        tiers |= 1 << static_cast<int>(d->rarity);
    }
    CHECK(tiers != 0);

    // The palate tag: an untried dish asks, a tasted one is quiet, the favourite is named.
    const ItemDef* dish = content().item("applets");
    const auto rows = rowsOf("applets", 1);
    std::vector<const ItemDef*> eaten;
    PetPalate palate{&eaten, nullptr};
    ItemsListView v;
    v.palate = &palate;
    CHECK(finds(draw(rows, v), "?", accent()) && !finds(draw(rows, v), "FAV", accent()));
    eaten.push_back(dish);
    CHECK(!finds(draw(rows, v), "?", accent()) && !finds(draw(rows, v), "FAV", accent()));
    palate.favourite = dish;
    CHECK(finds(draw(rows, v), "FAV", accent()));

    // A once-per-life grant is a solid block until this pet has had it, then an outline.
    const ItemDef* grant = nullptr;
    for (const ItemDef* d : content().allItems())
        if (itemIsOncePerPetLifetime(*d) && lifetimeGrantSpent(*d, {{}, true, true})) grant = d;
    CHECK(grant != nullptr);
    if (!grant) return;
    const PetLifetimeGates fresh, spent{{}, true, true};
    const auto held = rowsOf(grant->id, 1);
    ItemsListView w;
    const Framebuffer unmarked = draw(held, w);
    w.gates = &fresh;
    const Framebuffer can = draw(held, w);
    w.gates = &spent;
    const Framebuffer had = draw(held, w);
    const int all = kActiveW * kActiveH;
    const auto count = [&](const Framebuffer& fb, Rgb565 c) {
        int n = 0;
        for (int i = 0; i < all; ++i) n += fb.get(i % kActiveW, i / kActiveW) == c;
        return n;
    };
    CHECK(count(can, accent()) == count(unmarked, accent()) + 25);
    CHECK(count(had, accent()) == count(unmarked, accent()));
    CHECK(count(had, dim()) > count(unmarked, dim()));
}

// --- Gate: a hint's buttons are in the accent, its words are not, and a word that merely
// begins with a button's letter is a word ---
void test_hint_colours_the_buttons_alone() {
    const auto split = [](const char* hint, const char* buttons, const char* words) {
        Framebuffer fb = canvas();
        fb.clear(palColor(Pal::PAPER));
        drawButtonHint(fb, 0, 0, hint, ink());
        Framebuffer want = canvas();
        want.clear(palColor(Pal::PAPER));
        drawText(want, 0, 0, buttons, accent());
        drawText(want, 0, 0, words, ink());
        return std::equal(fb.data(), fb.data() + kActiveW * kActiveH, want.data());
    };
    CHECK(split("A+C CMD B STAT C RUN A SKIP",
                "A+C     B      C     A     ",
                "    CMD   STAT   RUN   SKIP"));
    CHECK(split("A/C BACK  HOLD B ABC",
                "A/C       HOLD B    ",
                "    BACK         ABC"));
    CHECK(split("ANY BUTTON", "", "ANY BUTTON"));
}

// --- Gate: the list's header and band name the filter and only the gestures owned ---
void test_shelf_items_chrome_names_the_filter() {
    Inventory inv;
    inv.add("applets", 1);
    const auto rows = buildInventoryRows(content(), inv);
    const auto draw = [](const std::vector<InvRow>& r, ItemsListView v) {
        v.cursor = firstSelectableRow(r);
        Framebuffer fb = canvas();
        drawItemsList(fb, r, v);
        return fb;
    };
    ItemsListView v;
    v.filter = ItemFilter::Food;
    const auto band = [&](const std::vector<InvRow>& r, const char* hint) {
        return hints(draw(r, v), hint, Pal::INK);
    };
    CHECK(band(rows, "A NEXT  B OPEN  C BACK") && titled(draw(rows, v), "ITEMS"));
    v.pickerOwned = true;
    CHECK(titled(draw(rows, v), "ITEMS - FOOD"));
    CHECK(band(rows, "A NEXT  B OPEN  C TYPES") && band({}, "C TYPES") && !band({}, "B OPEN"));
    v.tabsOwned = true;
    CHECK(band(rows, "B OPEN  HOLD FILTER  C TYPES") && band({}, "HOLD B FILTER  C TYPES"));
    v.lockout = true;   // C goes back to the crisis from there, not to the tiles
    CHECK(band(rows, "B OPEN  HOLD FILTER  C BACK") && band({}, "HOLD B FILTER  C BACK"));
    v.tabsOwned = false;
    CHECK(band(rows, "A NEXT  B OPEN  C BACK") && band({}, "C BACK") && !band({}, "B OPEN"));
    v.tabsOwned = true;

    v.filter = ItemFilter::Tools;
    CHECK(finds(draw({}, v), "- NO MATCHING ITEMS -", dim()));
    // An empty bag is never a blank page: ALL opens on where food comes from.
    CHECK(finds(draw(buildInventoryRows(content(), Inventory{}), {}), kNoMealNotice, ink()));
}

// --- Gate: an item's page names the verb B carries out, or why there is none ---
void test_shelf_item_page_names_its_verb() {
    const auto draw = [](const ItemDef& d, const ItemDetailView& v) {
        Framebuffer fb = canvas();
        drawItemDetail(fb, d, v);
        return fb;
    };
    int verbs = 0;
    for (const ItemDef* d : content().allItems()) {
        const char* verb = d->use == ItemDef::Use::DecryptEgg    ? "DECRYPT"
                           : d->use == ItemDef::Use::Rollback    ? "ROLLBACK"
                           : d->use == ItemDef::Use::Repartition ? "MOVE POINT"
                           : d->type == ItemDef::Type::Food      ? "FEED"
                                                                 : "USE";
        ItemDetailView v;
        v.qty = 12;
        v.lifetime = LifetimeMark::Spent;
        char hint[32];
        std::snprintf(hint, sizeof(hint), "B %s  C BACK", verb);
        const Framebuffer open = draw(*d, v);
        CHECK(!finds(open, verb, accent()) && hints(open, hint, Pal::INK));
        CHECK(finds(open, "HAVE x12", dim()));
        CHECK(finds(open, "THIS PET: ALREADY SPENT", dim()));
        v.gate = "NOT NOW";
        v.lifetime = LifetimeMark::Unspent;
        const Framebuffer shut = draw(*d, v);
        CHECK(finds(shut, "NOT NOW", dim()) && !finds(shut, hint, ink()));
        CHECK(hints(shut, "C BACK", Pal::INK) && finds(shut, "THIS PET: NOT YET SPENT", accent()));
        ++verbs;
    }
    CHECK(verbs > 0);
    const ItemDef& dish = *content().item("applets");
    ItemDetailView v;
    CHECK(!finds(draw(dish, v), "THIS PET: NOT YET SPENT", accent()));
    v.taste = TasteMark::Untasted;
    CHECK(finds(draw(dish, v), "NEVER FED", accent()));
    v.taste = TasteMark::Tasted;
    CHECK(finds(draw(dish, v), "TASTED", dim()));
    v.taste = TasteMark::Favourite;
    CHECK(finds(draw(dish, v), "FAVOURITE", accent()));
}

// --- Gate: opening a whole stack shows everything that came out of it ---
void test_shelf_bulk_open_lists_every_item() {
    Game g{StartMode::Hatched, "paypup"};
    g.inventory().add("sealed_cache_common", 200);
    bulkOpenCaches(g, "sealed_cache_common");
    CHECK(g.nav() == Game::Nav::BulkYield);
    const auto tally = g.vaultScreen().bulkReveal()->tally;
    // The header counts what was opened, not how many kinds came out.
    BulkYieldView few, many;
    many.cachesOpened = 200;
    Framebuffer a = canvas(), b = canvas();
    drawBulkYield(a, *content().item("sealed_cache_common"), few);
    drawBulkYield(b, *content().item("sealed_cache_common"), many);
    CHECK(regionDiffers(a, b, 0, 0, kActiveW / 2, kHeaderRule));
    CHECK(tally.size() > 16);
    const int first = cursorY(rendered(g), 8);
    for (const auto& t : tally) {
        char qty[8];
        std::snprintf(qty, sizeof(qty), "x%d", t.count);
        const Framebuffer fb = rendered(g);
        const int y = cursorY(fb, 8);
        CHECK(y >= 0);
        // The focused row is the item the tally holds there: its count is on that line.
        CHECK(finds(lineAt(fb, y), qty, ink()));
        CHECK(hints(fb, "A NEXT  B CONTINUE  C BACK", Pal::INK));
        tapA(g);
    }
    CHECK(cursorY(rendered(g), 8) == first);   // and a lap ends back at the top

    // Rows past the window wait under it, with a bar to say so; each kind draws its icon.
    const SpriteData* icon = itemIcon(content(), "applets");
    CHECK(icon != nullptr);
    const std::vector<BulkYieldRow> rows(16, BulkYieldRow{content().item("applets"), icon, 2});
    const auto page = [&](int count, const SpriteData* art) {
        std::vector<BulkYieldRow> r = rows;
        for (BulkYieldRow& row : r) row.icon = art;
        BulkYieldView v;
        v.rows = r.data();
        v.count = count;
        return drawn([&](Framebuffer& f) {
            f.clear(palColor(Pal::PAPER));
            drawBulkYield(f, *content().item("sealed_cache_common"), v);
        });
    };
    // With one kind there is nowhere to step.
    CHECK(hints(page(2, icon), "A NEXT", Pal::INK) && !hints(page(1, icon), "A NEXT", Pal::INK));
    const Framebuffer fits = page(6, icon), spills = page(16, icon);
    CHECK(regionDiffers(fits, spills, kActiveW - 12, 40, kActiveW, 184));
    CHECK(!regionDiffers(fits, spills, 0, 40, kActiveW - 12, 200));
    CHECK(regionDiffers(fits, page(6, nullptr), 8, 40, 46, 184));
}

// --- Gate: a cache's reveal names what it paid ---
void test_shelf_cache_reveal_names_what_it_paid() {
    const ItemDef& cache = *content().item("sealed_cache_common");
    const YieldItem items[] = {{content().item("applets"), nullptr},
                               {content().item("sealed_cache_epic"), nullptr}};
    Framebuffer fb = canvas();
    drawCacheYield(fb, cache, 64, items, 2);
    CHECK(finds(fb, "+64 BITS", accent()));
    for (const YieldItem& it : items)
        CHECK(beside(fb, it.def->displayName, ink(), rarityName(it.def->rarity),
                     rarityColor(it.def->rarity)));
    CHECK(hints(fb, "B CONTINUE", Pal::INK));
    // A row with art leads with it, and its name moves over.
    const YieldItem bare = {content().item("applets"), nullptr};
    const YieldItem drawnOne = {bare.def, itemIcon(content(), "applets")};
    Framebuffer plain = canvas(), icon = canvas();
    drawCacheYield(plain, cache, 64, &bare, 1);
    drawCacheYield(icon, cache, 64, &drawnOne, 1);
    int plainX = 0, iconX = 0;
    CHECK(finds(plain, bare.def->displayName, ink(), &plainX));
    CHECK(finds(icon, bare.def->displayName, ink(), &iconX));
    CHECK(iconX >= plainX + kRowIcon);
    const YieldItem other = {bare.def, itemIcon(content(), "java")};
    Framebuffer swapped = canvas();
    drawCacheYield(swapped, cache, 64, &other, 1);
    CHECK(regionDiffers(swapped, icon, plainX, 48, iconX, 70));
    drawCacheYield(fb, cache, 64, items, 0);
    CHECK(finds(fb, "- NO ITEMS -", dim()));
}

// --- Gate: the stat pickers show the trade before it is made ---
void test_shelf_stat_pickers_show_the_trade() {
    const int points[4] = {3, 0, 2, 1};
    Framebuffer fb = canvas();
    drawRollbackPicker(fb, points, 0);
    CHECK(beside(fb, levelStatWord(0), ink(), "+3", ink()));
    CHECK(beside(fb, levelStatWord(1), dim(), "CAN'T REDUCE", dim()));
    CHECK(cursorY(fb, kMargin) == 66);
    drawRollbackPicker(fb, points, 1);
    CHECK(cursorY(fb, kMargin) == -1);

    drawRepartitionPicker(fb, points, 2, -1);
    CHECK(beside(fb, levelStatWord(1), dim(), "NONE TO MOVE", dim()));
    CHECK(hints(fb, "A NEXT  B FROM  C CANCEL", Pal::INK));
    CHECK(cursorY(fb, kMargin) == 66 + 2 * 22);

    // Second step: the giver and the taker each read now>after, and an empty stat may take.
    drawRepartitionPicker(fb, points, 1, 0);
    CHECK(finds(fb, "3>2", dim()));
    CHECK(beside(fb, levelStatWord(1), ink(), "0>1", ink()));
    CHECK(beside(fb, levelStatWord(2), ink(), "+2", ink()));
    char from[24];
    std::snprintf(from, sizeof(from), "FROM %s -1", levelStatWord(0));
    CHECK(finds(fb, from, dim()) && hints(fb, "A NEXT  B MOVE  C BACK", Pal::INK));
}

// --- Gate: a shortcut says the key it spends, or that there is none ---
void test_shelf_shortcut_says_its_key() {
    const WarpPickerRow rows[] = {{"HERE", "ITEMS", "SHOP KEY", true},
                                  {"THERE", "MODS", "MOD KEY", false}};
    const Framebuffer fb = drawn([&](Framebuffer& f) { drawWarpPicker(f, rows, 2, 0); });
    CHECK(anyNonPaper(fb, 0, 0, kActiveW / 2, kHeaderRule));   // titled
    CHECK(beside(fb, "HERE", ink(), "ITEMS", accent()) && finds(fb, "SPENDS SHOP KEY", dim()));
    CHECK(beside(fb, "THERE", dim(), "MODS", dim()) && finds(fb, "NO MOD KEY", dim()));
    CHECK(hints(fb, "A NEXT  B GO  C BACK", Pal::INK));
}

// --- Gate: a list longer than its window follows its cursor and counts it ---
void test_shelf_long_lists_follow_the_cursor() {
    // ITEMS: the header counts items, never headings, and only once the list scrolls.
    Inventory inv;
    int held = 0;
    for (const ItemDef* d : content().allItems())
        if (held < 12 && d->type == ItemDef::Type::Food) { inv.add(d->id, 1); ++held; }
    const auto rows = buildInventoryRows(content(), inv);
    ItemsListView v;
    v.cursor = firstSelectableRow(rows);
    for (int i = 1; i <= held; ++i) {
        char at[12];
        std::snprintf(at, sizeof(at), "%d/%d", i, held);
        Framebuffer fb = canvas();
        drawItemsList(fb, rows, v);
        CHECK(finds(fb, at, dim()));
        v.cursor = stepSelectableRow(rows, v.cursor, +1);
    }
    v.tabsOwned = true;
    v.filter = ItemFilter::Food;
    Framebuffer chip = canvas(), bare = canvas();
    drawItemsList(chip, rows, v);
    v.filter = ItemFilter::Buffs;
    drawItemsList(bare, rows, v);
    CHECK(regionDiffers(chip, bare, 0, 0, kActiveW / 2, kHeaderRule));

    // One of everything is grouped by how often it is reached for, each heading once.
    Inventory all;
    for (const ItemDef* d : content().allItems()) all.add(d->id, 1);
    std::vector<std::string> headings;
    for (const InvRow& r : buildInventoryRows(content(), all))
        if (r.kind == RowKind::Header) headings.push_back(r.label);
    CHECK((headings == std::vector<std::string>{"FOOD", "INGREDIENTS", "BUFFS", "TOOLS", "QUEST",
                                                "CACHES - OPEN IN VAULT"}));

    // In a crisis the rows that end it come first, whatever group they sit in otherwise.
    Inventory crisis;
    crisis.add("dyno_nuggets", 1);
    for (const ItemDef* d : content().allItems())
        if (d->context == ItemDef::Context::LockoutOnly) crisis.add(d->id, 1);
    const auto urgent = buildInventoryRows(content(), crisis, ItemOrder::LockoutFirst);
    CHECK(std::strcmp(urgent[0].label, "RESOLVE") == 0);

    // The storefront.
    ShopRowView stock[6];
    const char* const names[] = {"ROW A", "ROW B", "ROW C", "ROW D", "ROW E", "ROW F"};
    for (int i = 0; i < 6; ++i) stock[i].name = names[i];
    StorefrontView sv;
    sv.rows = stock;
    const auto thumb = [](const Framebuffer& fb) {
        return anyNonPaper(fb, kActiveW - 3, kHeaderRule + 4, kActiveW, kActiveH / 2);
    };
    for (const int n : {2, 6}) {
        sv.rowCount = n;
        for (sv.cursor = 0; sv.cursor < n; ++sv.cursor) {
            Framebuffer fb = canvas();
            drawShop(fb, sv);
            int rowY = -1;
            CHECK(finds(fb, names[sv.cursor], ink(), nullptr, &rowY));
            CHECK(cursorY(fb, 10) == rowY + 2);
            CHECK(thumb(fb) == (n == 6));
        }
    }
}

// --- Gate: the SERVICES board says what each switch is at and what B sets it to ---
void test_shelf_services_board_says_what_b_does() {
    Game g{StartMode::Hatched, "paypup"};
    g.liveOperator().bits = 1 << 20;
    for (int i = 0; i < kRigUpgradeCount; ++i)
        if (kRigUpgrades[i].serviceInfo) g.liveOperator().rig.level[i] = kRigUpgrades[i].maxLevel;
    int owned[kRigUpgradeCount];
    const int n = g.rig().serviceRows(owned);
    CHECK(n >= 2);
    enterHackerSlot(g, HackerSlotId::Shop);
    for (int i = 0; i <= kRigUpgradeCount && g.rigShopScreen().slot() != kRigSlotServices; ++i)
        tapA(g);
    CHECK(shows(g, "SWITCH AUTOMATION"));
    tapB(g);
    CHECK(g.rigShopScreen().view() == ShopView::Services);
    const auto rig = [&]() -> const RigAccount& { return g.operatorRecord().rig; };
    uint32_t now = 0;
    bool sawAsk = false;
    for (int i = 0; i < n; ++i) {
        const int row = owned[i];
        const RigUpgradeDef& def = kRigUpgrades[row];
        // The label names the position the tap moves to, the whole way round the switch.
        for (int flip = 0; flip < (def.askable ? 3 : 2); ++flip) {
            const Framebuffer fb = rendered(g);
            const int y = cursorY(fb, 3);
            CHECK(y >= 0);
            const ServiceMode mode = rig().serviceMode(row);
            const char* says = !def.askable ? (mode == ServiceMode::Off ? "B START" : "B STOP")
                               : mode == ServiceMode::On  ? "B SET ASK"
                               : mode == ServiceMode::Ask ? "B SET NO"
                                                          : "B SET YES";
            CHECK(hints(fb, fmt("A NEXT  %s  C BACK", says).c_str(), Pal::INK));
            CHECK(hints(fb, "HOLD B EXPLAIN", Pal::INK_DIM));
            sawAsk = sawAsk || def.askable;
            CHECK(finds(lineAt(fb, y), rig().serviceWord(row),
                        rig().featureActive(row) ? accent() : dim()));
            tapB(g);
        }
        // Held, B opens the page.
        g.tick(now += 1);
        g.onButton(press(Button::B));
        g.tick(now += kScreenHoldMs + kHeartbeatMs);
        g.onButton(lift(Button::B));
        CHECK(g.rigShopScreen().view() == ShopView::ServiceInfo);
        if (row == kRigRowDiskMaintenance) {
            const int perRun = g.defragCost() * kDiskMaintenanceCostMult[rig().level[row] - 1];
            CHECK(finds(rendered(g), "PER RUN", dim()));
            CHECK(shows(g, fmt("%d BITS", perRun).c_str()));
        }
        // Every service's description fits its page whole, down to its last word.
        CHECK(shows(g, std::strrchr(def.serviceInfo, ' ') + 1));
        CHECK(hints(rendered(g), "C BACK", Pal::INK));
        tapC(g);
        tapA(g);
    }
    CHECK(sawAsk);
}

// --- Gate: buying a row out moves the SHOP cursor to one still for sale ---
void test_shelf_rig_shop_steps_off_a_bought_out_row() {
    Game g{StartMode::Hatched, "paypup"};
    g.liveOperator().bits = 1 << 24;
    enterHackerSlot(g, HackerSlotId::Shop);
    int once = 0;
    while (once < kRigUpgradeCount && kRigUpgrades[once].maxLevel != 1) ++once;
    for (int i = 0; i < kRigUpgradeCount && g.rigShopScreen().slot() != once; ++i) tapA(g);
    tapB(g);
    CHECK(!g.rig().offered(once));
    CHECK(g.rig().offered(g.rigShopScreen().slot()));
    CHECK(cursorY(rendered(g), 3) >= 0);
}

// --- Gate: the VAULT counts what it holds and offers the hold only where it works ---
void test_shelf_vault_row_says_what_b_does() {
    Game g{StartMode::Hatched, "paypup"};
    g.liveOperator().rig.level[kRigRowBulkOpen] = 1;
    const ItemDef* ticket = nullptr;
    for (const ItemDef* d : content().allItems())
        if (d->use == ItemDef::Use::PlayCryptogram) ticket = d;
    CHECK(ticket != nullptr);
    if (!ticket) return;
    g.inventory().add(ticket->id, 2);
    g.inventory().add("sealed_cache_common", 3);
    enterHackerSlot(g, HackerSlotId::Vault);
    char held[40];
    std::snprintf(held, sizeof(held), "%s x2", ticket->displayName);
    Framebuffer fb = rendered(g);
    CHECK(focused(fb, held) && !focused(fb, "Common Cache x3"));
    CHECK(!finds(fb, "OPEN ALL", dim()) && hints(fb, "A NEXT  B PLAY  C BACK", Pal::INK));
    tapA(g);
    fb = rendered(g);
    CHECK(focused(fb, "Common Cache x3") && finds(fb, held, ink()) && !focused(fb, held));
    CHECK(hints(fb, "HOLD B OPEN ALL", Pal::INK_DIM));
    CHECK(hints(fb, "A NEXT  B DECRYPT  C BACK", Pal::INK));
    // A board starts on the press: a hold means nothing there, so there is none to wait out.
    tapA(g);
    g.onButton(press(Button::B));
    CHECK(g.nav() != Game::Nav::Submenu);
}

// --- Gate: a shortcut's row says what the place offers, and the cursor is on a held key ---
void test_shelf_shortcut_picker_on_the_walk() {
    Game g{StartMode::Hatched, "paypup"};
    enterWalk(g);
    g.inventory().add("safe_mode_key", 1);
    g.onButton(chordAC());
    tapA(g);
    tapB(g);
    CHECK(g.nav() == Game::Nav::WarpPicker);
    int rest = 0;
    for (const ItemEffect& e : content().item("safe_mode_key")->effects)
        if (e.kind == ItemEffect::Kind::Frag) rest += e.magnitude;
    char frag[16];
    std::snprintf(frag, sizeof(frag), "%d FRAG", rest);
    const Framebuffer fb = rendered(g);
    CHECK(finds(fb, "ITEMS", dim()) && finds(fb, "MODS", dim()));
    int y = -1;
    CHECK(finds(fb, frag, accent(), nullptr, &y));
    // The selection fill lies behind the one row that opens.
    CHECK(fb.get(kActiveW / 2, y - 2) != palColor(Pal::PAPER));
    int shopY = -1;
    CHECK(finds(fb, "ITEMS", dim(), nullptr, &shopY));
    CHECK(fb.get(kActiveW / 2, shopY - 2) == palColor(Pal::PAPER));
    // Each row names its place and the key it takes, and C goes back to the walk's controls.
    for (const char* key : {"access_token", "safe_mode_key"})
        CHECK(shows(g, content().item(key)->displayName));
    CHECK(shows(g, "REST & RESTORE"));
    tapC(g);
    CHECK(g.nav() != Game::Nav::WarpPicker && g.inventory().count("safe_mode_key") == 1);
}

// --- Gate: the egg's offer says what is held and what B does with it ---
void test_shelf_egg_offer_says_what_is_held() {
    Game g;
    if (g.inLineSelect()) g.onButton(press(Button::B));
    settleDecryption(g);
    g.inventory().add("boot_accelerator", 1);
    g.tick(1000);
    CHECK(g.nav() == Game::Nav::ItemOffer);
    char held[40];
    std::snprintf(held, sizeof(held), "%s x2", content().item("boot_accelerator")->displayName);
    CHECK(finds(rendered(g), held, ink()) && hints(rendered(g), "B USE", Pal::INK));
    tapA(g);
    CHECK(finds(rendered(g), "NOT NOW", ink()) && hints(rendered(g), "B GO", Pal::INK));
}

// --- Gate: Rollback walks only the stats with a point to give, and C keeps the item ---
void test_shelf_rollback_walks_the_stats_that_can_pay() {
    Game g{StartMode::Hatched, "paypup"};
    g.livePet().level = 3;
    g.livePet().statPoints[0] = 2;
    g.livePet().statPoints[2] = 1;
    g.inventory().add("rollback", 1);
    const auto on = [&](int row) {
        return sameFrame(rendered(g), drawn([&](Framebuffer& f) {
            drawRollbackPicker(f, g.petRecord().statPoints, row);
        }));
    };
    useItem(g, "rollback");
    CHECK(g.nav() == Game::Nav::RollbackPicker && on(0));
    tapA(g);
    CHECK(on(2));
    tapA(g);
    CHECK(on(0));
    tapC(g);
    CHECK(g.nav() == Game::Nav::Detail && g.inventory().count("rollback") == 1);
    CHECK(g.petRecord().level == 3);

    // Moving a point leaves by the same door, from its first question.
    g.inventory().add("repartition", 1);
    useItem(g, "repartition");
    tapB(g);
    tapC(g);
    CHECK(g.nav() == Game::Nav::RepartitionPicker);
    tapC(g);
    CHECK(g.nav() == Game::Nav::Detail && g.inventory().count("repartition") == 1);
}

// --- Gate: a stat picker opens on a stat that can pay, and C goes back to the one that did ---
void test_shelf_stat_picker_cursor_starts_where_it_can_act() {
    Game g{StartMode::Hatched, "paypup"};
    g.livePet().statPoints[2] = 2;
    g.livePet().level = 2;
    const ItemDef* move = nullptr;
    for (const ItemDef* d : content().allItems())
        if (d->use == ItemDef::Use::Repartition) move = d;
    CHECK(move != nullptr);
    if (!move) return;
    g.inventory().add(move->id, 1);
    useItem(g, move->id);
    CHECK(g.nav() == Game::Nav::RepartitionPicker);
    CHECK(cursorY(rendered(g), kMargin) == 66 + 2 * 22);
    tapB(g);
    CHECK(cursorY(rendered(g), kMargin) != 66 + 2 * 22);
    tapC(g);
    CHECK(cursorY(rendered(g), kMargin) == 66 + 2 * 22);
}

// --- Gate: a type tile opens its list on the first item in it ---
void test_shelf_type_tile_opens_on_its_first_item() {
    Game g{StartMode::Hatched, "paypup"};
    g.liveOperator().rig.level[kRigRowItemPicker] = 1;
    g.inventory().add("applets", 1);
    enterSlot(g, SubmenuId::Items);
    CHECK(g.itemsMenu().view() == ItemsView::Picker);
    for (int i = 0; i < kItemPickerTileCount; ++i) {
        tapB(g);
        const auto rows = buildInventoryRows(content(), g.inventory(), ItemOrder::ByGroup,
                                             kItemPickerTiles[i]);
        CHECK(g.itemsMenu().filter() == kItemPickerTiles[i]);
        CHECK(g.itemsMenu().row() == firstSelectableRow(rows));
        tapA(g);   // leave the cursor somewhere else for the next tile to answer for
        tapC(g);
        tapA(g);
    }
}

// --- Gate: the pages whose lines can outgrow their room carry them past the reader ---
void test_shelf_long_lines_travel() {
    struct Page { const char* name; void (*open)(Game&); };
    static const Page kPages[] = {
        {"the MODS slots", [](Game& g) { enterLoadoutTab(g, 0); tapA(g); }},
        {"a mod's page", [](Game& g) {
             g.liveOperator().modPool = ModPool{};
             g.grantMod("recompiler");
             enterLoadoutTab(g, 0);
             tapB(g);
             tapB(g);
         }},
    };
    for (const Page& p : kPages) {
        Game g{StartMode::Hatched, "bruinforce"};
        p.open(g);
        const Framebuffer before = rendered(g);
        bool moved = false;
        for (int beat = 0; beat < 30 && !moved; ++beat) {
            g.tick(g.nowMs() + kHeartbeatMs);
            moved = !sameFrame(before, rendered(g));
        }
        if (!moved) std::printf("  %s stands still\n", p.name);
        CHECK(moved);
    }
}

// --- Gate: opening a cache puts what it paid on the screen, one at a time or by the stack ---
void test_shelf_opened_caches_say_what_landed() {
    Game g{StartMode::Hatched, "paypup"};
    g.inventory().add("sealed_cache_common", 5);
    const int each = content().item("sealed_cache_common")->cache.bits;
    openCache(g, "sealed_cache_common");
    CHECK(says(g, fmt("+%d BITS", each).c_str(), Pal::ACCENT));
    tapC(g);
    bulkOpenCaches(g, "sealed_cache_common");
    CHECK(says(g, fmt("+%d BITS", 4 * each).c_str(), Pal::ACCENT));
    CHECK(says(g, g.vaultScreen().bulkReveal()->tally[0].def->displayName, Pal::INK));
    const Framebuffer four = rendered(g);
    tapC(g);
    g.inventory().add("sealed_cache_common", 5);
    bulkOpenCaches(g, "sealed_cache_common");     // the header counts them
    CHECK(regionDiffers(four, rendered(g), 0, 0, kActiveW, kHeaderRule));
    g.onButton(press(Button::B));
    CHECK(!g.vaultScreen().bulkReveal());
}
