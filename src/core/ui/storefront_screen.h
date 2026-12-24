// storefront_screen.h: the shop an explore walk stops at, items or mods.
#pragma once

#include "core/content/areas/area_defs.h"   // kMaxShopCostItems

namespace mal {

class Framebuffer;

// One rendered shop row for drawShop: resolved display strings/counts so the
// render layer stays registry-agnostic (ShopScreen::draw resolves the ids).
struct ShopRowView {
    const char* name = "";
    int bitsPrice = 0;
    int stock = 0;                                    // remaining THIS visit
    int costCount = 0;                                 // 0..kMaxShopCostItems
    const char* costName[kMaxShopCostItems] = {};
    int costQty[kMaxShopCostItems] = {};
    // What the SHOPPER already has of this row's goods, and the ceiling on it
    // (0 = uncapped). A mod row is the un-equipped spare pool against MOD STORAGE
    // (Shop::held / heldCap), drawn as the "HAVE n/cap" the mod
    // detail panel uses (mods_screen.h), and a full pool is what the STORAGE FULL buy
    // reason names, so the row carries the number that reason is derived from. An
    // uncapped row (an item stack) draws no HAVE column at all: with no ceiling to
    // measure against it would only cost the name the width it reads in.
    int held = 0;
    int heldCap = 0;
};

// The tightest description budget on any screen: a storefront squeezes the selected
// row's own prose between the last listing and the buy reason. This is the worst case,
// a storefront stocking the full kShopMaxRows. A shop with one or two listings leaves
// several times as much room. Public so a content row stocked by an area shop
// (content/areas/<id>/area.cpp) can be held to the worst case, since anything longer
// is truncated when the shop is full.
constexpr int kShopDescLines = 3;

// Shop event: a storefront explore event (item shop OR mod shop, same chrome): the
// storefront banner, an arbitrary-length list of rows (windowed + scrollable past
// kShopMaxRows, mirroring the Rig Shop's list, game_rig_shop.h), the player's
// wallet, the selected row's description, and a hint band naming the keys that do something.
// Dual-coded (counts + text), grayscale-safe. No new art; reuses the event chrome.
struct StorefrontView {
    const char* storeName = "";
    int walletBits = 0;
    const ShopRowView* rows = nullptr;
    int rowCount = 0;
    int cursor = 0;                  // the SELECTED row
    const char* selectedDescription = "";
    const char* statusLine = "";     // why a buy is (un)available for the selected row
    bool canBuy = false;             // whether B does anything, so whether the band offers it
    int beat = 0;
};
void drawShop(Framebuffer& fb, const StorefrontView& v);

}  // namespace mal
