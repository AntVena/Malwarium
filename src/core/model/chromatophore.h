// chromatophore.h: the rules of the CHROMATOPHORE, with no rendering and no Game.
// The water takes a colour, a button per skin repaints the pet, and a sweep crosses on a clock. Be
// wearing the water when it arrives and the pass is HIDDEN; anything else, a change still settling
// included, is SPOTTED and ends the run with what it earned.
// The game is timing, so the settle is a rule of the board: the screen draws this same number as
// FX_CAMO's level, and what the player sees scattering IS what the sweep scores.
// It deals in skin INDEXES and milliseconds. What colour a skin is and what a pass pays are the
// caller's.
#pragma once

#include <cstdint>

#include "core/model/run_clock.h"
#include "core/model/lcg.h"

namespace mal {

// Three buttons, so three skins. A fourth would need a cursor, and the time to use it.
constexpr int kChromaSkins = 3;

// From the press to fully worn: four ~4fps frames, FX_CAMO's own sweep (kCamoFadeStep). Shorter,
// and being caught halfway would look like the board cheating.
constexpr uint32_t kChromaSettleMs = 1000;

// The tightest a window gets. Below this it is reflexes and not a choice.
constexpr uint32_t kChromaWindowFloorMs = 1800;

// Where a SWITCHING round changes the water: late enough that the first disguise had to be real,
// and early enough to finish a second.
constexpr int kChromaSwitchAtPct = 40;

enum class ChromaWater : uint8_t { Steady, Switching };

// A run's rules.
struct ChromaRules {
    // 0 or less is ENDLESS, for the arcade: it ends only by being spotted, and is never clean().
    int rounds;
    // The first round's window, and what each later one sheds.
    uint32_t windowMs;
    uint32_t windowStepMs;
    ChromaWater water = ChromaWater::Steady;   // Switching is the HARD cabinet's alone
};

class Chromatophore {
  public:
    enum class State : uint8_t {
        Running,
        Spotted,   // the sweep found it: banks the passes already made
        Clean,     // every round survived: the whole run
    };

    Chromatophore() { reset(1, {/*rounds=*/1, /*windowMs=*/3000, /*windowStepMs=*/0}); }

    void reset(uint32_t seed, const ChromaRules& rules) {
        rng_ = seed ? seed : 1u;
        goal_ = rules.rounds < 1 ? 0 : rules.rounds;
        window0_ = rules.windowMs;
        windowStep_ = rules.windowStepMs;
        switching_ = rules.water == ChromaWater::Switching;
        passes_ = 0;
        round_ = 0;
        state_ = State::Running;
        // Settled in skin 0, so the opening round is a real change.
        worn_ = 0;
        leaving_ = 0;
        wearMs_ = kChromaSettleMs;   // settled in what it already is
        beginRound();
    }

    // The skin already worn does nothing, so a double press cannot undo a settled disguise.
    void wear(int s) {
        if (state_ != State::Running) return;
        if (s < 0 || s >= kChromaSkins || s == worn_) return;
        leaving_ = worn_;
        worn_ = static_cast<uint8_t>(s);
        wearMs_ = 0;
    }

    void tick(uint32_t dtMs) {
        if (state_ != State::Running) return;
        wearMs_ += dtMs;
        if (wearMs_ > kChromaSettleMs) wearMs_ = kChromaSettleMs;
        elapsed_ += dtMs;
        if (switching_ && !switched_ &&
            elapsed_ >= window_ * static_cast<uint32_t>(kChromaSwitchAtPct) / 100u) {
            switched_ = true;
            plate_ = pickSkin(plate_);
        }
        if (elapsed_ < window_) return;
        // It scores what is on the pet RIGHT NOW, so a half-finished change fails.
        if (!hidden()) { state_ = State::Spotted; return; }
        ++passes_;
        ++round_;
        if (goal_ > 0 && round_ >= goal_) { state_ = State::Clean; return; }
        beginRound();
    }

    int plate() const { return plate_; }
    int worn() const { return worn_; }
    // So the screen can dissolve between two skins. Meaningless once wearPct() is 100.
    int leaving() const { return leaving_; }
    // 0..100.
    int wearPct() const {
        return static_cast<int>(wearMs_ * 100u / kChromaSettleMs);
    }
    // 0..100 across the panel.
    int sweepPct() const {
        return window_ ? static_cast<int>(elapsed_ * 100u / window_) : 100;
    }
    // Wearing the water, and finished changing.
    bool hidden() const { return worn_ == plate_ && wearMs_ >= kChromaSettleMs; }

    int passes() const { return passes_; }
    // Or 0 for an endless run.
    int goal() const { return goal_; }
    bool endless() const { return goal_ <= 0; }
    int round() const { return round_; }     // rounds already survived, 0..goal
    State state() const { return state_; }
    bool running() const { return state_ == State::Running; }
    bool clean() const { return state_ == State::Clean; }

    RunClock& clock() { return clock_; }
    const RunClock& clock() const { return clock_; }

  private:
    void beginRound() {
        elapsed_ = 0;
        switched_ = false;
        // Never the colour the pet is in, so no round plays itself.
        plate_ = pickSkin(worn_);
        // An endless run settles at the floor, where high scores are played.
        const uint32_t shed = windowStep_ * static_cast<uint32_t>(round_);
        window_ = window0_ > shed + kChromaWindowFloorMs ? window0_ - shed
                                                         : kChromaWindowFloorMs;
    }

    // Drawn and not cycled, so a run has no rhythm to learn.
    uint8_t pickSkin(int avoid) {
        lcgAdvance(rng_);
        int pick = static_cast<int>((rng_ >> 16) % (kChromaSkins - 1));
        if (pick >= avoid) ++pick;
        return static_cast<uint8_t>(pick);
    }

    uint32_t rng_ = 1;
    RunClock clock_;
    int goal_ = 1;
    int passes_ = 0;
    int round_ = 0;
    uint32_t window0_ = 0;      // the first round's window
    uint32_t windowStep_ = 0;   // ...and what each later round sheds off it
    uint32_t window_ = 0;       // this round's, floored at kChromaWindowFloorMs
    uint32_t elapsed_ = 0;      // into this round
    uint32_t wearMs_ = 0;       // since the last repaint started, capped at the settle
    uint8_t plate_ = 0;
    uint8_t worn_ = 0;
    uint8_t leaving_ = 0;       // what worn_ was before the live repaint started
    bool switching_ = false;    // may a round change the water under the pet at all
    bool switched_ = false;     // ...and has this one already
    State state_ = State::Running;
};

}  // namespace mal
