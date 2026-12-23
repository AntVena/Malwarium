// shop.h: a shop open to the player, as a run.
//
// An area owns two storefronts (AreaStorefrontDef), and which kind each is decides what a
// row's id names, what the player already holds of it and where a purchase lands. A kind is
// a type here: ItemShop and ModShop are Shops. What every shop does alike (the stock, the
// price, the order a buy is refused in) is Shop's.
//
// A Shop lasts one visit: every row is stocked afresh from ShopListingDef::stock, spent
// down by what is bought, and gone when the player leaves.
#pragma once

#include <cstdint>
#include <vector>

#include "core/content/areas/area_defs.h"
#include "core/content/effect_text.h"
#include "core/model/inventory.h"
#include "core/model/loadout.h"

namespace mal {

class ContentRegistry;

// The shop's answer for one row. The shop screen puts it into words.
enum class ShopAnswer : uint8_t {
    NoRow,
    CanBuy,
    SoldOut,
    StorageFull,
    NotEnoughBits,
    NotEnoughItems,
};

// What the player has when a shop asks: what pays, and both places a purchase can land.
struct ShopperHoldings {
    int bits;
    const Inventory& bag;
    const ModPool& mods;
    int modCap;   // copies of one mod the pool may hold (MOD STORAGE)
};

// The same, for a purchase to change.
struct Shopper {
    int& bits;
    Inventory& bag;
    ModPool& mods;
    int modCap;

    ShopperHoldings holdings() const { return {bits, bag, mods, modCap}; }
};

class Shop {
public:
    explicit Shop(const AreaStorefrontDef& front);
    virtual ~Shop() = default;

    const char* storeName() const { return front_.name; }
    int listingCount() const { return front_.listingCount; }
    // Row `i` as authored (its id, price and item costs), or null out of range. Every read
    // below answers an out-of-range row with "", 0 or NoRow.
    const ShopListingDef* listing(int i) const;
    int stock(int i) const;   // left this visit

    const char* name(int i, const ContentRegistry& reg) const;
    EffectText description(int i, const ContentRegistry& reg) const;
    // How many of row `i`'s goods the player has, and the ceiling on that (0 = none).
    int held(int i, const ShopperHoldings& who) const;
    int heldCap(int i, const ShopperHoldings& who) const;

    ShopAnswer answer(int i, const ShopperHoldings& who) const;
    // Buy one of row `i`: take the payment, draw down the shelf, hand over the goods.
    // False, and nothing changes hands, unless answer() is CanBuy.
    bool buy(int i, const Shopper& who);

private:
    // What a kind of shop answers about the goods an id names.
    virtual const char* goodsName(const char* id, const ContentRegistry& reg) const = 0;
    virtual EffectText goodsText(const char* id, const ContentRegistry& reg) const = 0;
    virtual int goodsHeld(const char* id, const ShopperHoldings& who) const = 0;
    virtual int goodsCap(const ShopperHoldings& who) const = 0;
    virtual void handOver(const char* id, const Shopper& who) const = 0;

    const AreaStorefrontDef& front_;
    std::vector<int> stock_;   // by row
};

// Sells ItemDefs into the bag, which has no ceiling.
class ItemShop final : public Shop {
public:
    using Shop::Shop;

private:
    const char* goodsName(const char* id, const ContentRegistry& reg) const override;
    EffectText goodsText(const char* id, const ContentRegistry& reg) const override;
    int goodsHeld(const char* id, const ShopperHoldings& who) const override;
    int goodsCap(const ShopperHoldings& who) const override;
    void handOver(const char* id, const Shopper& who) const override;
};

// Sells ModDefs into the spare pool, up to MOD STORAGE. An installed mod has left the pool,
// so it counts toward neither what is held nor the cap.
class ModShop final : public Shop {
public:
    using Shop::Shop;

private:
    const char* goodsName(const char* id, const ContentRegistry& reg) const override;
    EffectText goodsText(const char* id, const ContentRegistry& reg) const override;
    int goodsHeld(const char* id, const ShopperHoldings& who) const override;
    int goodsCap(const ShopperHoldings& who) const override;
    void handOver(const char* id, const Shopper& who) const override;
};

}  // namespace mal
