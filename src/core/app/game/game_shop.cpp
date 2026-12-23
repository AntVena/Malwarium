// game_shop.cpp (the EXPL storefronts): opening one and leaving it, and what a
// purchase does to the rest of the game (part of the Game unit split, core/app/game.h).
//
// The rows belong to the area (content/areas/area_defs.h's AreaStorefrontDef), and
// what a row is, whether it can be bought and the buying are the Shop's (core/model/shop.h).
//
// game_explore.cpp owns the walk: stepping, loot rolls, the sub-area boss
// ladder. A shop is reached FROM an explore event and is otherwise independent
// of it: nothing here reads the streak, the boss state or the step counter.
#include "core/app/game.h"

#include <cstdio>
#include <memory>
#include <utility>

#include "core/content/areas/area_defs.h"
#include "core/model/shop.h"

namespace mal {

void Game::openShop(std::unique_ptr<Shop> shop, Nav nav) {
    openShop_ = std::move(shop);
    shop_.enter();
    walk_.eventBeat = 0;   // start the hands-off decision hold
    nav_ = nav;
}

void Game::startShopEvent() {
    openShop(std::make_unique<ItemShop>(area(walk_.sector).shop), Nav::Shop);
}

void Game::startModShopEvent() {
    openShop(std::make_unique<ModShop>(area(walk_.sector).modShop), Nav::ModShop);
}

void Game::buyShopItem(int i) {
    const Shopper shopper{op_.bits, inventory_, op_.modPool, modStorageCap()};
    if (!openShop_ || !openShop_->buy(i, shopper)) return;   // the sign says why

    char buf[28];
    std::snprintf(buf, sizeof(buf), "BOUGHT %s", openShop_->name(i, registry_));
    log_.push(LogEventType::ItemGained, buf);
    markSaveDirty();
}

void Game::leaveShop() {
    openShop_.reset();
    std::snprintf(walk_.flavor, sizeof(walk_.flavor), "LEFT THE SHOP");
    returnToExplore();
}

}  // namespace mal
