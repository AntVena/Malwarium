// game_evolve.cpp: the evolution boundary. What a pet turns into and when is the pet's own
// (core/model/pet_growth.cpp); this fires the cinematic and commits what it reveals.
#include "core/app/game.h"

#include <cstring>

#include "tunables.h"

namespace mal {

void Game::fireEvolution() {
    const CreatureDef* next = player_.pet.successor(registry_);
    if (!next) return;
    // The Trojan divert, rolled here because this runs once a boundary. The creature's row
    // is the gate, not its stage: a Phishlet diverts at Process and a Rootgrub at Script.
    // An armed Ambig-USB makes it certain. It stays armed until the pet has changed
    // (completeEvolution), so power lost in the cinematic does not spend it for nothing.
    if (const CreatureDef* trojan = player_.pet.trojanDivert(registry_)) {
        const bool rolled = rollD100() < kTrojanDivertPct;
        if (player_.pet.armed.trojanDivert || rolled) next = trojan;
    }
    evolve_.open(next);         // the pet keeps its OLD sprite through the cinematic
    show(Nav::ModalEvolve);
    playSound(Sound::Evolve);
}

// Read before the swap, while the pet still holds the care that picked the branch. The
// branch not taken is not marked seen: seen means faced in combat (markCreatureSeen).
void Game::awardDaemon() {
    // Flawless reads the raw mistake count, so no device can make a run flawless.
    if (player_.pet.model.careMistakes() == 0) unlockAchievement(ach::kFlawlessRun);
    // Gone Rogue is about the Daemon that came out, so a Bad-USB earns it as neglect does.
    if (player_.pet.pathBranch() == CareBranch::Bad) unlockAchievement(ach::kGoneRogue);
}

void Game::completeEvolution(const CreatureDef* to) {
    away_.evolved = to;
    if (to->stage == Stage::Daemon) awardDaemon();
    const char* from = player_.pet.creature->line;
    const bool newLine = !from || !to->line || std::strcmp(from, to->line) != 0;
    installPet(to);
    if (newLine) {
        // The old line's moves no longer apply, so the pet learns the new line's kit.
        player_.pet.learnLine(registry_);
        // Arriving on a line can be an achievement in its own right, and the line's row is
        // what says so (CreatureLine::raisedAchievement).
        const CreatureLine* line = registry_.creatureLine(to->line);
        if (line && line->raisedAchievement) unlockAchievement(line->raisedAchievement);
    }
    player_.pet.settleSlots(registry_);
    // The boundary spends whatever was steering it: the divert, whether or not there was
    // anywhere to divert to, the branch override and the soak. A hold is never in here,
    // since a held pet reaches no boundary.
    player_.pet.armed.trojanDivert = false;
    player_.pet.usb.branch = BranchOverride::None;
    player_.pet.usb.soakFactor = 1;
    player_.pet.stageEnteredMs = nowMs_;
    show(Nav::Idle);
    persistSave();                     // a structural change: persist immediately
}

void Game::forceEvolution() {
    if (nav_ == Nav::Idle) fireEvolution();
}

}  // namespace mal
