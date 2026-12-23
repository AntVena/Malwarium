#include "core/app/game/shop_screen.h"

#include <vector>

#include "core/app/operator.h"
#include "core/content/registry.h"
#include "core/ui/expl_screen.h"
#include "core/ui/layout.h"

namespace mal {

namespace {

const char* tillWords(TillAnswer a) {
    switch (a) {
        case TillAnswer::NoRow: return "";
        case TillAnswer::CanBuy: return "CAN BUY";
        case TillAnswer::SoldOut: return "SOLD OUT";
        case TillAnswer::StorageFull: return "STORAGE FULL";
        case TillAnswer::NotEnoughBits: return "NOT ENOUGH BITS";
        case TillAnswer::NotEnoughItems: return "NOT ENOUGH ITEMS";
    }
    return "";
}

ShopRowView rowView(const StorefrontVisit& visit, const ShopTill& till, int i,
                    const ContentRegistry& reg) {
    const ShopListingDef& def = *visit.listing(i);
    ShopRowView r;
    r.name = visit.name(i, reg);
    r.bitsPrice = def.bitsPrice;
    r.stock = visit.stock(i);
    for (const ShopItemCost& c : def.costs) {
        if (!c.itemId) continue;
        const ItemDef* it = reg.item(c.itemId);
        r.costName[r.costCount] = it ? it->displayName : c.itemId;
        r.costQty[r.costCount++] = c.qty;
    }
    r.held = till.held(i);
    r.heldCap = till.heldCap(i);
    return r;
}

}  // namespace

void ShopScreen::onButton(ShopHost& host, const ButtonEvent& ev) {
    // A cycles the selection through every listing (wraps): on a single-listing
    // storefront it does nothing, so a stray Next press never exits the shop.
    host.holdShopOpen();
    if (ev.button == Button::A) {
        stepList(host, +1);
    } else if (ev.button == Button::B) {
        host.buyShopItem(row_);
    } else if (ev.button == Button::C) {
        host.leaveShop();
    }
}

void ShopScreen::stepList(ShopHost& host, int dir) {
    host.holdShopOpen();
    const StorefrontVisit* visit = host.storefrontVisit();
    row_ = stepRow(row_, visit ? visit->listingCount() : 0, dir);
}

const char* ShopScreen::statusLine(const ShopHost& host) const {
    return tillWords(host.shopTill().answer(row_));
}

void ShopScreen::draw(Framebuffer& fb, const ShopHost& host) const {
    const StorefrontVisit* visit = host.storefrontVisit();
    if (!visit) return;
    // Plain rows, so expl_screen.cpp's drawShop stays registry-agnostic.
    const ShopTill till = host.shopTill();
    std::vector<ShopRowView> rows;
    for (int i = 0; i < visit->listingCount(); ++i)
        rows.push_back(rowView(*visit, till, i, host.content()));
    const EffectText description = visit->description(row_, host.content());   // outlives the draw
    StorefrontView v;
    v.storeName = visit->storeName();
    v.walletBits = host.operatorRecord().bits;
    v.rows = rows.data();
    v.rowCount = static_cast<int>(rows.size());
    v.cursor = row_;
    v.selectedDescription = description.c_str();
    v.statusLine = statusLine(host);
    v.beat = host.screenBeat();
    drawShop(fb, v);
}

}  // namespace mal
