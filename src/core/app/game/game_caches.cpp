#include "core/app/game.h"

#include <cstdio>
#include <cstring>


namespace mal {

void Game::grantCacheReward(const ItemDef& d, int& bitsOut, const ItemDef** itemsOut,
                            int& itemCountOut, int maxItems) {
    // Everything a cache pays is on its own row (ItemDef::cache):
    // purse, draw count, pool, and whether it also rolls a mod. One uniform payout, so
    // adding a container is a row rather than a branch here.
    const CacheDef& c = d.cache;
    bitsOut = applyCacheBitsBonus(c.bits);   // Enhanced DataMining
    op_.bits += bitsOut;
    itemCountOut = 0;
    for (int i = 0; i < c.draws; ++i) {
        if (c.drawChancePct < 100) {
            if (rollD100() >= c.drawChancePct) continue;
        }
        const ItemDef* got = drawCacheItem(c.pool, c.poolSize);
        if (got && itemCountOut < maxItems) itemsOut[itemCountOut++] = got;
    }
    // A rich cache is also a second, non-boss MOD source: rolled globally rarity-weighted
    // (even a tier-4 mod can surface; its rolled equip-level gate holds it until the pet
    // is deep enough). Granted + logged here: the yield reveal shows the items/Bits, the
    // mod lands in MODS.
    if (c.modChancePct > 0) {
        if (rollD100() < c.modChancePct)
            if (const char* id = rollAnyModId())
                grantMod(id);
    }
}

void Game::openSealedCache(const ItemDef& d) {
    // opening a container consumes it and draws its reward.
    // the yield (Bits + item names) is stashed and surfaced on Nav::CacheYield.
    inventory_.remove(d.id, 1);
    char opened[36];
    std::snprintf(opened, sizeof(opened), "OPENED %s", d.displayName);
    log_.push(LogEventType::ItemUsed, opened);

    CacheReveal r;
    r.cache = &d;            // ItemDef lives in the static registry: stable pointer
    grantCacheReward(d, r.bits, r.items, r.itemCount, 2);
    vault_.showReveal(r);

    markSaveDirty();
    nav_ = Nav::CacheYield;   // show what came out
}

void Game::openAllCachesOfRarity(const ItemDef& focused) {
    // Bulk-open every copy of the FOCUSED cache in one action. Grouping is by the cache
    // itself, not by rarity: two containers may share a rarity while paying out of
    // completely different pools (an earned Commendation Cache and a found Epic one), and
    // "open all of these" should never quietly spend a prize alongside ordinary loot.
    struct Target { const ItemDef* def; int qty; };
    std::vector<Target> targets;
    for (const auto& s : inventory_.stacks()) {
        if (s.qty <= 0) continue;
        const ItemDef* d = registry_.item(s.id);
        if (!d || d->use != ItemDef::Use::OpenContainer) continue;
        if (std::strcmp(d->id, focused.id) == 0) targets.push_back({d, s.qty});
    }

    BulkReveal r;
    r.cache = &focused;

    for (const Target& t : targets) {
        for (int i = 0; i < t.qty; ++i) {
            inventory_.remove(t.def->id, 1);
            ++r.cachesOpened;
            int oneBits = 0;
            const ItemDef* oneItems[2] = {nullptr, nullptr};
            int oneCount = 0;
            grantCacheReward(*t.def, oneBits, oneItems, oneCount, 2);
            r.bits += oneBits;
            for (int k = 0; k < oneCount; ++k) {
                if (!oneItems[k]) continue;
                bool merged = false;
                for (BulkReveal::Tally& tally : r.tally)
                    if (tally.def == oneItems[k]) { ++tally.count; merged = true; break; }
                if (!merged) r.tally.push_back({oneItems[k], 1});
            }
        }
    }

    char opened[40];
    std::snprintf(opened, sizeof(opened), "BULK OPENED %d %s", r.cachesOpened,
                  rarityName(focused.rarity));
    log_.push(LogEventType::ItemUsed, opened);
    vault_.showBulkReveal(std::move(r));
    markSaveDirty();
    nav_ = Nav::BulkYield;
}

}  // namespace mal
