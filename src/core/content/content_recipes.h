// content_recipes.h: the MERGE HUB recipe table (rows in content_recipes.cpp). Adding a dish is a
// row. A recipe's OUTPUT is earned by being crafted, which the item earn-path test reads here.
#pragma once

#include <cstring>

#include "core/content/defs.h"
#include "core/content/recipe_wire.h"   // kMergeRecipeWireCap: the save bit a row claims

namespace mal {

inline constexpr int kMaxRecipeInputs = 4;

// Items a recipe must not be handed over before the operator has MET
// (MergeRecipe::requiresItems).
inline constexpr int kMaxRecipeRequiredItems = 2;

// One ingredient a recipe consumes. `id` nullptr = unused slot, so a two-ingredient
// recipe writes two and stops.
struct RecipeInput {
    const char* id = nullptr;
    int qty = 0;
};

struct MergeRecipe {
    const char* displayName;
    RecipeInput inputs[kMaxRecipeInputs];
    const char* outputId; int outputQty;
    // Stable save identity. The owned-recipe bitmask's bit index (SaveData::
    // recipesUnlocked). NEVER reused, never renumbered: rows may be reordered or
    // retired freely, but a retired recipe's number stays burned, exactly as a quote's
    // wire does. The gate asserts uniqueness and that every number is under
    // kMergeRecipeWireCap.
    int wire;
    const char* logText;       // Hacker-Log line written on a successful craft
    // Item ids the operator must have COLLECTED (ever held: OperatorShelves::itemCollected, not
    // current possession) before the prize ladder will hand this recipe over. A
    // nullptr slot ends the list; an all-null array (what most rows carry) = no gate.
    // For a dish sold somewhere: meet it first, then win the method for it.
    const char* requiresItems[kMaxRecipeRequiredItems] = {};
};
extern const MergeRecipe kMergeRecipes[];

extern const int kMergeRecipeCount;

// The recipe that MAKES `outputId`, or -1. How the Decryptogram's prize ladder names
// a recipe: by the dish you win the ability to cook, not by an index into this table.
// Outputs are unique across the table (the gate asserts it), so the dish IS the key.
inline int recipeIndexByOutput(const char* outputId) {
    if (!outputId) return -1;
    for (int i = 0; i < kMergeRecipeCount; ++i)
        if (std::strcmp(kMergeRecipes[i].outputId, outputId) == 0) return i;
    return -1;
}

// Does any recipe consume `itemId`? Read off the rows rather than a second,
// hand-authored "is this an ingredient" flag on the item itself: a food row
// already says everything a recipe needs to know about it by appearing in one
// (or more) `inputs[]` list, and a dish that is ALSO an input further down the
// chain (Hashed Browns, folded into Salted&Hashed Browns) is correctly both. The ITEMS
// list asks this of every food row on every build, so the input ids are collected
// once, sorted, and binary-searched.
bool itemIsRecipeIngredient(const char* itemId);

// A MEAL is a food that is not an ingredient: a cooked dish, as the FOOD tab lists it. An
// ingredient feeds a token amount, so a bag of them is, for keeping a pet fed, an empty one.
bool itemIsMeal(const ItemDef& d);

}  // namespace mal
