#include "core/app/game.h"
#include "core/model/lcg.h"

// game_decryption.cpp: DISK DECRYPTION, the Ransomware line's hatch minigame, and an arcade
// cabinet. Five colours, three slots, five attempts, and two anonymous counts a row to deduce from.
// Crack the key and the incubation clock halves; run out and only that bonus is lost.
//
// Rules in core/model/disk_decryption.h, board in game/decryption_screen.h. Here: the lifecycle and
// the payout.

namespace mal {

// The dial moves the RULES: Easy outlines the cells a row got exactly right, Hard lets
// the key repeat a colour. The hatch plays Medium.
void Game::startDecryption(ArcadeDifficulty dial) {
    lcgAdvance(rng_);   // the shared LCG draws the key
    decryption_.reset(rng_, dial == ArcadeDifficulty::Hard ? DecryptKey::MayRepeat
                                                            : DecryptKey::Distinct);
    decryptionScreen_.open(dial == ArcadeDifficulty::Easy ? DecryptHints::Exact
                                                          : DecryptHints::Anonymous);
    openBoard(Nav::Decryption);
}

void Game::settleDecryption() {
    if (inArcadeRun() || !decryption_.cracked()) return;
    // FIRST_BRUTE_FORCE fires only on this board, because it is named for breaking a
    // key. A cracked run is the only thing that earns it.
    unlockAchievement(ach::kFirstBruteForce);
    // Halves what is left of the clock. The board is played when the egg is laid, so that
    // is the whole incubation, and the prize stays correct if the game is ever offered
    // later.
    player_.pet.bootHatchRemainMs /= 2;
    markSaveDirty();
}

void Game::finishDecryption() {
    if (inArcadeRun()) {
        finishArcadeRun(decryption_.cracked(), decryption_.score(),
                        DiskDecryption::maxScore());
        return;
    }
    leaveHatchBoard();
}

}  // namespace mal
