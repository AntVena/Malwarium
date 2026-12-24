// game_loot.cpp: what the game hands out at random. The weighted draws over an item pool, an
// area's mods and every mod, and what a draw does to the inventory, the mod pool and the
// log. Who earns a draw and when belongs to the callers: the walk (game_explore.cpp), a
// won fight (game_fight_rewards.cpp), a boss (game_bosses.cpp) and an opened cache
// (game_caches.cpp).
#include "core/app/game.h"

#include <cstdio>

#include "tunables.h"
#include "core/content/areas/area_defs.h"
#include "core/content/content_themes.h"
#include "core/content/items/pools.h"
#include "core/model/weighted_pick.h"

namespace mal {

namespace {

// Each explore area, and each endless zone, has its own mod pool; a milestone drop rolls
// one id from it. The mod ids' powerTier (defs.h) mirrors the area tier: a calibration
// test asserts nothing early out-powers a late mod.
struct AreaModTable { const char* const* ids; int count; };

// Bounds-checked rather than leaning on area()'s clamp-to-0, which would hand back area
// 0's pool for a sector that names nothing.
AreaModTable areaModTable(int areaIdx) {
    if (const EndlessZoneDef* z = endlessZone(areaIdx)) return {z->modPoolIds, z->modPoolCount};
    if (areaIdx < 0 || areaIdx >= kAreaCount) return {nullptr, 0};
    const AreaDef& a = area(areaIdx);
    return {a.modPoolIds, a.modPoolCount};
}

// Rarer is scarcer. A pool naming a mod that isn't there never draws it.
int modRarityWeight(const ModDef* m) {
    if (!m) return 0;
    const int r = static_cast<int>(m->rarity);
    return (r >= 0 && r < 4) ? kModRarityWeight[r] : 0;
}

}  // namespace

const ItemDef* Game::rollLootEntry(const LootEntry* pool, int poolSize) {
    // The one weighted walk over a loot pool, shared by every container's payout and
    // by the walk's own loot-cache event. Each row draws at its LootEntry::weight if it
    // names one, else at the item's own itemDropWeight() (which falls back to rarity),
    // so a pool stays a bare id list until an entry genuinely needs to differ. Advances
    // the shared LCG, so a draw stays deterministic under a fixed seed.
    if (!pool || poolSize <= 0) return nullptr;
    auto weightOf = [this](const LootEntry& e) {
        // A PALETTE CHIP is a permanent unlock rather than a stack, so a second copy is
        // worth nothing at all: once its set is in, the chip leaves the pool instead of
        // costing a draw that could have been a prize (content_themes.h).
        if (const ThemeDef* t = themeForChip(e.id))
            if (t->earnedById && player_.op.shelves.itemCollected(t->earnedById)) return 0;
        if (e.weight > 0) return e.weight;
        const ItemDef* d = registry_.item(e.id);
        return d ? itemDropWeight(*d) : 0;
    };
    const int hit =
        weightedPick(rng_, poolSize, [&](int i) { return weightOf(pool[i]); });
    return hit < 0 ? nullptr : registry_.item(pool[hit].id);
}

const ItemDef* Game::drawCacheItem(const LootEntry* pool, int poolSize) {
    const ItemDef* d = rollLootEntry(pool, poolSize);
    if (!d) return nullptr;
    takeFound(*d);
    return d;
}

void Game::takeFound(const ItemDef& d) {
    player_.bag.add(d.id, 1);
    char buf[32];
    std::snprintf(buf, sizeof(buf), "FOUND %s", d.displayName);
    log_.push(LogEventType::ItemGained, buf);
}

void Game::takeFoundCache(const char* cacheId) {
    if (const ItemDef* d = registry_.item(cacheId)) takeFound(*d);
}

void Game::grantLootReward(char* outFlavor, size_t outFlavorSize) {
    // The shared reward-pool draw: flat Bits + a chance of one item.
    // Full drop tables are a later content pass; this seeds the mechanic.
    // Reused by the loot-cache event and the Wi-Fi sleeping-guardian/open-cache
    // sub-outcomes ("no new ones," same pool, same log path).
    const int bits = applyCacheBitsBonus(kLootBitsReward);   // Enhanced DataMining
    player_.op.bits += bits;
    const bool dropItem = rollD100() < kLootItemChancePct;
    if (dropItem) {
        // Weighted through the same draw a container uses (Game::drawCacheItem), so a
        // staple that is common in the caches is common on the walk too.
        drawCacheItem(kLootPool, kLootPoolCount);
        std::snprintf(outFlavor, outFlavorSize, "+%d BITS + ITEM", bits);
    } else {
        log_.push(LogEventType::ItemGained, "+BITS FROM CACHE");
        std::snprintf(outFlavor, outFlavorSize, "+%d BITS", bits);
    }
    markSaveDirty();
}

const char* Game::rollAreaModId(int area) {
    const AreaModTable t = areaModTable(area);
    const int hit = weightedPick(
        rng_, t.count, [&](int i) { return modRarityWeight(registry_.mod(t.ids[i])); });
    return hit < 0 ? nullptr : t.ids[hit];
}

const char* Game::rollAnyModId() {
    // Every mod there is, so a rich cache can surface even a tier-4 one, gated only by its
    // equip level.
    const std::vector<const ModDef*> all = registry_.allMods();
    const int hit = weightedPick(rng_, static_cast<int>(all.size()),
                                 [&all](int i) { return modRarityWeight(all[i]); });
    return hit < 0 ? nullptr : all[hit]->id;
}

void Game::grantMod(const char* id) {
    if (!id) return;
    const ModDef* m = registry_.mod(id);
    if (!m) return;
    char buf[kSaveTextCap];
    // A pool already holding modStorageCap() of this mod takes no more. The drop is
    // reported, because a milestone reward that vanishes silently looks like a bug. The
    // line names the Rig Shop row that would have kept it.
    if (!player_.op.modPool.grant(id, modStorageCap())) {
        std::snprintf(buf, sizeof(buf), "%s: NO ROOM", m->displayName);
        log_.push(LogEventType::ItemGained, buf);
        return;
    }
    std::snprintf(buf, sizeof(buf), "MOD %s L%d", m->displayName, modEquipLevel(*m));
    log_.push(LogEventType::ItemGained, buf);
    markSaveDirty();
}

}  // namespace mal
