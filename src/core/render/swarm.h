// swarm.h (FX_SWARM): a guardian, drawn as a flock (core/model/flock.h) and not from a sheet, so it
// is plainly not the same kind of thing as the pet.
//
// It reads as a body by DENSITY: marks near the middle are blocks in the core colour, and those at
// the edge single dim pixels. Each trails along its heading, which is how a turn shows at all. How
// tightly it holds together is its mood, and reads in grayscale.
#pragma once

#include <cstdint>

#include "core/render/canvas.h"
#include "core/render/color.h"

namespace mal {

class Framebuffer;

// In CELL px.
struct SwarmMark {
    int16_t x = 0, y = 0;
    int16_t vx = 0, vy = 0;   // heading, in 1/16 px per step (kFlockShift)
};

// A copy and not a pointer, since a renderer does not reach into core/model. `cx`, `cy` is the
// centre of mass and `spread` the mean distance from it.
constexpr int kSwarmMarksMax = 28;

struct SwarmView {
    SwarmMark marks[kSwarmMarksMax] = {};
    int n = 0;
    int cx = 0, cy = 0;
    int spread = 0;
};

struct SwarmInk {
    Rgb565 core, fringe;
};

// Clipped to `cell`, in active px, so a swarm never marks the text beside it. `core` inks the
// middle and `fringe` the edge.
void drawSwarm(Framebuffer& fb, const SwarmView& v, const Rect& cell, SwarmInk ink);

}  // namespace mal
