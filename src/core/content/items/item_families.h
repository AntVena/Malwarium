// item_families.h: the item table, one entry per item FAMILY. The ONE place the families and their
// order are declared: adding one is its header and a line here (ITEM_CONTENT_STANDARD.md).
//
// Order is presentation only, the COLLECT shelf's and the 'Pedia's. The registry and the save
// address items by id.
#pragma once

#include "core/content/defs.h"
#include "core/content/items/dishes.h"
#include "core/content/items/kit.h"
#include "core/content/items/pantry.h"
#include "core/content/items/rare_kit.h"

namespace mal {

inline constexpr ItemFamily kItemFamilies[] = {
    {"kit", item_table::kKitItems, item_table::kKitItemsCount},
    {"pantry", item_table::kPantryItems, item_table::kPantryItemsCount},
    {"dishes", item_table::kDishItems, item_table::kDishItemsCount},
    {"rare_kit", item_table::kRareKitItems, item_table::kRareKitItemsCount},
};
inline constexpr int kItemFamilyCount = sizeof(kItemFamilies) / sizeof(kItemFamilies[0]);

// Every item in the build, across all families. Derived, never authored.
inline constexpr int totalItemCount() {
    int n = 0;
    for (const ItemFamily& f : kItemFamilies) n += f.count;
    return n;
}
inline constexpr int kItemCount = totalItemCount();

// Calls `fn(const ItemDef&)` on every row, family by family. For readers that need the
// table without a registry (a pure count over content, the dump tools).
template <class Fn>
void forEachItem(Fn&& fn) {
    for (const ItemFamily& f : kItemFamilies)
        for (int i = 0; i < f.count; ++i) fn(f.rows[i]);
}

}  // namespace mal
