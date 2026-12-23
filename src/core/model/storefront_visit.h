// storefront_visit.h: one visit to an area storefront, as a run.
//
// An area owns two counters (its item shop and its mod shop, AreaStorefrontDef), and a
// visit is one of them stocked afresh: every row's ShopListingDef::stock, spent down
// by what is bought and gone when the visit ends. The visit answers what is on the shelf;
// whether the player can pay, and the paying, are the till's (game_shop.cpp), which reads
// the wallet and the bag.
#pragma once

#include <cstdint>
#include <vector>

#include "core/content/areas/area_defs.h"
#include "core/content/effect_text.h"

namespace mal {

class ContentRegistry;

class StorefrontVisit {
public:
    // Which registry resolves a listing's id.
    enum class Goods : uint8_t { Items, Mods };

    StorefrontVisit(const AreaStorefrontDef& front, Goods goods);

    const char* storeName() const { return front_->name; }
    int listingCount() const { return front_->listingCount; }
    bool sellsMods() const { return goods_ == Goods::Mods; }
    // Row `i` as authored (its id, price and item costs), or null out of range.
    const ShopListingDef* listing(int i) const;

    // Both resolve through the visit's registry, and answer "" out of range.
    const char* name(int i, const ContentRegistry& reg) const;
    EffectText description(int i, const ContentRegistry& reg) const;

    int stock(int i) const;   // left this visit
    // One of row `i` off the shelf, once the till has taken payment.
    void sell(int i);

private:
    const AreaStorefrontDef* front_;
    Goods goods_;
    std::vector<int> stock_;   // by row
};

}  // namespace mal
