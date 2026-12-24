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
    show(Nav::Submenu);
}

bool Game::modEquippable(int slot, const char* id) const {
    const ModDef* md = registry_.mod(id);
    const char* line = player_.pet.creature ? player_.pet.creature->line : nullptr;
    return md && !modFit(*md, player_.pet.level, line, player_.pet.mods, slot).locked();
}

void Game::installMod(int slot, const char* id) {
    if (!modEquippable(slot, id)) return;
    player_.pet.mods.install(slot, id, player_.op.modPool);
    markSaveDirty();
}

void Game::equipMove(int slot, const char* id) {
    player_.pet.moves.equip(slot, id);
    markSaveDirty();
}

void Game::unequipMove(int slot) {
    player_.pet.moves.unequip(slot);
    markSaveDirty();
}

}  // namespace mal
