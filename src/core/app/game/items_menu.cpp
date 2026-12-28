#include "core/app/game/items_menu.h"

#include "core/app/operator.h"
#include "core/model/inventory.h"
#include "core/model/pet.h"
#include "core/ui/items_screen.h"
#include "core/ui/layout.h"
#include "tunables.h"

namespace mal {

namespace {
PetPalate palateOf(const Pet& pet) { return {&pet.foodsEaten, pet.foundFavouriteFood()}; }
}  // namespace

ItemsMenu::ItemsMenu() = default;
ItemsMenu::~ItemsMenu() = default;
ItemsMenu::ItemsMenu(const ItemsMenu&) = default;
ItemsMenu& ItemsMenu::operator=(const ItemsMenu&) = default;

const std::vector<InvRow>& ItemsMenu::rows(const ItemsHost& host) const {
    const ItemOrder order =
        from_ == ItemUseFrom::Lockout ? ItemOrder::LockoutFirst : ItemOrder::ByGroup;
    const RowsKey want{host.inventory().stamp(), filter_, order};
    if (want.stamp != rowsKey_.stamp || want.filter != rowsKey_.filter ||
        want.order != rowsKey_.order) {
        rows_ = buildInventoryRows(host.content(), host.inventory(), want.order, filter_);
        rowsKey_ = want;
    }
    return rows_;
}

void ItemsMenu::parkOnFirstRow(const ItemsHost& host) {
    row_ = firstSelectableRow(rows(host));
}

void ItemsMenu::enter(const ItemsHost& host, ItemUseFrom from) {
    from_ = from;
    filter_ = ItemFilter::All;
    const bool picker = from != ItemUseFrom::Lockout && host.rig().owned(kRigRowItemPicker);
    view_ = picker ? ItemsView::Picker : ItemsView::List;
    pickRow_ = 0;
    detail_ = nullptr;
    parkOnFirstRow(host);
}

void ItemsMenu::onButton(ItemsHost& host, const ButtonEvent& ev) {
    if (view_ == ItemsView::Picker) onPicker(host, ev);
    else onList(host, ev);
}

void ItemsMenu::onPicker(ItemsHost& host, const ButtonEvent& ev) {
    if (ev.button == Button::A) {
        stepList(host, +1);
    } else if (ev.button == Button::B) {
        // An EMPTY category still opens: the list says "- NO MATCHING ITEMS -" and C
        // walks back, which reads better than a dead button on a row the screen drew.
        filter_ = kItemPickerTiles[pickRow_];
        view_ = ItemsView::List;
        parkOnFirstRow(host);
    } else if (ev.button == Button::C) {
        host.leaveToCarousel();
    }
}

void ItemsMenu::onList(ItemsHost& host, const ButtonEvent& ev) {
    if (ev.button == Button::A) {
        stepList(host, +1);
    } else if (ev.button == Button::B) {
        // With the type-tabs upgrade, B is a tap/hold pair settled on the release
        // (releaseB) or on the hold (holdB). Without it B opens on the press.
        if (host.rig().owned(kRigRowItemTabs)) host.armHoldB();
        else openFocused(host);
    } else if (ev.button == Button::C) {
        if (from_ == ItemUseFrom::Lockout) host.returnToLockout();
        else if (host.rig().owned(kRigRowItemPicker)) view_ = ItemsView::Picker;
        else host.leaveToCarousel();
    }
}

void ItemsMenu::stepList(const ItemsHost& host, int dir) {
    if (view_ == ItemsView::Picker) {
        pickRow_ = stepRow(pickRow_, kItemPickerTileCount, dir);
        return;
    }
    // Section headers are drawn but never landed on, in either direction.
    const auto& r = rows(host);
    if (const int at = cursor(host); at >= 0) row_ = stepSelectableRow(r, at, dir);
}

void ItemsMenu::openFocused(ItemsHost& host) {
    row_ = cursor(host);
    if (row_ < 0) return;                     // nothing listed
    detail_ = rows(host)[row_].def;
    host.openDetail();
}

void ItemsMenu::releaseB(ItemsHost& host) {
    if (view_ != ItemsView::List || !host.rig().owned(kRigRowItemTabs)) return;
    openFocused(host);
}

bool ItemsMenu::holdB(const ItemsHost& host, uint32_t heldMs) {
    if (view_ != ItemsView::List || !host.rig().owned(kRigRowItemTabs) ||
        heldMs < kItemFilterHoldMs)
        return false;
    cycleFilter(host);
    return true;
}

void ItemsMenu::cycleFilter(const ItemsHost& host) {
    filter_ = nextItemFilter(filter_, host.rig().owned(kRigRowItemPicker) ? ItemFilterAxis::Category
                                                                : ItemFilterAxis::Tabs);
    parkOnFirstRow(host);
}

void ItemsMenu::draw(Framebuffer& fb, const ItemsHost& host, int beat) const {
    if (view_ == ItemsView::Picker) {
        drawItemTypePicker(fb, pickRow_);
        return;
    }
    const PetLifetimeGates gates = host.petRecord().lifetimeGates();
    const PetPalate palate = palateOf(host.petRecord());
    ItemsListView v;
    v.cursor = cursor(host);
    v.lockout = from_ == ItemUseFrom::Lockout;
    v.filter = filter_;
    v.tabsOwned = host.rig().owned(kRigRowItemTabs);
    v.pickerOwned = host.rig().owned(kRigRowItemPicker);
    v.gates = &gates;
    v.palate = &palate;
    v.beat = beat;
    drawItemsList(fb, rows(host), v);
}

void ItemsMenu::onDetail(ItemsHost& host, const ButtonEvent& ev) {
    if (ev.button == Button::B && detail_) {
        host.useItem(*detail_, from_);
    } else if (ev.button == Button::C) {
        host.closeDetail();
    }
}

void ItemsMenu::drawDetail(Framebuffer& fb, const ItemsHost& host, int beat) const {
    if (!detail_) return;
    ItemDetailView v;
    v.gate = host.itemGate(*detail_, from_);
    v.icon = itemIcon(host.content(), detail_->id);
    v.qty = host.inventory().count(detail_->id);
    v.lifetime = lifetimeMark(*detail_, host.petRecord().lifetimeGates());
    v.taste = tasteMark(*detail_, palateOf(host.petRecord()));
    v.beat = beat;
    drawItemDetail(fb, *detail_, v);
}

}  // namespace mal
