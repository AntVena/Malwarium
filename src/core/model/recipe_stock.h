// recipe_stock.h: how much of a recipe a bag covers. The craft and every readout of it (the
// focused recipe's lines, a folded row's count, the B MERGE dim) ask here, so the screen
// cannot call a dish ready that the stove refuses.
#pragma once

#include "core/content/content_recipes.h"
#include "core/model/inventory.h"

namespace mal {

inline bool bagCovers(const Inventory& bag, const RecipeInput& in) {
    return bag.count(in.id) >= in.qty;
}

// Distinct ingredients, not units: a recipe asking for two of one thing needs one here.
struct RecipeStock {
    int covered = 0;
    int needed = 0;
    bool complete() const { return covered == needed; }
};

inline RecipeStock recipeStock(const Inventory& bag, const MergeRecipe& r) {
    RecipeStock s;
    for (const RecipeInput& in : r.inputs) {
        if (!in.id) continue;
        ++s.needed;
        if (bagCovers(bag, in)) ++s.covered;
    }
    return s;
}

}  // namespace mal
