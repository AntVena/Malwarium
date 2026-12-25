// cache_yield_screen.h: what came out of the sealed caches a VAULT just opened, one at a time or
// a whole stack.
#pragma once

#include "core/content/defs.h"

namespace mal {

class Framebuffer;
struct SpriteData;

// One item a cache produced, with its icon for the row.
struct YieldItem {
    const ItemDef* def = nullptr;
    const SpriteData* icon = nullptr;
};

// Cache-yield reveal: what a just-opened Sealed Cache produced. `cache` names the
// container (+ its rarity, for the tag colour); `bits` is the Bits paid; `items` are the
// 0-2 items drawn. All dual-coded (names + counts + rarity word), so it reads in
// grayscale.
void drawCacheYield(Framebuffer& fb, const ItemDef& cache, int bits, const YieldItem* items,
                    int count);

// Bulk cache-open aggregate tally row (e): one distinct item id + how many
// were drawn across every cache opened in a single bulk action.
struct BulkYieldRow {
    const ItemDef* def;
    const SpriteData* icon;
    int count;
};

// Bulk cache-open reveal (e, the Hacker VAULT hold-B "open all"): `cache` names the
// kind of cache the stack held (its rarity tag colours the header). Dual-coded,
// grayscale-safe.
struct BulkYieldView {
    int cachesOpened = 0;            // the totals...
    int bits = 0;
    const BulkYieldRow* rows = nullptr;   // ...and the aggregated per-item tally
    int count = 0;
    // Windowed exactly like drawItemsList/drawMovePicker (scrollbar past the window) so
    // an arbitrarily long tally never overruns the screen.
    int cursor = 0;
    int beat = 0;                    // scrolls the focused row's name beside its count
};
void drawBulkYield(Framebuffer& fb, const ItemDef& cache, const BulkYieldView& v);

} // namespace mal
