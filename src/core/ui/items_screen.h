// items_screen.h (ITEMS submenu): the type picker, the inventory list (L2) and the item detail
// (L3), drawn from core/ui/item_rows.h.
#pragma once

#include <vector>

#include "core/content/defs.h"
#include "core/ui/item_rows.h"

namespace mal {

class Framebuffer;
struct SpriteData;

// L2 type-picker. `cursor` indexes kItemPickerTiles.
void drawItemTypePicker(Framebuffer& fb, int cursor);

// L2 inventory list. Each item row carries its rarity twice: the icon takes the rarity
// tint, and a four-cell ladder beside the count lights one cell per tier, so the
// ordering's "best first" claim is checkable on the row, in grayscale.
struct ItemsListView {
    int cursor = 0;                  // a row index into the rows (must be selectable)
    // The Lockout context: the header says so, and the list never offers "C TYPES"
    // because that context never routes through the picker.
    bool lockout = false;
    ItemFilter filter = ItemFilter::All;
    // The two Rig Shop filter rows. EITHER puts the active tab in the header, and each adds its own
    // word to the hint band: HOLD FILTER, and C TYPES.
    bool tabsOwned = false;
    bool pickerOwned = false;
    // Pet::lifetimeGates: a once-per-pet grant gets a solid pip while this pet can still take it,
    // and a hollow one once spent. Null marks nothing.
    const PetLifetimeGates* gates = nullptr;
    // The pet's palate: tags a food row "?" until this pet has eaten it, and FAV on its
    // found favourite. Null leaves every row untagged.
    const PetPalate* palate = nullptr;
    int beat = 0;
};
void drawItemsList(Framebuffer& fb, const std::vector<InvRow>& rows, const ItemsListView& v);

// Lines the ITEMS detail panel holds: name, readout grid and prose. Published so the gates hold
// every item's text to it.
int itemDetailPanelLines();

// L3 item detail.
struct ItemDetailView {
    const SpriteData* icon = nullptr;
    int qty = 0;
    const char* gate = nullptr;      // why the Use action is shut, or nullptr for open
    // The once-per-pet line under HAVE: whether THIS pet has taken what the row grants. Spent, it
    // is still a very good meal, so nothing else on the page would say.
    LifetimeMark lifetime = LifetimeMark::None;
    // Spelled out at the right end of the HAVE line, on a food only.
    TasteMark taste = TasteMark::None;
    int beat = 0;
};
void drawItemDetail(Framebuffer& fb, const ItemDef& def, const ItemDetailView& v);

} // namespace mal
