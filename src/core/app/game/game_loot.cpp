// game_loot.cpp: taking what a draw (core/app/loot.h) handed over: into the bag or the mod
// pool, onto the collected shelf, and into the log. Who earns a draw and when belongs to the
// callers: the walk (game_explore.cpp), a won fight (game_fight_rewards.cpp), a boss
// (game_bosses.cpp) and an opened cache (game_caches.cpp).
#include "core/app/game.h"

#include <cstdio>

#include "tunables.h"
#include "core/app/loot.h"
#include "core/content/items/pools.h"

namespace mal {

const ItemDef* Game::takeDrawn(const LootEntry* pool, int poolSize) {
    const ItemDef* d = drawLoot(pool, poolSize, player_.op.shelves, registry_, rng_);
    if (d) takeFound(*d);
    return d;
}

void Game::takeFound(const ItemDef& d) {
    player_.bag.add(d.id, 1);
    player_.op.shelves.collect(d);   // at once: the next draw of the same haul asks
    if (d.use == ItemDef::Use::OpenContainer) ++away_.caches;
    char buf[32];
    std::snprintf(buf, sizeof(buf), "FOUND %s", d.displayName);
    log_.push(LogEventType::ItemGained, buf);
    markSaveDirty();
}

void Game::takeFoundCache(const char* cacheId) {
    if (const ItemDef* d = registry_.item(cacheId)) takeFound(*d);
}

void Game::grantLootReward() {
    const int bits = rig().applyCacheBitsBonus(kLootBitsReward);   // Enhanced DataMining
    player_.op.bits += bits;
    if (chance(kLootItemChancePct)) {
        takeDrawn(kLootPool, kLootPoolCount);
        walk_.say("+%d BITS + ITEM", bits);
    } else {
        log_.push(LogEventType::ItemGained, "+BITS FROM CACHE");
        walk_.say("+%d BITS", bits);
    }
    markSaveDirty();
}

bool Game::grantAreaMod(int area) { return grantMod(drawAreaMod(area, registry_, rng_)); }

bool Game::grantMod(const char* id) {
    const ModDef* m = id ? registry_.mod(id) : nullptr;
    if (!m) return false;
    char buf[kSaveTextCap];
    // A pool already holding RigAccount::modStorageCap() of this mod takes no more. The drop is
    // reported, because a milestone reward that vanishes silently looks like a bug. The
    // line names the Rig Shop row that would have kept it.
    if (!player_.op.modPool.grant(id, rig().modStorageCap())) {
        std::snprintf(buf, sizeof(buf), "%s: NO ROOM", m->displayName);
        log_.push(LogEventType::ItemGained, buf);
        return false;
    }
    std::snprintf(buf, sizeof(buf), "MOD %s L%d", m->displayName, modEquipLevel(*m));
    log_.push(LogEventType::ItemGained, buf);
    markSaveDirty();
    return true;
}

}  // namespace mal
