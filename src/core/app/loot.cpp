#include "core/app/loot.h"

#include <vector>

#include "core/is_index.h"
#include "tunables.h"
#include "core/app/operator.h"
#include "core/content/areas/area_defs.h"
#include "core/content/content_themes.h"
#include "core/content/content_tournament.h"
#include "core/model/weighted_pick.h"

namespace mal {

namespace {

// A pool naming a mod that isn't there never draws it.
int modWeight(const ModDef* m) {
    return m ? kModRarityWeight[static_cast<int>(m->rarity)] : 0;
}

struct AreaMods {
    const char* const* ids;
    int count;
};

// Bounds-checked rather than leaning on area()'s clamp-to-0, which would hand back area
// 0's pool for a sector that names nothing.
AreaMods modsOf(int areaIdx) {
    if (const EndlessZoneDef* z = endlessZone(areaIdx)) return {z->modPoolIds, z->modPoolCount};
    if (!isIndex(areaIdx, kAreaCount)) return {nullptr, 0};
    const AreaDef& a = area(areaIdx);
    return {a.modPoolIds, a.modPoolCount};
}

}  // namespace

const ItemDef* drawLoot(const LootEntry* pool, int poolSize, const OperatorShelves& shelves,
                        const ContentRegistry& reg, uint32_t& rng) {
    const int hit = weightedPick(rng, poolSize, [&](int i) {
        const LootEntry& e = pool[i];
        // A chip is a colour set for good, so a second is worth nothing (content_themes.h).
        if (themeForChip(e.id) && shelves.itemCollected(e.id)) return 0;
        if (e.weight > 0) return e.weight;
        const ItemDef* d = reg.item(e.id);
        return d ? itemDropWeight(*d) : 0;
    });
    return hit < 0 ? nullptr : reg.item(pool[hit].id);
}

namespace {
const char* drawFrom(const AreaMods& mods, const ContentRegistry& reg, uint32_t& rng) {
    const int hit =
        weightedPick(rng, mods.count, [&](int i) { return modWeight(reg.mod(mods.ids[i])); });
    return hit < 0 ? nullptr : mods.ids[hit];
}
}  // namespace

const char* drawAreaMod(int area, const ContentRegistry& reg, uint32_t& rng) {
    return drawFrom(modsOf(area), reg, rng);
}

const char* drawArenaMod(const ContentRegistry& reg, uint32_t& rng) {
    return drawFrom({kTourneyModPool, kTourneyModCount}, reg, rng);
}

const char* drawAnyMod(const ContentRegistry& reg, uint32_t& rng) {
    const std::vector<const ModDef*> all = reg.allMods();
    const int hit = weightedPick(rng, static_cast<int>(all.size()),
                                 [&all](int i) {
                                     return arenaOnlyMod(all[i]->id) ? 0 : modWeight(all[i]);
                                 });
    return hit < 0 ? nullptr : all[hit]->id;
}

}  // namespace mal
