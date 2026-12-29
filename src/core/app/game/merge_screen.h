// merge_screen.h: the Hacker face's MERGE HUB slot, as a feature that owns its own state.
//
// The recipe list, folded to titles with the focused recipe unfolding its ingredients.
// The screen holds its cursor; which recipes are owned and whether one can be cooked are
// the game's (game_merge.cpp), reached through MergeHost.
#pragma once

#include "core/app/game/screen_host.h"
#include "core/device/platform.h"

namespace mal {

class Framebuffer;

// What MERGE needs from the game. Game implements it; a test can too.
class MergeHost : public virtual ScreenHost {
public:
    virtual bool recipeCraftable(int recipeIndex) const = 0;  // owned, ingredients in the bag

    virtual void craftRecipe(int recipeIndex) = 0;

protected:
    ~MergeHost() = default;
};

// Four rows is the panel's worst case: three folded, and the focused one unfolding kMaxRecipeInputs
// ingredient lines above the footer rule.
constexpr int kMergeVisibleRows = 4;

class MergeScreen {
public:
    void enter() { row_ = 0; }
    void onButton(MergeHost& host, const ButtonEvent& ev);
    void stepList(const MergeHost&, int dir);
    void draw(Framebuffer& fb, const MergeHost& host) const;

private:
    int row_ = 0;   // a kMergeRecipes row
};

}  // namespace mal
