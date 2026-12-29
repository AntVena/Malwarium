// item_rows.h: what the ITEMS list holds, before anything is drawn (core/ui/items_screen.h draws
// it): the bag grouped, sorted and filtered, where the cursor may rest, and what a row says about
// the pet.
#pragma once

#include <vector>

#include "core/content/defs.h"
#include "core/model/pet_upgrades.h"  // PetLifetimeGates: the once-per-life note
#include "core/ui/row_kind.h"
#include "core/ui/ui_state.h"  // ItemFilter

namespace mal {

class ContentRegistry;
class Inventory;
struct SpriteData;

// An item with its count, or a heading.
struct InvRow {
    RowKind kind;
    const char* label;        // heading text (FOOD/INGREDIENTS/BUFFS/QUEST) or item name
    const ItemDef* def;       // null on a heading
    int qty;
    const SpriteData* icon;   // ICON_ITEM_* (null on a heading)
};

// The word for a filter, in the header and on the picker's tiles.
//
// Two Rig Shop rows filter this list on two axes. Tabs (hold-B) walks the TYPES. The Type-Picker
// walks the finer CATEGORIES, with QUEST split into the keys you spend and the tools you carry, and
// ingredients out of FOOD; owning it moves hold-B to that axis too. FOOD means meals on either.
const char* itemFilterLabel(ItemFilter f);
// The hold-B order. A filter from the other axis lands back on ALL.
enum class ItemFilterAxis : uint8_t { Tabs, Category };
ItemFilter nextItemFilter(ItemFilter f, ItemFilterAxis axis);

const SpriteData* itemIcon(const ContentRegistry& reg, const char* id);

// A Food that is not a recipe ingredient (itemIsMeal). Without one, Game::careAttention sends a
// hungry pet's "!" to EXPL.
bool inventoryHoldsMeal(const ContentRegistry& reg, const Inventory& inv);

// Where food comes from, on the menu that cannot fix hunger with nothing in it.
extern const char* const kNoMealNotice;

// FOOD, INGREDIENTS, BUFFS, QUEST, each under a heading and RAREST FIRST, then by name.
// LockoutFirst floats what resolves a Lockout to the top. With no meal held, an ALL or FOOD list
// opens on kNoMealNotice.
std::vector<InvRow> buildInventoryRows(const ContentRegistry& reg,
                                       const Inventory& inv,
                                       ItemOrder order = ItemOrder::ByGroup,
                                       ItemFilter filter = ItemFilter::All);

// -1 on an empty list.
int firstSelectableRow(const std::vector<InvRow>& rows);
// Where a cursor left at `at` rests in rows that may have changed under it: there if it is an item,
// else the next one down, else the last. -1 with no items.
int restingRow(const std::vector<InvRow>& rows, int at);
// By `dir` (+1/-1), skipping headings and wrapping. -1 with no items.
int stepSelectableRow(const std::vector<InvRow>& rows, int cur, int dir);

// --- The type-picker: a tile screen the submenu opens on once the upgrade is owned ---

// No unit counts, since a total says nothing about which items. No CACHES tile: they open in the
// Hacker VAULT, and are listed only under ALL.
inline constexpr ItemFilter kItemPickerTiles[] = {
    ItemFilter::All,  ItemFilter::Food, ItemFilter::Ingredients,
    ItemFilter::Buffs, ItemFilter::Keys, ItemFilter::Tools};
inline constexpr int kItemPickerTileCount =
    static_cast<int>(sizeof(kItemPickerTiles) / sizeof(kItemPickerTiles[0]));

// A ONCE-PER-PET grant, and whether this pet has taken it. Read off the row's own effects
// (lifetimeGrantSpent), so a new Epic dish is marked the day its row lands. An ordinary item is
// None, which must never look like Spent.
enum class LifetimeMark : uint8_t { None, Unspent, Spent };
LifetimeMark lifetimeMark(const ItemDef& d, const PetLifetimeGates& gates);

// What the pet's palate says of a food. None on anything not eaten. The same pair STAT's FOODS grid
// reads (buildFoodRows), so a favourite still secret marks nothing.
enum class TasteMark : uint8_t { None, Untasted, Tasted, Favourite };
struct PetPalate {
    const std::vector<const ItemDef*>* eaten = nullptr;
    const ItemDef* favourite = nullptr;
};
TasteMark tasteMark(const ItemDef& d, const PetPalate& palate);

} // namespace mal
