// game_loadout.cpp (LOADOUT): what the LOADOUT screen does to the pet's mods and moves, and
// the way back to its hub (part of the Game unit split, core/app/game.h). Whether a mod can
// go in a slot is ModFit's (core/model/mod_fit.h).
#include "core/app/game.h"

#include "core/model/mod_fit.h"

namespace mal {

void Game::leaveLoadoutTab() {
    // Re-parks the cursor too: the caller (finishCombat, off PRACTISE) gets here from a
    // full-screen activity rather than from inside the hub.
    loadout_.showHub();
    cursor_ = carouselSlotOf(SubmenuId::Mods);
    nav_ = Nav::Submenu;
}

bool Game::modEquippable(int slot, const char* id) const {
    const ModDef* md = registry_.mod(id);
    const char* line = pet_.creature ? pet_.creature->line : nullptr;
    return md && !modFit(*md, pet_.level, line, pet_.mods, slot).locked();
}

void Game::installMod(int slot, const char* id) {
    if (!modEquippable(slot, id)) return;
    pet_.mods.install(slot, id, op_.modPool);
    markSaveDirty();
}

void Game::equipMove(int slot, const char* id) {
    pet_.moves.equip(slot, id);
    markSaveDirty();
}

void Game::unequipMove(int slot) {
    pet_.moves.unequip(slot);
    markSaveDirty();
}

}  // namespace mal
