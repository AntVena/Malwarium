// idle_mood.h: when a resting pet makes a gesture for no reason but its mood. The happier it is, the
// sooner the next one, so a pet that has been played with looks like it.
//
// This decides when and which, and the habitat plays it (HomeHabitat).
#pragma once

#include <cstdint>

#include "core/model/lcg.h"

namespace mal {

// At this Happiness and under, never.
constexpr int kIdleMoodFloor = 20;
// Each beat adds how far over the floor the pet is, and a gesture costs this: one every ~20s at 100
// Happiness, ~32s at 70 and ~160s at 30.
constexpr int kIdleMoodCost = 6400;

class IdleMood {
public:
    // True on the beat a gesture is due.
    bool step(int happiness) {
        if (happiness <= kIdleMoodFloor) { built_ = 0; return false; }
        built_ += happiness - kIdleMoodFloor;
        if (built_ < kIdleMoodCost) return false;
        built_ = 0;
        return true;
    }
    // Which of `n` it makes.
    int pick(int n) {
        return static_cast<int>((lcgAdvance(rng_) >> 16) % static_cast<uint32_t>(n));
    }

private:
    int built_ = 0;
    uint32_t rng_ = 0x6d6f6f64u;
};

}  // namespace mal
