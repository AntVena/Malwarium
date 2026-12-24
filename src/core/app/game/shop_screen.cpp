#include "core/app/game/shop_screen.h"

#include <vector>

#include "core/app/operator.h"
#include "core/content/registry.h"
#include "core/ui/storefront_screen.h"
#include "core/ui/layout.h"

namespace mal {

namespace {

const char* answerWords(ShopAnswer a) {
    switch (a) {
        case ShopAnswer::NoRow: return "";
        case ShopAnswer::CanBuy: return "CAN BUY";
        case ShopAnswer::SoldOut: return "SOLD OUT";
        case ShopAnswer::StorageFull: return "STORAGE FULL";
        case ShopAnswer::NotEnoughBits: return "NOT ENOUGH BITS";
        case ShopAnswer::NotEnoughItems: return "NOT ENOUGH ITEMS";
    }
    return "";
}

ShopRowView rowView(const Shop& shop, const ShopperHoldings& who, int i,
                    const ContentRegistry& reg) {
    const ShopListingDef& def = *shop.listing(i);
    ShopRowView r;
    r.name = shop.name(i, reg);
    r.bitsPrice = def.bitsPrice;
    r.stock = shop.stock(i);
    for (const ShopItemCost& c : def.costs) {
        if (!c.itemId) continue;
        const ItemDef* it = reg.item(c.itemId);
        r.costName[r.costCount] = it ? it->displayName : c.itemId;
        r.costQty[r.costCount++] = c.qty;
    }
    r.held = shop.held(i, who);
    r.heldCap = shop.heldCap(i, who);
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
    const Shop* shop = host.shop();
    row_ = stepRow(row_, shop ? shop->listingCount() : 0, dir);
}

const char* ShopScreen::statusLine(const ShopHost& host) const {
    const Shop* shop = host.shop();
    return shop ? answerWords(shop->answer(row_, host.shopperHoldings())) : "";
}

void ShopScreen::draw(Framebuffer& fb, const ShopHost& host) const {
    const Shop* shop = host.shop();
    if (!shop) return;
    // Plain rows, so storefront_screen.cpp's drawShop stays registry-agnostic.
    const ShopperHoldings who = host.shopperHoldings();
    std::vector<ShopRowView> rows;
    for (int i = 0; i < shop->listingCount(); ++i)
        rows.push_back(rowView(*shop, who, i, host.content()));
    const EffectText description = shop->description(row_, host.content());   // outlives the draw
    StorefrontView v;
    v.storeName = shop->storeName();
    v.walletBits = host.operatorRecord().bits;
    v.rows = rows.data();
    v.rowCount = static_cast<int>(rows.size());
    v.cursor = row_;
    v.selectedDescription = description.c_str();
    const ShopAnswer answer = shop->answer(row_, who);
    v.statusLine = answerWords(answer);
    v.canBuy = answer == ShopAnswer::CanBuy;
    v.beat = host.screenBeat();
    drawShop(fb, v);
}

}  // namespace mal
