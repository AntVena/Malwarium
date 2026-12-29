// flock.h: a guardian's body, a flock of marks steering by Reynolds' three rules and a pull toward
// one point. No sprite and no outline, only a density, and never the same shape twice.
//
// A model, where every other effect is worked out afresh each frame: here a frame is the last one,
// steered. Integer fixed point, since a mark mostly moves by less than a pixel. It rolls on its own
// stream (IdleWander), or loot would depend on how long somebody watched a guardian.
#pragma once

#include <cstdint>

#include "core/is_index.h"

namespace mal {

// Positions and speeds are in 1/16 px.
constexpr int kFlockShift = 4;
constexpr int kFlockOne = 1 << kFlockShift;

// A step compares every pair, 16 times a second, so a caller asking for more gets this.
constexpr int kFlockMax = 28;

// A state and not a moment: it holds until what it describes changes. The weights are in flock.cpp.
enum class FlockMood : uint8_t {
    Watching,    // met, and deciding: a loose body holding station, turning over
    Pleased,     // settled: slow, close, orbiting its own centre
    Agitated,    // it did not like that: fast, flying apart and snapping back
    Withdrawn,   // it is not interested: pulled away, tight and receding
    Open,        // fluent enough to be spoken with: wide, slow, unguarded
    Scattering,  // beaten: it comes apart, which is what a swarm does instead of dying
};

// In a CELL of its own, never in screen coordinates, so one flock draws into a hail and a fighter's
// seat alike.
class Flock {
public:
    // `n` is held to kFlockMax. A cell of a few px is a point, which is a swarm arriving.
    void reset(int n, int w, int h);

    // The mood moves the lure too, so a caller never steers.
    void step(FlockMood mood);

    int count() const { return n_; }

    // In CELL px. Past the end reads the first.
    int x(int i) const { return px_[idx(i)] >> kFlockShift; }
    int y(int i) const { return py_[idx(i)] >> kFlockShift; }

    // In 1/16 px a step, for the streak behind a mark: one alone moves too little to see.
    int vx(int i) const { return vx_[idx(i)]; }
    int vy(int i) const { return vy_[idx(i)]; }

    // In cell px. The draw makes a swarm denser toward its centre.
    int centreX() const;
    int centreY() const;

    // The mean distance from the centre, in cell px: the mood's channel in grayscale.
    int spread() const;

    // Two flocks reset the same way are identical, so seed them apart to draw both.
    void seed(uint32_t s) { rng_ = s ? s : 1u; }

    struct MoodRow;   // one mood's weights (flock.cpp)

private:
    // In 1/16 px a step, every step.
    struct Shove {
        int x, y;
    };

    int idx(int i) const { return !isIndex(i, n_) ? 0 : i; }
    uint32_t roll(uint32_t span);
    void driftLure(const MoodRow& m);
    Shove steer(const MoodRow& m, int i) const;
    void move(const MoodRow& m, int i, Shove a);

    int px_[kFlockMax] = {};   // 1/16 px inside the cell
    int py_[kFlockMax] = {};
    int vx_[kFlockMax] = {};   // 1/16 px per step
    int vy_[kFlockMax] = {};
    int n_ = 0;
    int w_ = 0, h_ = 0;        // the cell, in 1/16 px
    int lureX_ = 0, lureY_ = 0;
    int step_ = 0;             // steps taken, which is what walks the lure
    uint32_t rng_ = 0x9e3779b9u;
};

}  // namespace mal
