// collect_screen.h (STAT's two COLLECTION pages): what this pet has tasted and what it has learned,
// and what is left of each. Per PET: the device's own tallies are on the Hacker PROFILE.
//
//   FOODS   a grid of every dish, in rarity sections, the untasted ones dimmed.
//   MOVES   every move this pet could ever learn (moveAllowedForLine), as prose rows
//           (prose_page.h).
#pragma once

#include <vector>

#include "core/content/defs.h"
#include "core/ui/prose_page.h"

namespace mal {

class Framebuffer;
class ContentRegistry;
class MoveLoadout;

// What the 20px icon tier fits between the device's usual margins.
inline constexpr int kFoodCols = 8;

// A rarity heading, or up to kFoodCols dishes. A row, since that is what the page scrolls by.
struct FoodRow {
    const char* section = nullptr;   // non-null = a heading row, and `cells` is empty
    int have = 0;                    // heading rows: tasted / total in that group
    int total = 0;
    const ItemDef* cells[kFoodCols] = {};
    bool eaten[kFoodCols] = {};
    bool favourite[kFoodCols] = {};  // the pet's found favourite dish, drawn bracketed
    int count = 0;                   // cells used in this row
};

// Every dish, one rarity group at a time: rarity says whether a gap is a shopping trip or a
// campaign. `eatenSet` is Pet::foodsEaten. `favourite` is Pet::foundFavouriteFood, null until it is
// FOUND, so the page never gives the secret away.
std::vector<FoodRow> buildFoodRows(const ContentRegistry& reg,
                                   const std::vector<const ItemDef*>& eatenSet,
                                   const ItemDef* favourite = nullptr);

// Its own line's section, then the generic pool. A known one is tagged KNOWN, and one gated to a
// later stage is listed with that stage as its tag.
std::vector<ProseRow> buildMoveDexRows(const ContentRegistry& reg,
                                       const MoveLoadout& moves, const char* petLine,
                                       Stage stage);

} // namespace mal
