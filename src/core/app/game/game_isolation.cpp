#include "core/app/game.h"

#include "tunables.h"
#include "core/model/lcg.h"

// game_isolation.cpp: the Isolation Protocol, the Worm line's hatch minigame. A worm that never
// stops moving, steered by A and C, eats kIsolationDotMs off the clock a byte. A crash banks what
// it earned and costs only the rest; swallowing the whole clock hatches the egg there and fires
// WORM_WHISPERER.
//
// Rules in core/model/isolation.h, board in game/isolation_screen.h. Here: the start and the
// payout.

namespace mal {


// --- Lifecycle -------------------------------------------------------------

void Game::startIsolation(int goalDots) {
    lcgAdvance(rng_);   // the shared LCG seeds the byte sequence
    isolation_.reset(rng_, goalDots);
    isolation_.clock().restart(nowMs_);
    openBoard(Nav::Isolation);
}

void Game::finishIsolation() {
    // An arcade run has no clock to spend the bytes on, and no achievement riding on a
    // clean one: the till takes the score and that is the whole settlement. The cabinet
    // run is endless, so `clean` means a run that filled the whole buffer. A win is
    // reaching kArcadeIsolationWinBytes, and the score can go past it.
    if (inArcadeRun()) {
        finishArcadeRun(isolation_.dots() >= kArcadeIsolationWinBytes, isolation_.dots(),
                        kArcadeIsolationWinBytes);
        return;
    }
    leaveHatchBoard();
}

void Game::settleIsolation() {
    if (inArcadeRun()) return;
    accelerateEggHatch(static_cast<uint32_t>(isolation_.dots()) * kIsolationDotMs);
    // WORM_WHISPERER asks for a CLEAN protocol, and this is the one place that exists:
    // the run that ate the entire clock, not the one that ran out of buffer first.
    if (isolation_.clean()) unlockAchievement(ach::kWormWhisperer);
    markSaveDirty();
}

}  // namespace mal
