// shop_screen.h: an explore storefront (Nav::Shop / Nav::ModShop), as a feature that owns
// its own state.
//
// The storefront list with the focused row's description and the till's answer. The
// screen holds its cursor, resolves the visit's rows for drawing and puts the till's
// answer into words. The visit (core/model/storefront_visit.h) and the till over it
// (core/model/shop_till.h) are handed to it.
#pragma once

#include "core/device/platform.h"
#include "core/model/shop_till.h"

namespace mal {

class ContentRegistry;
class Framebuffer;
struct Operator;

// What a storefront needs from the game. Game implements it; a test can too.
class ShopHost {
public:
    virtual const Operator& operatorRecord() const = 0;   // the wallet
    virtual const ContentRegistry& content() const = 0;
    virtual int screenBeat() const = 0;
    // The visit on screen (core/model/storefront_visit.h), or null with none.
    virtual const StorefrontVisit* storefrontVisit() const = 0;
    virtual ShopTill shopTill() const = 0;

    virtual void buyShopItem(int i) = 0;   // inert unless the till answers CanBuy
    virtual void leaveShop() = 0;          // C: back to the walk
    // Any press restarts the hands-off hold, so an engaged shopper is not auto-left.
    virtual void holdShopOpen() = 0;

protected:
    ~ShopHost() = default;
};

class ShopScreen {
public:
    void enter() { row_ = 0; }
    void onButton(ShopHost& host, const ButtonEvent& ev);
    // A step is activity, so it holds the storefront open like any press.
    void stepList(ShopHost& host, int dir);
    void draw(Framebuffer& fb, const ShopHost& host) const;
    // The till's answer for the focused row, spelled out so it survives grayscale:
    // "SOLD OUT" / "STORAGE FULL" / "NOT ENOUGH BITS" / "NOT ENOUGH ITEMS" / "CAN BUY".
    // A verdict rather than a prompt: the hint band already says B BUY.
    const char* statusLine(const ShopHost& host) const;

    int row() const { return row_; }

private:
    int row_ = 0;
};

}  // namespace mal
