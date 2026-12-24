// items_screen.h (ITEMS submenu): grouped inventory list (L2) + item
// detail (L3). The list is built from the ContentRegistry against the live
// Inventory, so it stays data-driven (no hardcoded item table here).
#pragma once

#include <vector>

#include "core/content/defs.h"
#include "core/model/pet_upgrades.h"  // PetLifetimeGates: the once-per-life note
#include "core/ui/row_kind.h"
#include "core/ui/ui_state.h"  // ItemFilter

namespace mal {

class Framebuffer;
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

// True if Use of this item resolves a Lockout (food, or the two active quest
// items). Shared by the list sort and the engine's Use handler.
bool itemResolvesLockout(const ItemDef& d);

// Does the bag hold a MEAL: a Food row that is not a recipe ingredient, i.e. anything
// the list files under FOOD rather than INGREDIENTS? An ingredient feeds a token
// amount, so a bag of them is, for the purpose of keeping a pet fed, an empty one.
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

// L2 type-picker. `cursor` indexes kItemPickerTiles.
void drawItemTypePicker(Framebuffer& fb, int cursor);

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

// L2 inventory list. Each item row carries its rarity twice: the icon takes the rarity
// tint, and a four-cell ladder beside the count lights one cell per tier, so the
// ordering's "best first" claim is checkable on the row, in grayscale.
struct ItemsListView {
    int cursor = 0;                  // a row index into the rows (must be selectable)
    // The Lockout context: the header says so, and the list never offers "C TYPES"
    // because that context never routes through the picker.
    bool lockout = false;
    ItemFilter filter = ItemFilter::All;
    // The two Rig Shop filter rows. EITHER puts the active-tab chip in the header (you
    // always know which category you're looking at), and each contributes its own word
    // to the bottom hint band: "HOLD B FILTER" for the gesture, "C TYPES" for the walk
    // back to the tiles. With neither owned the list is pixel-identical to a rig that
    // has bought no filter upgrade at all.
    bool tabsOwned = false;
    bool pickerOwned = false;
    // Game::petLifetimeGates: marks the rows carrying a once-per-pet grant with a solid
    // pip for one this pet can still take and a hollow one for a grant already spent, so
    // "which of these still upgrades my pet" is answerable while scrolling. Null leaves
    // every row unmarked, which is what a caller with no pet wants.
    const PetLifetimeGates* gates = nullptr;
    // The pet's palate: tags a food row "?" until this pet has eaten it, and FAV on its
    // found favourite. Null leaves every row untagged.
    const PetPalate* palate = nullptr;
    int beat = 0;
};
void drawItemsList(Framebuffer& fb, const std::vector<InvRow>& rows, const ItemsListView& v);

// Lines the ITEMS detail panel holds: the name, the readout grid and the prose all
// share this band. Published because the content tests hold every item's readout +
// description to it, and a copy of the number in the test is a copy that goes stale
// the first time the band or the line height moves.
int itemDetailPanelLines();

// L3 item detail.
struct ItemDetailView {
    const SpriteData* icon = nullptr;
    int qty = 0;
    bool usable = false;             // gates the Use action...
    const char* gateMsg = "";        // ...and when it is shut, says where the item applies
    // Adds the once-per-pet line under HAVE, stating in words whether THIS pet has
    // already taken what the row grants. The detail page is where a player goes to ask
    // before spending one, and nothing else on it says so (the row is still perfectly
    // usable once spent: an Epic dish that has paid out is still a very good meal).
    LifetimeMark lifetime = LifetimeMark::None;
    // Spelled out at the right end of the HAVE line, on a food only.
    TasteMark taste = TasteMark::None;
    int beat = 0;
};
void drawItemDetail(Framebuffer& fb, const ItemDef& def, const ItemDetailView& v);

// One item a cache produced, with its icon for the row.
struct YieldItem {
    const ItemDef* def = nullptr;
    const SpriteData* icon = nullptr;
};

// Cache-yield reveal: what a just-opened Sealed Cache produced. `cache` names the
// container (+ its rarity, for the tag colour); `bits` is the Bits paid; `items` are the
// 0-2 items drawn. All dual-coded (names + counts + rarity word), so it reads in
// grayscale.
void drawCacheYield(Framebuffer& fb, const ItemDef& cache, int bits, const YieldItem* items,
                    int count);

// Bulk cache-open aggregate tally row (e): one distinct item id + how many
// were drawn across every cache opened in a single bulk action.
struct BulkYieldRow {
    const ItemDef* def;
    const SpriteData* icon;
    int count;
};

// Bulk cache-open reveal (e, the Hacker VAULT hold-B "open all"): `cache` names the
// kind of cache the stack held (its rarity tag colours the header). Dual-coded,
// grayscale-safe.
struct BulkYieldView {
    int cachesOpened = 0;            // the totals...
    int bits = 0;
    const BulkYieldRow* rows = nullptr;   // ...and the aggregated per-item tally
    int count = 0;
    // Windowed exactly like drawItemsList/drawMovePicker (scrollbar past the window) so
    // an arbitrarily long tally never overruns the screen.
    int cursor = 0;
    int beat = 0;                    // scrolls the focused row's name beside its count
};
void drawBulkYield(Framebuffer& fb, const ItemDef& cache, const BulkYieldView& v);

// Rollback stat picker: shed one earned combat-stat point (−1 level) to
// re-roll it. `points` are the 4 earned counts (power/defense/speed/max-Health);
// `cursor` is the focused row. Rows with 0 points read "can't reduce" and are
// ineligible (greyed): the cursor only ever lands on an eligible row. Dual-coded
// (cursor + `+n` / `can't reduce` text), grayscale-safe.
void drawRollbackPicker(Framebuffer& fb, const int points[4], int cursor);

// Repartition stat picker: move one earned combat-stat point onto a stat of the
// operator's choosing (same level, same total, a different shape). One screen over the
// picker's TWO steps, told apart by `from`: -1 is the FROM step and draws exactly like
// the Rollback picker above (0-point rows read "can't reduce" and are ineligible),
// while a set `from` is the TO step. The source row is marked with its pending -1, and
// every other row is a legal destination however few points it has. `cursor` is the
// focused row. Dual-coded (cursor + the signed +1/-1 marks + the step's own purpose
// line and hint band), grayscale-safe.
void drawRepartitionPicker(Framebuffer& fb, const int points[4], int cursor, int from);

} // namespace mal
