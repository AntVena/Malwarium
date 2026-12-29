// idle_vanish.h: a resting trick of a shapeshifting line (RestingTrick::Shapeshift). The pet takes
// on the habitat behind it until only a ripple and a glint are left, holds, and comes back.
//
// This half decides when and how far gone, and the habitat draws it (FX_CLOAK,
// core/render/cloak.h). It steps only while the mimic and the colour drift are at rest.
#pragma once

#include <cstdint>

namespace mal {

// In heartbeats (~4 per second). ~100s apart, with the mimic halfway between.
constexpr int kIdleVanishRestBeats = 400;
constexpr int kIdleVanishFadeBeats = 6;
constexpr int kIdleVanishHoldBeats = 16;

class IdleVanish {
public:
    void step(bool shifter) {
        if (!shifter) { beat_ = 0; return; }
        if (++beat_ >= kCycleBeats) beat_ = 0;
    }

    bool active() const { return beat_ >= kFadeFrom; }

    // How far gone, 0 (all there) to 255 (only the ripple and the glint).
    uint8_t amount() const {
        if (!active()) return 0;
        const int b = beat_ - kFadeFrom;
        int a;
        if (b < kIdleVanishFadeBeats) a = 255 * (b + 1) / kIdleVanishFadeBeats;
        else if (b < kIdleVanishFadeBeats + kIdleVanishHoldBeats) a = 255;
        else a = 255 * (kCycleBeats - beat_ - 1) / kIdleVanishFadeBeats;
        return static_cast<uint8_t>(a);
    }

private:
    static constexpr int kFadeFrom = kIdleVanishRestBeats;
    static constexpr int kCycleBeats =
        kFadeFrom + 2 * kIdleVanishFadeBeats + kIdleVanishHoldBeats;

    int beat_ = 0;
};

}  // namespace mal
