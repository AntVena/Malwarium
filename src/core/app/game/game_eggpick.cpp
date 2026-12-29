#include "core/app/game.h"

#include <cstdio>

#include "core/model/lcg.h"

// game_eggpick.cpp: the Clutch Pick, the Phishing line's hatch minigame, and the HATCH REVEAL.
//
// The egg is laid in a raft of decoys, and the player halves it kEggPickRounds times, on alternate
// axes. Finish with the live egg still inside and the incubation clock halves; a miss costs only
// that. The raft is EggPickScreen (game/egg_pick_screen.h).
//
// The reveal (game/hatch_reveal_screen.h) is the on-demand crack, for a line whose own game does
// not end in a hatch.

namespace mal {

// --- Lifecycle -------------------------------------------------------------

void Game::startEggPick(int rounds) {
    // Hide the live egg: an equal-weight draw over the non-wrapping slots, off the same
    // shared LCG every other content draw uses (rollHatchProcess, the Trojan divert).
    int pool[kEggPickCols * kEggPickRows];
    int n = 0;
    for (int s = 0; s < kEggPickCols * kEggPickRows; ++s)
        if (EggPickScreen::slotCanHideEgg(s)) pool[n++] = s;
    eggPick_ = EggPick::started(pool[(lcgAdvance(rng_) >> 16) % n], rounds);
    openBoard(Nav::ModalEggPick);
}

void Game::eggPickAim(EggHalf half) {
    if (eggPick_) eggPick_->aim(half);
}

void Game::eggPickCommit() {
    if (!eggPick_) return;
    if (eggPick_->resolved) {
        const bool won = eggPick_->won;
        eggPick_.reset();
        // An arcade raft has no egg and no clock to halve, so the till takes the
        // verdict. Win-or-lose: a halving either kept the live egg or it didn't, and
        // there is no partial credit to award.
        if (inArcadeRun()) {
            finishArcadeRun(won, 0, 0);
            return;
        }
        leaveHatchBoard();
        return;
    }
    eggPick_->commit();
    const EggPick& p = *eggPick_;
    playSound(!p.resolved ? Sound::Point : p.won ? Sound::Clear : Sound::Crash);
    // Winning halves what's left of the incubation clock; that IS the whole prize, since
    // this line never opens the decrypt modal to grind down.
    if (p.won && !inArcadeRun()) {
        player_.pet.bootHatchRemainMs /= 2;
        markSaveDirty();
    }
}

// --- Hatch reveal ----------------------------------------------------------

void Game::openHatchReveal() {
    hatchReveal_.open();
    show(Nav::ModalHatchReveal);
}

}  // namespace mal
