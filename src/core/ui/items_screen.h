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
    // The two Rig Shop filter rows. EITHER puts the active-tab chip in the header (you
    // always know which category you're looking at), and each contributes its own word
    // to the bottom hint band: HOLD FILTER for the gesture, C TYPES for the walk back to
    // the tiles.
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
    const char* gate = nullptr;      // why the Use action is shut, or nullptr for open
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

} // namespace mal
