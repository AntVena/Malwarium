// shred.h (FX_SHRED): a sprite coming apart into sliding scanlines (scatter: dissolve.h).
//
// FX_ABSORB carries a glyph INTO the pet, and this one nowhere. A defeated malbeast that SHREDS
// gave nothing, and one that is ABSORBED had something the pet wanted, so a player reads a fight's
// worth from its last beat.
#pragma once

#include <cstdint>

#include "core/render/color.h"

namespace mal {

class Framebuffer;
struct PlacedSprite;

// One frame of the shred.
//
// `at` is the subject, where drawSpriteUpscaled would draw it. `progress` sweeps
// 0 (whole, nothing moving) to 255 (gone). A flat mask's slivers take `tint`; a
// full-colour sprite keeps its own pixels, the same split drawAbsorb makes.
//
// No direction is asked for and none is implied: each row picks its own side off the
// scatter, so the subject falls apart rather than being pushed anywhere.
void drawShred(Framebuffer& fb, const PlacedSprite& at, Rgb565 tint, uint8_t progress);

} // namespace mal
