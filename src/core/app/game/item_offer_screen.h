// item_offer_screen.h: the ITEM OFFER (Nav::ItemOffer): the held items that would help right now,
// put in front of the player as an egg starts incubating, and a NOT NOW row. B uses one and keeps
// the list open while another would still help. Which qualify is the game's (game_offer.cpp).
#pragma once

#include <vector>

#include "core/app/game/screen_host.h"
#include "core/device/platform.h"

namespace mal {

class Framebuffer;
struct ItemDef;

// What the offer needs from the game. Game implements it; a test can too.
class ItemOfferHost : public virtual ScreenHost {
public:
    // The held items worth offering right now, in inventory order.
    virtual std::vector<const ItemDef*> eggOfferItems() const = 0;
    virtual void useOfferedItem(const ItemDef& item) = 0;
    virtual void leaveItemOffer() = 0;   // back to the egg

protected:
    ~ItemOfferHost() = default;
};

class ItemOfferScreen {
public:
    void open() { row_ = 0; }
    void onButton(ItemOfferHost& host, const ButtonEvent& ev);
    void draw(Framebuffer& fb, const ItemOfferHost& host) const;

private:
    int row_ = 0;
};

}  // namespace mal
