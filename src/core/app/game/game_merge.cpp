#include "core/app/game.h"
#include "core/is_index.h"

#include "core/model/recipe_stock.h"

// game_merge.cpp. The Hacker-face MERGE HUB (MRG) slot: combines owned ingredient
// items into a rarer one. The HUB is a one-time Rig Shop purchase (kRigRowMergeHub,
// game_rig_shop.h) that flips the MRG carousel slot accessible
// (Game::hackerSlotAccessible, which drawHackerCarousel's accessible mask is built from).
//
// Its recipes cannot be bought. Each is won by a first solve on the DECRYPTOGRAM
// (game_cryptogram.cpp's prize ladder), and crafting also needs the ingredients in the bag.
// Which are won is the RigAccount's (recipeOwned); this file owns the craft mechanic over
// MergeRecipe (core/content/content_recipes.h). The screen is MergeScreen
// (game/merge_screen.h).

namespace mal {

bool Game::recipeOwned(int recipeIndex) const { return player_.op.rig.recipeOwned(recipeIndex); }

// Ownership asked the way anything OUTSIDE the engine has to ask it: by the dish. A caller
// that can see kMergeRecipes has the index; one that can only see item ids (the 'Pedia
// payload) has the output, which is the table's unique key.
bool Game::recipeKnown(const char* outputId) const {
    return recipeOwned(recipeIndexByOutput(outputId));
}

void Game::grantRecipe(int recipeIndex) {
    if (!player_.op.rig.grantRecipe(recipeIndex)) return;   // already known: nothing to write
    markSaveDirty();
    dirty_ = true;
}

// Is this recipe one the operator is ALLOWED to be handed right now? Not owned yet,
// somewhere to cook it, and (for a dish a storefront stocks) proof they have met the
// dish. The Decryptogram's prize ladder asks this and nothing else does, but it lives
// here beside the ownership bit rather than in the board's file, because what makes a
// recipe grantable is a fact about cooking.
bool Game::recipeGrantable(int recipeIndex) const {
    if (!isIndex(recipeIndex, kMergeRecipeCount)) return false;
    if (recipeOwned(recipeIndex)) return false;
    if (!rig().owned(kRigRowMergeHub)) return false;
    for (const char* need : kMergeRecipes[recipeIndex].requiresItems)
        if (need && !player_.op.shelves.itemCollected(need)) return false;
    return true;
}

bool Game::recipeCraftable(int recipeIndex) const {
    if (!isIndex(recipeIndex, kMergeRecipeCount)) return false;
    return recipeOwned(recipeIndex) &&
           recipeStock(player_.bag, kMergeRecipes[recipeIndex]).complete();
}

void Game::craftRecipe(int recipeIndex) {
    if (!recipeCraftable(recipeIndex)) return;
    const MergeRecipe& r = kMergeRecipes[recipeIndex];
    for (const RecipeInput& in : r.inputs)
        if (in.id) player_.bag.remove(in.id, in.qty);
    player_.bag.add(r.outputId, r.outputQty);
    sweepCollectedItems();   // a crafted dish counts as met right away, not next tick
    ++player_.op.tallies.mergesCooked;         // the lifetime stove tally
    log_.push(LogEventType::ItemUsed, r.logText);
    markSaveDirty();
    dirty_ = true;
}

}  // namespace mal
