// items_menu.h: the pet face's ITEMS slot, as a feature that owns its own state.
//
// ITEMS is two screens behind one slot: the category tile picker (when the Rig Shop's
// Type-Picker is owned) and the grouped list behind it. ItemsMenu holds which screen is
// up, both cursors, the active filter and the list's rows. The rows are rebuilt only
// when the bag, the filter or the order changes, so stepping and redrawing reuse them.
// It also holds the item detail page's subject. What using an item does is the game's,
// which ItemsMenu reaches through ItemsHost.
//
// This header names no core/ui type, so game.h can hold an ItemsMenu by value: the
// rows' element type is only declared here, and every member that needs it complete is
// defined in items_menu.cpp.
#pragma once

#include <cstdint>
#include <vector>

#include "core/device/platform.h"
#include "core/model/pet_upgrades.h"
#include "core/ui/items_screen.h"
#include "core/ui/ui_state.h"

namespace mal {

class ContentRegistry;
class Framebuffer;
class Inventory;
struct InvRow;
struct ItemDef;

enum class ItemsView : uint8_t { Picker, List };

// Where an item is being used from. From the Lockout, a meal or a resolving item clears
// the crisis instead of returning to the ITEMS list.
enum class ItemUseFrom : uint8_t { Bag, Lockout };

// What ITEMS needs from the game. Game implements it; a test can too.
class ItemsHost {
public:
    virtual const ContentRegistry& content() const = 0;
    virtual const Inventory& inventory() const = 0;
    virtual bool itemTabsUnlocked() const = 0;
    virtual bool itemPickerUnlocked() const = 0;
    virtual PetLifetimeGates petLifetimeGates() const = 0;
    // The active pet's palate (Pet::foodsEaten) and its favourite dish once found
    // (Pet::foundFavouriteFood): what the "?" / FAV tags read.
    virtual const std::vector<const ItemDef*>& petFoodsTasted() const = 0;
    virtual const ItemDef* petFavouriteFound() const = 0;
    // Can `d` be used right now, from `from`? When not, `gateMsg` says why, in the words
    // the page shows.
    virtual bool itemUsable(const ItemDef& d, ItemUseFrom from, const char*& gateMsg) const = 0;

    virtual void useItem(const ItemDef& d, ItemUseFrom from) = 0;
    virtual void openDetail() = 0;        // the list -> the focused item's page
    virtual void closeDetail() = 0;       // the page -> the list
    virtual void returnToLockout() = 0;   // C on a list opened from the Lockout modal
    virtual void leaveToCarousel() = 0;
    virtual void armHoldB() = 0;          // B pressed; the release or the hold decides

protected:
    ~ItemsHost() = default;
};

class ItemsMenu {
public:
    ItemsMenu();
    ~ItemsMenu();
    ItemsMenu(const ItemsMenu&);
    ItemsMenu& operator=(const ItemsMenu&);

    // Every entry resets the filter and cursors. A Lockout entry lands on the list, since
    // a crisis gets no extra screen; otherwise an owned picker comes first. Opened from
    // the Lockout, the list floats the resolving items to the top and C goes back to it.
    void enter(const ItemsHost& host, ItemUseFrom from);
    void onButton(ItemsHost& host, const ButtonEvent& ev);
    // Step the focused screen's cursor by `dir`, wrapping. The A tap, the A hold-repeat
    // and the C backward walk (game_listnav.cpp) all land here.
    void stepList(const ItemsHost& host, int dir);
    // B released on the list before the filter hold landed: open the focused item.
    void releaseB(ItemsHost& host);
    // B held `heldMs` so far. On the list, once the type tabs are owned, past
    // kItemFilterHoldMs it moves to the next filter and re-parks the cursor on the new
    // list's first row. True once the hold has landed, so the release that follows is
    // not also a tap.
    bool holdB(const ItemsHost& host, uint32_t heldMs);
    void draw(Framebuffer& fb, const ItemsHost& host, int beat) const;
    // The item detail page (Nav::Detail under ITEMS): B uses the item, C goes back.
    void onDetail(ItemsHost& host, const ButtonEvent& ev);
    void drawDetail(Framebuffer& fb, const ItemsHost& host, int beat) const;
    // The item the detail page is showing, or null before one is opened.
    const ItemDef* detail() const { return detail_; }

    ItemsView view() const { return view_; }
    ItemUseFrom from() const { return from_; }
    ItemFilter filter() const { return filter_; }
    int row() const { return row_; }
    int pickRow() const { return pickRow_; }

private:
    void onPicker(ItemsHost& host, const ButtonEvent& ev);
    void onList(ItemsHost& host, const ButtonEvent& ev);
    void openFocused(ItemsHost& host);
    void cycleFilter(const ItemsHost& host);
    void parkOnFirstRow(const ItemsHost& host);
    // The row the cursor is on. The bag can change while the list is out of sight (the
    // detail page spends the last of a stack), so row_ is read through here.
    int cursor(const ItemsHost& host) const { return restingRow(rows(host), row_); }
    const std::vector<InvRow>& rows(const ItemsHost& host) const;

    ItemsView view_ = ItemsView::List;
    ItemUseFrom from_ = ItemUseFrom::Bag;
    ItemFilter filter_ = ItemFilter::All;
    int row_ = 0;       // where the cursor was last put, an index into rows(); see cursor()
    const ItemDef* detail_ = nullptr;
    int pickRow_ = 0;   // index into kItemPickerTiles

    // What rows_ was built from. A draw is const and still has to see a bag that changed
    // since the last press, so the cache refreshes from const members.
    struct RowsKey {
        uint32_t stamp = 0;   // Inventory::stamp; 0 is never issued, so it reads stale
        ItemFilter filter = ItemFilter::All;
        ItemOrder order = ItemOrder::ByGroup;
    };
    mutable std::vector<InvRow> rows_;
    mutable RowsKey rowsKey_;
};

}  // namespace mal
