#include "core/app/game.h"

#include <cstdio>

#include "tunables.h"
#include "core/content/creatures/creature_lines.h"
#include "core/model/lcg.h"

// game_chroma.cpp: the CHROMATOPHORE, the Metamorphic line's hatch minigame. The water takes one of
// three colours, each button wears one, and a sweep crosses on a shrinking clock: be wearing the
// water when it arrives. Every other hatch game is about finding something, and this one about
// BECOMING it.
//
// One PAL_CORE token drives both halves of the match, the water's tones and the ramp FX_CAMO paints
// the pet in, so a retuned hue cannot part them. The water is also TEXTURED per skin, and the chips
// name all three, so colour is never the only channel.
//
// Rules in core/model/chromatophore.h, board in game/chroma_screen.h. Here: who stands on it, the
// start and the payout.

namespace mal {


// --- Who is standing on the board ------------------------------------------

const CreatureDef* Game::chromaSubject() const {
    // The pet, whenever the pet is something that plausibly does this. Every hatch route
    // in lands here (the egg on the shelf IS the pet, and it is on the family that
    // wears borrowed colours), so the fallback below only ever answers for an arcade
    // cabinet played by somebody else's pet.
    if (player_.pet.creature) {
        const CreatureLine* fam = creatureLine(player_.pet.creature->line);
        if (fam && fam->wearsBorrowedColours) return player_.pet.creature;
    }
    // Otherwise the egg belonging to whichever line runs this game, asked for by its
    // HatchGame rather than by name: the cabinet is a rehearsal, and what rehearses is
    // whatever creature the board was built for.
    for (const EggLineDef* line : registry_.allEggLines()) {
        if (line && line->hatchGame == HatchGame::Chroma)
            return registry_.creature(line->eggCreatureId);
    }
    return nullptr;
}

// --- Lifecycle -------------------------------------------------------------

void Game::startChroma(int rounds, int windowMs, ChromaWater water) {
    lcgAdvance(rng_);   // the shared LCG seeds the skin sequence
    chroma_.reset(rng_, {rounds, static_cast<uint32_t>(windowMs),
                         static_cast<uint32_t>(kChromaWindowStepMs), water});
    chroma_.clock().restart(nowMs_);
    openBoard(Nav::Chroma);
}

void Game::finishChroma() {
    // An arcade run has no clock to spend the passes on: the till takes the score and
    // that is the whole settlement. The cabinet run is endless, so it has no clean()
    // result. A win is reaching kArcadeChromaWinPasses, and the score can go past it.
    if (inArcadeRun()) {
        finishArcadeRun(chroma_.passes() >= kArcadeChromaWinPasses, chroma_.passes(),
                        kArcadeChromaWinPasses);
        return;
    }
    leaveHatchBoard();
}

void Game::settleChroma() {
    if (inArcadeRun()) return;
    accelerateEggHatch(static_cast<uint32_t>(chroma_.passes()) * kChromaPassMs);
    // NEVER_SEEN asks for the run that was never spotted, and this is the one place it
    // exists: a clean board, not one that merely earned a lot. The Worm's own clean-run
    // row (WORM_WHISPERER) is the same idea on the same seam.
    if (chroma_.clean()) unlockAchievement(ach::kNeverSeen);
    markSaveDirty();
}

}  // namespace mal
