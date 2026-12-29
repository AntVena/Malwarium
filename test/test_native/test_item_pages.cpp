// test_item_pages.cpp: native gates for the ITEMS list's groups and chrome, the item page, the
// cache reveals and the stat-point pages (core/ui/item_rows.h, core/ui/items_screen.h,
// core/ui/cache_yield_screen.h, core/ui/stat_points_screen.h).
#include "test_gates.h"

#include "core/content/content_recipes.h"
#include "core/ui/theme.h"
#include "core/ui/widgets.h"

namespace {

const ContentRegistry& reg() {
    static const ContentRegistry r = ContentRegistry::embedded();
    return r;
}

const ItemDef& item(const char* id) { return *reg().item(id); }

// One of everything.
Inventory fullBag() {
    Inventory inv;
    for (const ItemDef* d : reg().allItems()) inv.add(d->id, 1);
    return inv;
}

Framebuffer listPage(const std::vector<InvRow>& rows, const ItemsListView& v) {
    return drawn([&](Framebuffer& f) { drawItemsList(f, rows, v); });
}

// A bag of two foods whose names both outgrow their rows.
std::vector<InvRow> longNames() {
    std::vector<InvRow> rows;
    Inventory inv;
    for (const ItemDef* d : reg().allItems())
        if (textWidth(d->displayName) > 130 && itemIsMeal(*d) && inv.stacks().size() < 2)
            inv.add(d->id, 1);
    CHECK(inv.stacks().size() == 2);
    return buildInventoryRows(reg(), inv);
}

}  // namespace

// The INGREDIENTS tab is the FOOD tab's other half: between them every food, neither twice.
void test_food_and_ingredients_split_the_pantry() {
    const Inventory bag = fullBag();
    size_t foods = 0, listed = 0;
    for (const ItemDef* d : reg().allItems()) foods += d->type == ItemDef::Type::Food;
    for (ItemFilter f : {ItemFilter::Food, ItemFilter::Ingredients})
        for (const InvRow& r : buildInventoryRows(reg(), bag, ItemOrder::ByGroup, f)) {
            if (isHeading(r.kind)) continue;
            CHECK(r.def->type == ItemDef::Type::Food);
            CHECK(itemIsMeal(*r.def) == (f == ItemFilter::Food));
            ++listed;
        }
    CHECK(foods > 0 && listed == foods);
}

// In a Lockout what ends it leads the list under its own name, whichever tab is up.
void test_lockout_group_keeps_its_name_under_a_tab() {
    const Inventory bag = fullBag();
    for (ItemFilter f : {ItemFilter::All, ItemFilter::Tools, ItemFilter::Keys}) {
        const auto rows = buildInventoryRows(reg(), bag, ItemOrder::LockoutFirst, f);
        bool helps = false;
        for (const InvRow& r : rows)
            helps = helps || (r.def && itemResolvesLockout(*r.def));
        CHECK((std::strcmp(rows.front().label, "RESOLVE") == 0) == helps);
    }
}

// Where food comes from is said on the two lists that would have shown it, and no other.
void test_no_meal_notice_is_on_the_lists_that_miss_it() {
    for (ItemFilter f : {ItemFilter::All, ItemFilter::Food, ItemFilter::Ingredients,
                         ItemFilter::Buffs, ItemFilter::Keys, ItemFilter::Tools}) {
        const auto rows = buildInventoryRows(reg(), Inventory{}, ItemOrder::ByGroup, f);
        const bool told = !rows.empty() && rows.front().kind == RowKind::Notice;
        CHECK(told == (f == ItemFilter::All || f == ItemFilter::Food));
    }
}

// An id this build has no item for is left off the list, and its neighbours keep their rows.
void test_items_list_skips_an_unknown_id() {
    Inventory bag;
    bag.add("dyno_nuggets", 1);
    const size_t known = buildInventoryRows(reg(), bag).size();
    bag.add("no_such_item", 1);
    CHECK(buildInventoryRows(reg(), bag).size() == known);
}

// Only what is eaten has a taste: a key never reads as a dish the pet has yet to try.
void test_only_food_carries_a_taste() {
    const std::vector<const ItemDef*> eaten;
    const PetPalate palate{&eaten, nullptr};
    const ItemDef* loved = reg().item("dyno_nuggets");
    const PetPalate fussy{&eaten, loved};
    int others = 0;
    for (const ItemDef* d : reg().allItems()) {
        const bool food = itemCategory(*d) == ItemDef::Category::Food;
        CHECK((tasteMark(*d, palate) == TasteMark::Untasted) == food);
        CHECK((tasteMark(*d, fussy) == TasteMark::Favourite) == (d == loved));
        others += !food;
    }
    CHECK(others > 0);
}

// The list's header says when a Lockout is what opened it.
void test_items_header_names_the_lockout() {
    const auto rows = buildInventoryRows(reg(), Inventory::starting());
    ItemsListView v;
    v.cursor = firstSelectableRow(rows);
    v.lockout = true;
    const Framebuffer crisis = listPage(rows, v);
    v.lockout = false;
    const Framebuffer calm = listPage(rows, v);
    const auto headed = [](const char* title) {
        return drawn([&](Framebuffer& f) { drawHeaderBand(f, title); });
    };
    CHECK(!regionDiffers(crisis, headed("ITEMS LOCKOUT"), 0, 0, 150, kHeaderRule));
    CHECK(!regionDiffers(calm, headed("ITEMS"), 0, 0, 150, kHeaderRule));
}

// A name too long for its row travels only while its row is focused, and never through the
// tag beside it.
void test_only_the_focused_item_name_travels() {
    const auto rows = longNames();
    ItemsListView v;
    v.cursor = firstSelectableRow(rows);
    const int other = stepSelectableRow(rows, v.cursor, +1);
    CHECK(other != v.cursor);
    const auto moves = [&](int row) {
        const Framebuffer still = listPage(rows, v);
        const int y = kItemsRowTop + row * kRowH;
        bool moved = false;
        for (int beat = 1; beat < 60 && !moved; ++beat) {
            ItemsListView later = v;
            later.beat = beat;
            moved = regionDiffers(still, listPage(rows, later), 0, y, kActiveW, y + kRowH);
        }
        return moved;
    };
    CHECK(moves(v.cursor));
    CHECK(!moves(other));

    // The palate's "?" stands clear of the name before it and the ladder after it.
    const std::vector<const ItemDef*> eaten;
    const PetPalate palate{&eaten, nullptr};
    v.palate = &palate;
    int x = -1;
    const Framebuffer tagged = listPage(rows, v);
    int y = -1;
    CHECK(finds(tagged, "?", palColor(Pal::ACCENT), &x, &y));
    for (int j = 0; j < kFontH; ++j)
        for (int i = x - 6; i < x + textWidth("?") + 4; ++i) {
            const Rgb565 c = tagged.get(i, y + j);
            CHECK(c == palColor(Pal::TRACK) || c == palColor(Pal::ACCENT));
        }
}

// The rarity ladder draws the tiers an item has not reached as ticks along its foot, and the
// icon wears the tier's colour.
void test_item_row_shows_the_tiers_it_lacks() {
    Inventory inv;
    inv.add("java", 1);                              // Uncommon: two of four
    const auto rows = buildInventoryRows(reg(), inv);
    ItemsListView v;
    v.cursor = firstSelectableRow(rows);
    const Framebuffer fb = listPage(rows, v);
    const int top = kItemsRowTop + v.cursor * kRowH + (kRowH - kFontH) / 2;
    int ticks = 0;
    for (int x = 100; x < kActiveW - kMargin; ++x) {
        const auto tick = [&](int cx) {
            for (int j = 0; j < kFontH - 1; ++j)
                if (fb.get(cx, top + j) != palColor(Pal::TRACK)) return false;
            return fb.get(cx, top + kFontH - 1) == palColor(Pal::INK_DIM);
        };
        ticks += tick(x) && !tick(x - 1);
    }
    CHECK(ticks == 2);
    bool tinted = false;
    for (int x = 16; x < 40; ++x)
        for (int y = top - 8; y < top + 16; ++y)
            tinted = tinted || fb.get(x, y) == rarityColor(ItemDef::Rarity::Uncommon);
    CHECK(tinted);
}

// A list longer than the page has a bar whose thumb leaves the top as the cursor goes down.
void test_items_list_bar_follows_the_cursor() {
    const auto rows = buildInventoryRows(reg(), fullBag());
    const auto thumbAtTop = [&](int cursor) {
        ItemsListView v;
        v.cursor = cursor;
        return listPage(rows, v).get(kActiveW - 3, kItemsRowTop) == palColor(Pal::INK_DIM);
    };
    const int first = firstSelectableRow(rows);
    CHECK(thumbAtTop(first));
    CHECK(!thumbAtTop(stepSelectableRow(rows, first, -1)));
}

// The item page says its tier in words, keeps its footer up under a short description, and
// offers B only when B does something.
void test_item_page_footer_follows_its_text() {
    const auto page = [](const ItemDef& d, const char* gate = nullptr) {
        ItemDetailView v;
        v.qty = 1;
        v.gate = gate;
        return drawn([&](Framebuffer& f) { drawItemDetail(f, d, v); });
    };
    int lowest = 0, highest = kActiveH;
    for (const ItemDef* d : reg().allItems()) {
        const Framebuffer fb = page(*d);
        CHECK(finds(fb, rarityName(d->rarity), rarityColor(d->rarity)));
        int y = -1;
        CHECK(finds(fb, "HAVE x1", palColor(Pal::INK_DIM), nullptr, &y));
        lowest = std::max(lowest, y);
        highest = std::min(highest, y);
    }
    CHECK(highest < lowest);
    CHECK(finds(page(item("java")), "B", palColor(Pal::ACCENT)));
    CHECK(!finds(page(item("java"), "NOT NOW"), "B", palColor(Pal::ACCENT)));
}

// A cache's reveal says which cache it was, and a whole stack's says what it paid in all.
void test_cache_reveals_name_the_cache_and_the_total() {
    const ItemDef& cache = item("sealed_cache_epic");
    const Framebuffer one =
        drawn([&](Framebuffer& f) { drawCacheYield(f, cache, 64, nullptr, 0); });
    const Framebuffer head = drawn([&](Framebuffer& f) {
        drawHeaderBand(f, "Epic Cache", "OPENED", rarityColor(cache.rarity));
    });
    CHECK(!regionDiffers(one, head, 0, 0, kActiveW, kHeaderRule));

    BulkYieldView v;
    v.cachesOpened = 3;
    v.bits = 210;
    const Framebuffer all = drawn([&](Framebuffer& f) { drawBulkYield(f, cache, v); });
    CHECK(finds(all, "+210 BITS", palColor(Pal::ACCENT)));
    CHECK(finds(all, "- NO ITEMS -", palColor(Pal::INK_DIM)));
}

// Moving a point asks two questions, and the page says which one it is on.
void test_repartition_says_which_step_it_is_on() {
    const int points[4] = {3, 0, 2, 1};
    const auto page = [&](int from) {
        return drawn([&](Framebuffer& f) { drawRepartitionPicker(f, points, 2, from); });
    };
    const Pal dim = Pal::INK_DIM;
    CHECK(finds(page(-1), "PICK WHAT PAYS FOR IT", palColor(dim)));
    CHECK(!finds(page(-1), "PICK WHERE IT GOES", palColor(dim)));
    CHECK(finds(page(0), "PICK WHERE IT GOES", palColor(dim)));
}
