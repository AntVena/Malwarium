// loot.h: the weighted draws. What comes out of an item pool, an area's mods or every mod
// there is. A draw decides and nothing more: what it does to the bag, the mod pool and the
// log is Game's (game_loot.cpp), and who earns one and when is the caller's.
#pragma once

#include <cstdint>

#include "core/content/registry.h"

namespace mal {

struct OperatorShelves;

// One item out of `pool`, or nullptr when nothing in it weighs anything. A row draws at its
// own LootEntry::weight, else at the item's itemDropWeight. A palette chip already collected
// is out of every pool, so what `shelves` holds has to be up to date between two draws.
const ItemDef* drawLoot(const LootEntry* pool, int poolSize, const OperatorShelves& shelves,
                        const ContentRegistry& reg, uint32_t& rng);

// One mod id, the rarer the scarcer, or nullptr: out of an area's pool (a ladder area or an
// endless zone's sector), out of the arena's, or out of every mod but the arena's.
const char* drawAreaMod(int area, const ContentRegistry& reg, uint32_t& rng);
const char* drawArenaMod(const ContentRegistry& reg, uint32_t& rng);
const char* drawAnyMod(const ContentRegistry& reg, uint32_t& rng);

}  // namespace mal
