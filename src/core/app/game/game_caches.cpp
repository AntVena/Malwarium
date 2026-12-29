#include "core/app/game.h"

#include <cstdio>

#include "core/app/loot.h"

namespace mal {

CacheReveal Game::payCache(const ItemDef& d) {
    // Everything a cache pays is on its own row (ItemDef::cache):
    // purse, draw count, pool, and whether it also rolls a mod. One uniform payout, so
    // adding a container is a row rather than a branch here.
    const CacheDef& c = d.cache;
    CacheReveal r;
    r.cache = &d;                          // in the static registry: a stable pointer
    r.bits = rig().applyCacheBitsBonus(c.bits);   // Enhanced DataMining
    player_.op.bits += r.bits;
    for (int i = 0; i < c.draws; ++i) {
        if (!chance(c.drawChancePct)) continue;
        if (const ItemDef* got = takeDrawn(c.pool, c.poolSize)) r.items[r.itemCount++] = got;
    }
    // A rich cache may hold a MOD too, weighted by rarity over all of them: a deep one waits on its
    // equip level. The yield page shows the items and Bits, and the mod lands in MODS.
    if (chance(c.modChancePct)) grantMod(drawAnyMod(registry_, rng_));
    return r;
}

void Game::openSealedCache(const ItemDef& d) {
    // opening a container consumes it and draws its reward.
    // the yield (Bits + item names) is stashed and surfaced on Nav::CacheYield.
    player_.bag.remove(d.id, 1);
    char opened[36];
    std::snprintf(opened, sizeof(opened), "OPENED %s", d.displayName);
    log_.push(LogEventType::ItemUsed, opened);

    vault_.showReveal(payCache(d));

    markSaveDirty();
    show(Nav::CacheYield);   // show what came out
}

void Game::openWholeStack(const ItemDef& cache) {
    // The one stack, never everything of its rarity: a Commendation Cache and a found Epic one
    // share a rarity and pay out of different pools, and a hold must not spend a prize with the
    // loot.
    BulkReveal r;
    r.cache = &cache;

    for (int left = player_.bag.count(cache.id); left > 0; --left) {
        player_.bag.remove(cache.id, 1);
        r.add(payCache(cache));
    }

    char opened[40];
    std::snprintf(opened, sizeof(opened), "BULK OPENED %d %s", r.cachesOpened,
                  rarityName(cache.rarity));
    log_.push(LogEventType::ItemUsed, opened);
    vault_.showBulkReveal(std::move(r));
    markSaveDirty();
    show(Nav::BulkYield);
}

}  // namespace mal
