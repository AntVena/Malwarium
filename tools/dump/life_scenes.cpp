#include "scenes.h"

namespace mal::dump {

void csfScene(Session& session) {
    // Critical System Failure: arm the ageing window, let it expire, then
    // hold the crash FX so B is active in the render.
    session.run(1);                                   // arm the dying window
    session.run(1, kCsfDyingGraceMs);                 // expire -> CSF modal
    session.run(kCsfHoldBeats);                       // hold the crash overlay
}

void hatchRevealScene(Session& session) {
    Game& game = session.game;
    // Run a Phishing egg's incubation down into the reveal window, then crack it
    // with the chord. "frame:<n>" holds the cinematic on that frame of the one-shot.
    game.unlockAchievement(ach::kDeepWebDepth8);
    game.resetToHatch();
    session.tap(Button::A);
    session.tap(Button::B);
    for (int i = 0; i < kEggPickRounds; ++i) {
        session.tap(Button::A);
        session.tap(Button::B);
    }
    session.tap(Button::B);     // out of the pick, egg at idle
    session.run(1);
    session.run(1, kBootHatchMs - kHatchRevealMs / 2);
    game.onButton({Button::C, true, true});      // A+C -> the crack cinematic
    session.run(session.num("frame:"));
}

// Forces the evolution the boundary creature is due, and lands on its reveal.
void evolveScene(Session& session) {
    session.game.forceEvolution();
    session.run(kEvoHoldBeats + kEvoFlashBeats + 1);
}

} // namespace mal::dump
