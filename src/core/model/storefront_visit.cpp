#include "core/model/storefront_visit.h"

#include "core/content/registry.h"

namespace mal {

StorefrontVisit::StorefrontVisit(const AreaStorefrontDef& front, Goods goods)
    : front_(&front), goods_(goods) {
    stock_.reserve(static_cast<size_t>(front.listingCount));
    for (int i = 0; i < front.listingCount; ++i) stock_.push_back(front.listings[i].stock);
}

const ShopListingDef* StorefrontVisit::listing(int i) const {
    return i >= 0 && i < front_->listingCount ? &front_->listings[i] : nullptr;
}

const char* StorefrontVisit::name(int i, const ContentRegistry& reg) const {
    const ShopListingDef* l = listing(i);
    if (!l) return "";
    if (sellsMods()) {
        const ModDef* m = reg.mod(l->id);
        return m ? m->displayName : l->id;
    }
    const ItemDef* it = reg.item(l->id);
    return it ? it->displayName : l->id;
}

EffectText StorefrontVisit::description(int i, const ContentRegistry& reg) const {
    const ShopListingDef* l = listing(i);
    if (!l) return {};
    if (sellsMods()) {
        const ModDef* m = reg.mod(l->id);
        return m ? effectText(*m) : EffectText{};
    }
    const ItemDef* it = reg.item(l->id);
    return it ? effectText(*it) : EffectText{};
}

int StorefrontVisit::stock(int i) const { return listing(i) ? stock_[i] : 0; }

void StorefrontVisit::sell(int i) {
    if (listing(i)) --stock_[i];
}

}  // namespace mal
