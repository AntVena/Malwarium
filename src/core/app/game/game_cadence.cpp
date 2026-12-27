// game_cadence.cpp: the clocks faster than the heartbeat (Game::tickAnimClocks). A fight's
// stage, a dissolve, a held cursor and the arcade boards, each live only on its own screen.
#include "core/app/game.h"

#include "tunables.h"
#include "core/render/canvas.h"   // kFxAnimMs

namespace mal {

// The cadences faster than the heartbeat, each gated on the one screen that needs it and
// each starting from now when that screen opens, so arriving on one never
// burst-catches-up: combat sprite motion (and the FX_CAMO it drives), the dissolve sweep,
// the Decryptogram cursor repeat, and the arcade boards that move on their own clock.
// Zero cost off those screens.
bool Game::tickAnimClocks() {
    // Evaluated left to right: a braced list fixes the order.
    const Cadence cadences[] = {
        tickCombatAnim(),     tickFxSweep(),       tickCryptogramRepeat(),
        tickStackerSlide(),   tickFraggerFall(),   tickIsolationCrawl(),
        tickChromaSweep(),
    };
    bool changed = false;
    // Latched into fastCadenceActive_ for Game::highFrameRate() (device CPU-clock
    // scaling). Each cadence reports its own gate, so this tracks the real fast-frame set
    // with no parallel list.
    bool fast = false;
    for (Cadence c : cadences) {
        fast = fast || c != Cadence::Closed;
        changed = changed || c == Cadence::Fired;
    }
    fastCadenceActive_ = fast;
    return changed;
}

// The Combat screen's stage clock (FightScreen::tick): sprite motion, the hit punch, a
// guardian's swarm and the camo, on kCombatAnimMs.
Game::Cadence Game::tickCombatAnim() {
    if (nav_ != Nav::Combat) {
        fightScreen_.closed(nowMs_);
        return Cadence::Closed;
    }
    return fightScreen_.tick(*this, nowMs_) ? Cadence::Fired : Cadence::Open;
}

// The dissolve clock (FxClock). Fastest tick on the device, and the only one gated on a
// specific effect being on screen: it runs for the ~2s a sweep takes and costs nothing the
// rest of the time. The screens whose row names a sweep (FxSweep) are its hosts, and every
// screen opens with it at zero (show), so this only has to decide when to ADVANCE.
//
// The guardian's SWARM rides the same clock, and is the one thing on it that is not a
// dissolve: a flock is redrawn every frame it is up for the reason a sweep is, and at
// 4fps a boid moving a pixel a step reads as a blink rather than as flight. It runs on
// the two screens that DRAW the body (game_render.cpp) and skips the riddle board between
// them, where only the patience bar moves and a 16fps repaint would be wasted.
Game::Cadence Game::tickFxSweep() {
    const FxSweep fx = screenRow(nav_).fx;
    const bool sweeping = fx == FxSweep::FightOutro
                              ? fight_.over()
                              : fx != FxSweep::None;
    if (!sweeping) {
        fx_.prime(nowMs_);
        return Cadence::Closed;
    }
    if (!fx_.advance(nowMs_)) return Cadence::Open;
    if (fx == FxSweep::Swarm) shib_.flock.step(guardianFlockMood());
    return Cadence::Fired;
}

// THE DECRYPTOGRAM's cursor repeats while A or C is held, on its own cadence for the same
// reason the boards below have one: a board opens with thirty-odd closed cells, and
// stepping those on the shared 4fps heartbeat would take ten seconds to lap. Exactly one
// of the two held. Both held is the drop chord, which has already fired and must not move
// the cursor.
Game::Cadence Game::tickCryptogramRepeat() {
    const bool aHeld = held_.held(Button::A);
    if (nav_ != Nav::Cryptogram || !cryptogramRun_ || !cryptogramRun_->board.running() ||
        aHeld == held_.held(Button::C) || gameBrief_.isOpen())
        return Cadence::Closed;
    if (!held_.boardRepeatDue(nowMs_)) return Cadence::Open;
    if (aHeld) cryptogramRun_->board.cycle();
    else cryptogramRun_->board.cycleBack();
    return Cadence::Fired;
}

// A played board's own clock, faster than the shared 4fps heartbeat, which is legible for a
// progress bar and far too slow for a timing test. It is live only while there is a run to
// move: under the RULES page the board waits, and a finished one holds still under its
// verdict, where the heartbeat is all it needs. Fired once `stepMs` has passed, for the
// board's own tick to step it.
Game::Cadence Game::boardCadence(Nav board, bool running, RunClock& clock, int stepMs) {
    if (nav_ != board || !running || gameBrief_.isOpen()) {
        clock.restart(nowMs_);
        return Cadence::Closed;
    }
    if (clock.since(nowMs_) < static_cast<uint32_t>(stepMs)) return Cadence::Open;
    clock.restart(nowMs_);
    return Cadence::Fired;
}

Game::Cadence Game::tickStackerSlide() {
    const Cadence c = boardCadence(Nav::Stacker, stacker_.running(), stacker_.clock(),
                                   playStepMs(kStackerStepMs));
    if (c == Cadence::Fired) stepStacker();
    return c;
}

// FRAGGER sets its cadence from the run's score, so the game speeds up as it is played. The
// dial is not read here: FRAGGER's difficulty is its lane count (beginFraggerRun).
Game::Cadence Game::tickFraggerFall() {
    const Cadence c = boardCadence(Nav::Fragger, fragger_.running(), fragger_.clock(),
                                   fragger_.stepMs());
    if (c == Cadence::Fired) stepFragger();
    return c;
}

// The Isolation Protocol's worm is never allowed to stand still, so the beat it walks to IS
// the difficulty.
Game::Cadence Game::tickIsolationCrawl() {
    const Cadence c = boardCadence(Nav::Isolation, isolation_.running(), isolation_.clock(),
                                   playStepMs(kIsolationStepMs));
    if (c != Cadence::Fired) return c;
    const int ate = isolation_.dots();
    isolation_.step();
    if (isolation_.clean()) playSound(Sound::Clear);
    else if (!isolation_.running()) playSound(Sound::Crash);
    else if (isolation_.dots() > ate) playSound(Sound::Point);
    if (!isolation_.running()) settleIsolation();
    return c;
}

// The CHROMATOPHORE's sweep runs on real time because it measures time: how much of the
// window a repaint had left to finish in. It ticks at the dissolve cadence (kFxAnimMs)
// for the reason a dissolve does: the scatter crossing the creature is the readout, and
// at the 4fps heartbeat a kChromaSettleMs change would land on four frames total. Deltas,
// not a fixed step, so the model always sees the time that actually passed.
Game::Cadence Game::tickChromaSweep() {
    const uint32_t elapsed = chroma_.clock().since(nowMs_);
    const Cadence c = boardCadence(Nav::Chroma, chroma_.running(), chroma_.clock(), kFxAnimMs);
    if (c != Cadence::Fired) return c;
    const int passed = chroma_.passes();
    chroma_.tick(elapsed);
    if (chroma_.clean()) playSound(Sound::Clear);
    else if (!chroma_.running()) playSound(Sound::Crash);
    else if (chroma_.passes() > passed) playSound(Sound::Point);
    if (!chroma_.running()) settleChroma();
    return c;
}

}  // namespace mal
