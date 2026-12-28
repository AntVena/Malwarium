// game_arch.cpp (the ARCH rack): freezing a pet, thawing one back, and releasing one
// (part of the Game unit split, core/app/game.h). ArchScreen drives them.
//
// ARCH is cold storage for pets. The rack holds live pets frozen mid-lifecycle; what
// a rack slot keeps is the Pet record's decision (Pet::stored / Pet::thawed). The
// RECORD rows below are read-only entries for pets that retired or corrupted.
#include "core/app/game.h"

#include <cstring>
#include <vector>

#include "core/ui/arch_screen.h"   // ArchSaleSheet

namespace mal {

ArchSaleSheet Game::archSaleSheet() const { return arch_.saleSheet(*this); }

void Game::archHatchNewEgg() {
    if (player_.pet.creature) archStoreActive();
    else startHatch();
}

void Game::archReturnFromLineSelect() {
    summonCursor(carouselSlotOf(SubmenuId::Arch));
    enterSubmenu();
}

void Game::noteRackDuplicates() {
    const std::vector<SaveStoredPet>& rack = player_.op.arch.rack;
    for (size_t i = 0; i < rack.size(); ++i)
        for (size_t j = 0; j < i; ++j)
            if (std::strcmp(rack[i].id, rack[j].id) == 0) {
                unlockAchievement(ach::kSecondInstance);
                return;
            }
}

void Game::archStoreActive() {
    if (!player_.pet.creature || rackFull()) return;
    player_.op.arch.rack.push_back(player_.pet.stored(nowMs_));
    noteRackDuplicates();   // before startHatch, whose menu offers the egg line this earns
    if (rackFull()) unlockAchievement(ach::kNoVacancy);
    startHatch();           // saves, so the stored pet outlives a reboot during the egg
}

void Game::archDeployStored(int storedIdx) {
    if (storedIdx < 0 || storedIdx >= static_cast<int>(player_.op.arch.rack.size())) return;
    const SaveStoredPet incoming = player_.op.arch.rack[storedIdx];
    const CreatureDef* next = registry_.creature(incoming.id);
    if (!next) return;
    if (player_.pet.creature) player_.op.arch.rack[storedIdx] = player_.pet.stored(nowMs_);
    else player_.op.arch.rack.erase(player_.op.arch.rack.begin() + storedIdx);

    endEveryRun();   // a run belongs to the pet that began it
    player_.pet = Pet::thawed(incoming, registry_, nowMs_);
    installPet(next);
    player_.pet.settleSlots(registry_);
    noteRackDuplicates();
    show(Nav::Idle);
    persistSave();
}

void Game::archReleaseStored(int storedIdx) {
    if (storedIdx < 0 || storedIdx >= static_cast<int>(player_.op.arch.rack.size())) return;
    player_.op.arch.rack.erase(player_.op.arch.rack.begin() + storedIdx);
    show(Nav::Submenu);
    persistSave();
}

void Game::stockRack(const char* creatureId, int combatLevel) {
    const CreatureDef* c = registry_.creature(creatureId);
    if (!c || rackFull()) return;
    SaveStoredPet p;
    std::strncpy(p.id, c->id, kSaveIdCap - 1);
    p.hunger = 60; p.frag = 10; p.happy = 70; p.mistakes = 1;
    p.debuffs = 0; p.ghost = 0; p.generation = 1;
    p.combatLevel = combatLevel;
    p.statPoints[statIndex(LevelStat::Power)] = combatLevel;
    player_.op.arch.rack.push_back(p);
}

}  // namespace mal
