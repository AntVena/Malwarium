// item_rows.h: what the ITEMS list holds, before anything is drawn: the bag grouped, sorted and
// filtered into rows, where the cursor may rest among them, and what a row says about the pet
// (its once-per-life grant, its palate). Built from the ContentRegistry against the live
// Inventory, so there is no item table here. core/ui/items_screen.h draws it.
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

// One rendered row: an item with its count, or a non-selectable heading (a group
// name, or the notice that says where food comes from).
struct InvRow {
    RowKind kind;
    const char* label;        // heading text (FOOD/INGREDIENTS/BUFFS/QUEST) or item name
    const ItemDef* def;       // null on a heading
    int qty;
    const SpriteData* icon;   // ICON_ITEM_* (null on a heading)
};

// Two Rig Shop rows read ItemFilter (ui_state.h) on two different axes:
//   * ITEMS Type-Tabs (hold-B on the list) walks the TYPE axis, ALL/FOOD/BUFFS/TOOLS/QUEST.
//   * ITEMS Type-Picker (the L2 tile screen) walks the finer CATEGORY axis,
//     ALL/FOOD/INGREDIENTS/BUFFS/KEYS/TOOLS: QUEST split into the keys you spend
//     and the tools you carry (ItemDef::Category), and FOOD split into cooked
//     dishes and the recipe ingredients you almost never eat directly
//     (itemIsRecipeIngredient, content_recipes.h). Owning it upgrades hold-B to
//     that axis too, so the picker and the gesture never disagree about what a
//     tab means.
// FOOD lists meals only on either axis: ingredients show under ALL and INGREDIENTS.
// All = the full grouped list, and what every player without an upgrade sees:
// FOOD there still groups into a FOOD block and an INGREDIENTS block underneath
// it (buildInventoryRows), just without a filter to narrow to only one.

// Short chip word for the active filter (ALL/FOOD/BUFFS/QUEST/KEYS/TOOLS/
// INGREDIENTS): shown in the ITEMS header once a filter upgrade is owned, and on
// the picker's tiles.
const char* itemFilterLabel(ItemFilter f);
// The hold-B cycle order. The Tabs axis walks ALL -> FOOD -> BUFFS -> TOOLS -> QUEST -> ALL;
// the Category axis, for a rig that owns the type-picker, walks
// ALL -> FOOD -> INGREDIENTS -> BUFFS -> KEYS -> TOOLS -> ALL. Either way an off-axis filter
// lands back on ALL.
enum class ItemFilterAxis : uint8_t { Tabs, Category };
ItemFilter nextItemFilter(ItemFilter f, ItemFilterAxis axis);

// Resolve an item's inventory icon (ICON_ITEM_<UPPER ID>) via the registry.
const SpriteData* itemIcon(const ContentRegistry& reg, const char* id);

// Does the bag hold a MEAL: a Food row that is not a recipe ingredient, i.e. anything
// the list files under FOOD rather than INGREDIENTS (itemIsMeal, content_recipes.h)?
// Game::careAttention reads this to send a hungry pet's "!" to EXPL instead.
bool inventoryHoldsMeal(const ContentRegistry& reg, const Inventory& inv);

// The notice the list opens with when the bag holds no meal (kNoMealNotice): where
// food comes from, since the menu that fixes hunger cannot fix it with nothing in it.
extern const char* const kNoMealNotice;

// Build the grouped, sorted inventory: only stacks with qty>0, ordered
// FOOD -> INGREDIENTS -> BUFFS -> QUEST with a header row per group, and RAREST
// FIRST inside each group (Epic -> Common, alphabetical between items of equal
// rarity). FOOD/INGREDIENTS is a split of the same Type::Food, not two types:
// cooked dishes first, then the recipe ingredients a player rarely eats directly.
// `order` LockoutFirst floats Lockout-resolving items to the very top.
// `filter` narrows the set to one type first; All = no narrowing.
// With no meal held, an ALL or FOOD list opens on a kNoMealNotice header row.
std::vector<InvRow> buildInventoryRows(const ContentRegistry& reg,
                                       const Inventory& inv,
                                       ItemOrder order = ItemOrder::ByGroup,
                                       ItemFilter filter = ItemFilter::All);

// First selectable (non-heading) row index, or -1 if the list is empty.
int firstSelectableRow(const std::vector<InvRow>& rows);
// Where a cursor left at `at` rests in rows that may have changed under it: on that row
// if it is an item, else the next item down, else the last one. -1 with no items.
int restingRow(const std::vector<InvRow>& rows, int at);
// Step from `cur` by `dir` (+1/-1), skipping headings and wrapping.
int stepSelectableRow(const std::vector<InvRow>& rows, int cur, int dir);

// --- ITEMS type-picker (the Rig Shop's "ITEMS Type-Picker" upgrade) ----------
// The L2 tile screen the ITEMS submenu opens on once the upgrade is owned: pick a
// category, then B drills into that filtered list (C on the list walks back here).

// The picker's fixed tile order, labelled by itemFilterLabel. Tiles carry no unit
// count: a total across a category says nothing about which items it holds, and the
// list behind an empty tile says "- NO MATCHING ITEMS -". There is no CACHES tile:
// buildInventoryRows lists a Sealed Cache only under ALL, in its own CACHES group,
// since they open in the Hacker VAULT.
inline constexpr ItemFilter kItemPickerTiles[] = {
    ItemFilter::All,  ItemFilter::Food, ItemFilter::Ingredients,
    ItemFilter::Buffs, ItemFilter::Keys, ItemFilter::Tools};
inline constexpr int kItemPickerTileCount =
    static_cast<int>(sizeof(kItemPickerTiles) / sizeof(kItemPickerTiles[0]));

// Whether a row carries a ONCE-PER-PET grant, and whether the active pet has taken it.
// Three states, not two: an ordinary item has nothing to spend, and "no grant" must never
// draw the same as "grant already taken". Resolved from the row's own effects plus the
// pet's gates (lifetimeGrantSpent, core/model/pet_upgrades.h) rather than a list of ids,
// so a new Epic dish is marked the day its row lands.
enum class LifetimeMark : uint8_t { None, Unspent, Spent };
LifetimeMark lifetimeMark(const ItemDef& d, const PetLifetimeGates& gates);

// What the active pet's palate says about a food row: never fed it, fed it, or it is the
// pet's found favourite. None on anything that is not eaten (markFoodEaten's rule), so a
// key or a buff never reads as untasted. `eaten` is Pet::foodsEaten and `favourite` is
// Pet::foundFavouriteFood, the same pair STAT's FOODS grid reads (buildFoodRows), so a
// favourite still secret marks nothing.
enum class TasteMark : uint8_t { None, Untasted, Tasted, Favourite };
struct PetPalate {
    const std::vector<const ItemDef*>* eaten = nullptr;
    const ItemDef* favourite = nullptr;
};
TasteMark tasteMark(const ItemDef& d, const PetPalate& palate);

} // namespace mal
