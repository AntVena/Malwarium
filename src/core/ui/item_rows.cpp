#include "core/ui/item_rows.h"

#include <algorithm>
#include <cstring>

#include "core/content/content_recipes.h"  // itemIsMeal, itemIsRecipeIngredient: the FOOD split
#include "core/content/registry.h"
#include "core/model/inventory.h"

namespace mal {

namespace {

// Group key orders the list; lower sorts first. -1 == the Lockout RESOLVE group.
// FOOD's own slot splits into two (cooked dishes, then recipe ingredients), rather
// than the type-order cast used for Buffs/Quest: eating an ingredient directly is
// rare, and interleaved by rarity among the actual meals it was the thing a player
// had to scroll past to find dinner. Derived off content_recipes' own inputs
// (itemIsRecipeIngredient), not a second hand-authored flag on the item row.
// The CACHES group sorts after every type group, wherever the type order goes.
constexpr int kCacheGroupKey = 1000;

int groupKey(const ItemDef& d, ItemOrder order) {
    if (d.use == ItemDef::Use::OpenContainer) return kCacheGroupKey;
    if (order == ItemOrder::LockoutFirst && itemResolvesLockout(d)) return -1;
    if (d.type == ItemDef::Type::Food)
        return itemIsRecipeIngredient(d.id) ? 1 : 0;
    return itemTypeOrder(d.type) + 1;
}
const char* groupLabel(int key) {
    switch (key) {
        case -1: return "RESOLVE";
        case 0: return "FOOD";
        case 1: return "INGREDIENTS";
        case kCacheGroupKey: return "CACHES - OPEN IN VAULT";
        default: return itemTypeName(static_cast<ItemDef::Type>(key - 1));
    }
}

// Does an item pass the active filter? All = everything. Buffs/Quest read the TYPE
// axis; Keys/Tools read the finer CATEGORY axis. Food and Ingredients split Type::Food
// by itemIsRecipeIngredient (derived from the recipe table, not the row's category
// field), so the FOOD tab lists meals only and the ingredients live under their own
// tab and under ALL.
//
// TOOLS is the one filter that is not a band: it reads the category axis, so it
// answers "what can I reach for" across both Type::Tool and the Quest rows that are
// really tools. That is the question the filter is for: a Defrag Tool and a Rollback
// belong in one list whatever their group heading says.
bool filterMatches(ItemFilter f, const ItemDef& d) {
    switch (f) {
        case ItemFilter::All: return true;
        case ItemFilter::Food: return itemIsMeal(d);
        case ItemFilter::Buffs: return d.type == ItemDef::Type::Buff;
        case ItemFilter::Quest: return d.type == ItemDef::Type::Quest;
        case ItemFilter::Keys: return itemCategory(d) == ItemDef::Category::Keys;
        case ItemFilter::Tools: return itemCategory(d) == ItemDef::Category::Tools;
        case ItemFilter::Ingredients:
            return d.type == ItemDef::Type::Food && itemIsRecipeIngredient(d.id);
    }
    return true;
}

}  // namespace

// ICON_ITEM_<UPPER ID>: the per-item inventory glyph naming convention.
// Every shipped item has its own ICON_ITEM_<ID>, so the name IS the lookup and there is
// no borrowed-glyph table to keep in step. A null here means a row was added without
// art, which the row shows as a blank: add the PNG rather than an exception.
const SpriteData* itemIcon(const ContentRegistry& reg, const char* id) {
    return reg.derivedSprite("ICON_ITEM_", id);
}

LifetimeMark lifetimeMark(const ItemDef& d, const PetLifetimeGates& gates) {
    if (!itemIsOncePerPetLifetime(d)) return LifetimeMark::None;
    return lifetimeGrantSpent(d, gates) ? LifetimeMark::Spent : LifetimeMark::Unspent;
}

TasteMark tasteMark(const ItemDef& d, const PetPalate& palate) {
    if (itemCategory(d) != ItemDef::Category::Food || !palate.eaten) return TasteMark::None;
    if (palate.favourite && std::strcmp(palate.favourite->id, d.id) == 0)
        return TasteMark::Favourite;
    for (const ItemDef* e : *palate.eaten)
        if (std::strcmp(e->id, d.id) == 0) return TasteMark::Tasted;
    return TasteMark::Untasted;
}

const char* itemFilterLabel(ItemFilter f) {
    switch (f) {
        case ItemFilter::All: return "ALL";
        case ItemFilter::Food: return "FOOD";
        case ItemFilter::Buffs: return "BUFFS";
        case ItemFilter::Quest: return "QUEST";
        case ItemFilter::Keys: return "KEYS";
        case ItemFilter::Tools: return "TOOLS";
        case ItemFilter::Ingredients: return "INGREDIENTS";
    }
    return "ALL";
}

ItemFilter nextItemFilter(ItemFilter f, ItemFilterAxis axis) {
    if (axis == ItemFilterAxis::Category) {
        switch (f) {
            case ItemFilter::All: return ItemFilter::Food;
            case ItemFilter::Food: return ItemFilter::Ingredients;
            case ItemFilter::Ingredients: return ItemFilter::Buffs;
            case ItemFilter::Buffs: return ItemFilter::Keys;
            case ItemFilter::Keys: return ItemFilter::Tools;
            default: return ItemFilter::All;   // Tools, or an off-axis QUEST
        }
    }
    switch (f) {
        case ItemFilter::All: return ItemFilter::Food;
        case ItemFilter::Food: return ItemFilter::Buffs;
        case ItemFilter::Buffs: return ItemFilter::Tools;
        case ItemFilter::Tools: return ItemFilter::Quest;
        default: return ItemFilter::All;       // Quest, or an off-axis KEYS
    }
}

const char* const kNoMealNotice = "FOOD: NONE - FIND IN EXPL";

namespace {

// One owned stack resolved against the registry, with the group it sorts into.
struct OwnedStack {
    const ItemDef* def;
    int qty;
    int key;
};

// Sealed caches open in the Hacker VAULT only (itemGate's "OPEN IN VAULT (A+C)"
// gate), but the ALL list still shows them, in a group of their own that says where
// they go: a reward the bag hides is a reward the player never learns they have. Every
// narrower filter leaves them out, so no tile holds them.
bool listShows(ItemFilter filter, const ItemDef& d) {
    if (d.use == ItemDef::Use::OpenContainer && filter != ItemFilter::All) return false;
    return filterMatches(filter, d);
}

// Group order, then RAREST first within a group, alphabetical between equals. Rarity
// is the closest thing an item row has to "how much this hands you", so the top of
// every block is the strongest thing the bag holds of that type.
bool listsBefore(const OwnedStack& a, const OwnedStack& b) {
    if (a.key != b.key) return a.key < b.key;
    if (a.def->rarity != b.def->rarity) return a.def->rarity > b.def->rarity;
    return std::strcmp(a.def->displayName, b.def->displayName) < 0;
}

// A category filter narrows WITHIN the Quest type, so its one group header names the
// category (KEYS/TOOLS) rather than the type it happens to live under. The Lockout
// RESOLVE group (key -1) always keeps its own label.
const char* headerLabel(int key, ItemFilter filter) {
    const bool namesCategory = filter == ItemFilter::Keys || filter == ItemFilter::Tools;
    return (namesCategory && key >= 0) ? itemFilterLabel(filter) : groupLabel(key);
}

void appendGrouped(std::vector<InvRow>& rows, const ContentRegistry& reg,
                   const std::vector<OwnedStack>& owned, ItemFilter filter) {
    int curKey = 0x7fffffff;
    for (const OwnedStack& o : owned) {
        if (o.key != curKey) {
            curKey = o.key;
            rows.push_back({RowKind::Header, headerLabel(o.key, filter), nullptr, 0, nullptr});
        }
        rows.push_back({RowKind::Item, o.def->displayName, o.def, o.qty, itemIcon(reg, o.def->id)});
    }
}

}  // namespace

bool inventoryHoldsMeal(const ContentRegistry& reg, const Inventory& inv) {
    for (const Inventory::Stack& s : inv.stacks()) {
        const ItemDef* d = reg.item(s.id);
        if (d && itemIsMeal(*d)) return true;
    }
    return false;
}

std::vector<InvRow> buildInventoryRows(const ContentRegistry& reg,
                                       const Inventory& inv, ItemOrder order,
                                       ItemFilter filter) {
    // One pass over the bag. The meal check rides along on every stack, filtered or
    // not, so the notice below agrees with inventoryHoldsMeal.
    std::vector<OwnedStack> owned;
    bool holdsMeal = false;
    for (const Inventory::Stack& s : inv.stacks()) {
        const ItemDef* d = reg.item(s.id);
        if (!d) continue;
        holdsMeal = holdsMeal || itemIsMeal(*d);
        if (listShows(filter, *d)) owned.push_back({d, s.qty, groupKey(*d, order)});
    }
    std::sort(owned.begin(), owned.end(), listsBefore);

    std::vector<InvRow> rows;
    // Nothing under FOOD: say where food comes from before anything else, on the two
    // lists that would have shown it. Food is found or bought on the walk, never in a
    // menu, and an empty bag is otherwise silent about that.
    const bool listsFood = filter == ItemFilter::All || filter == ItemFilter::Food;
    if (listsFood && !holdsMeal)
        rows.push_back({RowKind::Notice, kNoMealNotice, nullptr, 0, nullptr});
    appendGrouped(rows, reg, owned, filter);
    return rows;
}

int firstSelectableRow(const std::vector<InvRow>& rows) {
    for (int i = 0; i < static_cast<int>(rows.size()); ++i)
        if (!isHeading(rows[i].kind)) return i;
    return -1;
}

int restingRow(const std::vector<InvRow>& rows, int at) {
    if (at < 0) return firstSelectableRow(rows);
    const int n = static_cast<int>(rows.size());
    for (int i = at; i < n; ++i)
        if (!isHeading(rows[i].kind)) return i;
    for (int i = std::min(at, n) - 1; i >= 0; --i)
        if (!isHeading(rows[i].kind)) return i;
    return -1;
}

int stepSelectableRow(const std::vector<InvRow>& rows, int cur, int dir) {
    const int n = static_cast<int>(rows.size());
    if (n == 0) return -1;
    for (int step = 0; step < n; ++step) {
        cur = (cur + dir + n) % n;
        if (!isHeading(rows[cur].kind)) return cur;
    }
    return cur;  // all headers (shouldn't happen)
}

}  // namespace mal
