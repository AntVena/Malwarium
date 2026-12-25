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
    r.bits = applyCacheBitsBonus(c.bits);   // Enhanced DataMining
    player_.op.bits += r.bits;
    for (int i = 0; i < c.draws; ++i) {
        if (rollD100() >= c.drawChancePct) continue;
        if (const ItemDef* got = takeDrawn(c.pool, c.poolSize)) r.items[r.itemCount++] = got;
    }
    // A rich cache is also a second, non-boss MOD source: rolled globally rarity-weighted
    // (even a tier-4 mod can surface; its equip-level gate holds it until the pet
    // is deep enough). Granted + logged here: the yield reveal shows the items/Bits, the
    // mod lands in MODS.
    if (rollD100() < c.modChancePct) grantMod(drawAnyMod(registry_, rng_));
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
    // The one stack, never everything of its rarity: two containers may share a rarity
    // while paying out of completely different pools (an earned Commendation Cache and a
    // found Epic one), and a hold should never quietly spend a prize alongside ordinary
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
