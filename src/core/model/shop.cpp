#include "core/model/shop.h"

#include "core/content/registry.h"
#include "core/is_index.h"

namespace mal {

Shop::Shop(const AreaStorefrontDef& front) : front_(front) {
    stock_.reserve(static_cast<size_t>(front.listingCount));
    for (int i = 0; i < front.listingCount; ++i) stock_.push_back(front.listings[i].stock);
}

const ShopListingDef* Shop::listing(int i) const {
    return isIndex(i, front_.listingCount) ? &front_.listings[i] : nullptr;
}

int Shop::stock(int i) const { return listing(i) ? stock_[i] : 0; }

const char* Shop::name(int i, const ContentRegistry& reg) const {
    const ShopListingDef* l = listing(i);
    return l ? goodsName(l->id, reg) : "";
}

EffectText Shop::description(int i, const ContentRegistry& reg) const {
    const ShopListingDef* l = listing(i);
    return l ? goodsText(l->id, reg) : EffectText{};
}

int Shop::held(int i, const ShopperHoldings& who) const {
    const ShopListingDef* l = listing(i);
    return l ? goodsHeld(l->id, who) : 0;
}

int Shop::heldCap(int i, const ShopperHoldings& who) const {
    return listing(i) ? goodsCap(who) : 0;
}

ShopAnswer Shop::answer(int i, const ShopperHoldings& who) const {
    const ShopListingDef* l = listing(i);
    if (!l) return ShopAnswer::NoRow;
    if (stock_[i] <= 0) return ShopAnswer::SoldOut;
    // Storage before the wallet: it is the one refusal Bits cannot answer, so naming a
    // price here would send the player off to earn Bits that still would not buy this.
    const int cap = goodsCap(who);
    if (cap > 0 && goodsHeld(l->id, who) >= cap) return ShopAnswer::StorageFull;
    if (who.bits < l->bitsPrice) return ShopAnswer::NotEnoughBits;
    for (const ShopItemCost& c : l->costs)
        if (c.itemId && who.bag.count(c.itemId) < c.qty) return ShopAnswer::NotEnoughItems;
    return ShopAnswer::CanBuy;
}

bool Shop::buy(int i, const Shopper& who) {
    if (answer(i, who.holdings()) != ShopAnswer::CanBuy) return false;
    const ShopListingDef& def = *listing(i);
    who.bits -= def.bitsPrice;
    for (const ShopItemCost& c : def.costs)
        if (c.itemId) who.bag.remove(c.itemId, c.qty);
    --stock_[i];
    handOver(def.id, who);
    return true;
}

// --- ItemShop ----------------------------------------------------------------

const char* ItemShop::goodsName(const char* id, const ContentRegistry& reg) const {
    const ItemDef* d = reg.item(id);
    return d ? d->displayName : id;
}

EffectText ItemShop::goodsText(const char* id, const ContentRegistry& reg) const {
    const ItemDef* d = reg.item(id);
    return d ? effectText(*d) : EffectText{};
}

int ItemShop::goodsHeld(const char* id, const ShopperHoldings& who) const {
    return who.bag.count(id);
}

int ItemShop::goodsCap(const ShopperHoldings&) const { return 0; }

void ItemShop::handOver(const char* id, const Shopper& who) const { who.bag.add(id, 1); }

// --- ModShop -----------------------------------------------------------------

const char* ModShop::goodsName(const char* id, const ContentRegistry& reg) const {
    const ModDef* d = reg.mod(id);
    return d ? d->displayName : id;
}

EffectText ModShop::goodsText(const char* id, const ContentRegistry& reg) const {
    const ModDef* d = reg.mod(id);
    return d ? effectText(*d) : EffectText{};
}

int ModShop::goodsHeld(const char* id, const ShopperHoldings& who) const {
    return who.mods.countOf(id);
}

int ModShop::goodsCap(const ShopperHoldings& who) const { return who.modCap; }

void ModShop::handOver(const char* id, const Shopper& who) const {
    who.mods.grant(id, who.modCap);
}

}  // namespace mal
