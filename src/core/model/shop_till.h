// shop_till.h: the storefront's till. Whether a row can be bought and why not, and the
// purchase itself, over the visit (storefront_visit.h) and what the shopper holds.
#pragma once

#include <cstdint>

#include "core/model/inventory.h"
#include "core/model/loadout.h"
#include "core/model/storefront_visit.h"

namespace mal {

// The till's answer for one row. The shop screen puts it into words.
enum class TillAnswer : uint8_t {
    NoRow,
    CanBuy,
    SoldOut,
    StorageFull,
    NotEnoughBits,
    NotEnoughItems,
};

// What the shopper brings: both shelves a purchase can land on, and what pays for it.
struct Shopper {
    int& bits;
    Inventory& bag;
    ModPool& mods;
    int modCap;   // copies of one mod the pool may hold (MOD STORAGE)
};

// The till's reads. `visit` may be null (no shop open), which answers like a missing row.
class ShopTill {
public:
    ShopTill(const StorefrontVisit* visit, int bits, const Inventory& bag, const ModPool& mods,
             int modCap)
        : visit_(visit), bits_(bits), bag_(bag), mods_(mods), modCap_(modCap) {}

    // How many of row `i`'s goods the shopper has: a mod's un-equipped spares, which are
    // what the cap bounds, or an item's stack.
    int held(int i) const;
    // The ceiling on that count, or 0 for none: an item stack has no cap.
    int heldCap(int i) const;
    TillAnswer answer(int i) const;

private:
    const ShopListingDef* listing(int i) const { return visit_ ? visit_->listing(i) : nullptr; }

    const StorefrontVisit* visit_;
    int bits_;
    const Inventory& bag_;
    const ModPool& mods_;
    int modCap_;
};

// Buy one of row `i`: take the Bits and the item costs, draw down the shelf, hand over the
// goods. False, and nothing changes hands, unless the till answers CanBuy.
bool buyListing(StorefrontVisit& visit, int i, const Shopper& shopper);

}  // namespace mal
