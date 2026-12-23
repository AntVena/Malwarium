// game_shop.cpp (the EXPL storefronts): opening a visit and leaving it, and what a
// purchase does to the rest of the game (part of the Game unit split, core/app/game.h).
//
// The rows belong to the area (content/areas/area_defs.h's AreaStorefrontDef), a visit to
// them is a StorefrontVisit, and whether a row can be bought is the ShopTill's
// (core/model/shop_till.h).
//
// game_explore.cpp owns the walk: stepping, loot rolls, the sub-area boss
// ladder. A shop is reached FROM an explore event and is otherwise independent
// of it: nothing here reads the streak, the boss state or the step counter.
#include "core/app/game.h"

#include <cstdio>

#include "core/content/areas/area_defs.h"
#include "core/model/shop_till.h"

namespace mal {

void Game::openStorefront(const AreaStorefrontDef& front, StorefrontVisit::Goods goods,
                          Nav nav) {
    shopVisit_.emplace(front, goods);
    shop_.enter();
    walk_.eventBeat = 0;   // start the hands-off decision hold
    nav_ = nav;
}

void Game::startShopEvent() {
    openStorefront(area(walk_.sector).shop, StorefrontVisit::Goods::Items, Nav::Shop);
}

void Game::startModShopEvent() {
    openStorefront(area(walk_.sector).modShop, StorefrontVisit::Goods::Mods, Nav::ModShop);
}

ShopTill Game::shopTill() const {
    return ShopTill(storefrontVisit(), op_.bits, inventory_, op_.modPool, modStorageCap());
}

void Game::buyShopItem(int i) {
    const Shopper shopper{op_.bits, inventory_, op_.modPool, modStorageCap()};
    if (!shopVisit_ || !buyListing(*shopVisit_, i, shopper)) return;   // the sign says why

    char buf[28];
    std::snprintf(buf, sizeof(buf), "BOUGHT %s", shopVisit_->name(i, registry_));
    log_.push(LogEventType::ItemGained, buf);
    markSaveDirty();
}

void Game::leaveShop() {
    shopVisit_.reset();
    std::snprintf(walk_.flavor, sizeof(walk_.flavor), "LEFT THE SHOP");
    returnToExplore();
}

}  // namespace mal
