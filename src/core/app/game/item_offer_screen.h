// item_offer_screen.h: the ITEM OFFER (Nav::ItemOffer), a rare-moment item put in front of
// the player at the moment it matters.
//
// The moment is an egg that has started incubating (the Boot Accelerator); a dive's gear
// has a screen of its own (dive_prep_screen.h). A list of the held items that would do
// something right now, plus a NOT NOW row. B on an item uses it and keeps the list open
// while another would still help; B on the last row and C leave. The screen holds its
// cursor. Which items qualify and using one are the game's (game_offer.cpp), through
// ItemOfferHost.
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
