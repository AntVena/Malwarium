#include "core/model/shop_till.h"

namespace mal {

int ShopTill::held(int i) const {
    const ShopListingDef* l = listing(i);
    if (!l) return 0;
    return visit_->sellsMods() ? mods_.countOf(l->id) : bag_.count(l->id);
}

int ShopTill::heldCap(int i) const {
    return listing(i) && visit_->sellsMods() ? modCap_ : 0;
}

TillAnswer ShopTill::answer(int i) const {
    const ShopListingDef* l = listing(i);
    if (!l) return TillAnswer::NoRow;
    if (visit_->stock(i) <= 0) return TillAnswer::SoldOut;
    // Storage before the wallet: it is the one refusal Bits cannot answer, so naming a
    // price here would send the player off to earn Bits that still would not buy this.
    const int cap = heldCap(i);
    if (cap > 0 && held(i) >= cap) return TillAnswer::StorageFull;
    if (bits_ < l->bitsPrice) return TillAnswer::NotEnoughBits;
    for (const ShopItemCost& c : l->costs)
        if (c.itemId && bag_.count(c.itemId) < c.qty) return TillAnswer::NotEnoughItems;
    return TillAnswer::CanBuy;
}

bool buyListing(StorefrontVisit& visit, int i, const Shopper& s) {
    if (ShopTill(&visit, s.bits, s.bag, s.mods, s.modCap).answer(i) != TillAnswer::CanBuy)
        return false;
    const ShopListingDef& def = *visit.listing(i);
    s.bits -= def.bitsPrice;
    for (const ShopItemCost& c : def.costs)
        if (c.itemId) s.bag.remove(c.itemId, c.qty);
    visit.sell(i);
    if (visit.sellsMods()) s.mods.grant(def.id, s.modCap);
    else s.bag.add(def.id, 1);
    return true;
}

}  // namespace mal
