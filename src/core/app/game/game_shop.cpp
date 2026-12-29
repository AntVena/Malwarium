// game_shop.cpp (the EXPL storefronts): opening one, leaving it, and what a purchase does to the
// rest of the game. The rows are the area's (AreaStorefrontDef), and what a row is, whether it can
// be bought and the buying are the Shop's (core/model/shop.h).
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
    show(nav);
}

void Game::startShopEvent() {
    openShop(std::make_unique<ItemShop>(area(walk_.sector).shop), Nav::Shop);
}

void Game::startModShopEvent() {
    openShop(std::make_unique<ModShop>(area(walk_.sector).modShop), Nav::ModShop);
}

void Game::buyShopItem(int i) {
    const Shopper shopper{player_.op.bits, player_.bag, player_.op.modPool, rig().modStorageCap()};
    if (!openShop_ || !openShop_->buy(i, shopper)) return;   // the sign says why

    char buf[28];
    std::snprintf(buf, sizeof(buf), "BOUGHT %s", openShop_->name(i, registry_));
    log_.push(LogEventType::ItemGained, buf);
    markSaveDirty();
}

void Game::leaveShop() {
    openShop_.reset();
    walk_.say("LEFT THE SHOP");
    returnToExplore();
}

}  // namespace mal
