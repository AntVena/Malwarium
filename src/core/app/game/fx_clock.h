// fx_clock.h: THE dissolve clock (FX_ABSORB, FX_SHRED), on the fast kFxAnimMs tick: at the
// heartbeat's 4fps a sweep reads as jumping. One serves every host, since only one dissolve is ever
// on screen, and it restarts with every screen (Game::show).
//
// Not ExploreWalk::eventBeat or Fight::resultBeat, which a press restarts: replaying a dissolve
// under a player leaning on A would show a second helping that never happened.
#pragma once

#include <cstdint>

#include "core/render/canvas.h"   // kFxAnimMs

namespace mal {

class FxClock {
public:
    int beat() const { return beat_; }
    void restart() { beat_ = 0; }
    // No sweep is up: hold the clock at `nowMs`, so the next sweep starts on a fresh
    // interval instead of catching up.
    void prime(uint32_t nowMs) { lastMs_ = nowMs; }
    // A sweep is up: one beat per kFxAnimMs. True when it stepped.
    bool advance(uint32_t nowMs) {
        if (nowMs - lastMs_ < static_cast<uint32_t>(kFxAnimMs)) return false;
        lastMs_ = nowMs;
        ++beat_;
        return true;
    }

private:
    int beat_ = 0;
    uint32_t lastMs_ = 0;
};

}  // namespace mal
