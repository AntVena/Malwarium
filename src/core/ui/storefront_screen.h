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
    // What the shopper already holds, and the ceiling on it (0 = uncapped). A mod row draws "HAVE
    // n/cap", the number the STORAGE FULL reason comes from. An uncapped row draws none, and keeps
    // the width for its name.
    int held = 0;
    int heldCap = 0;
};

// The tightest description budget on any screen, with the full kShopMaxRows listed. Public so an
// area's stock can be held to it: anything longer is truncated when the shop is full.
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
