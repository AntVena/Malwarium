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

// `at` is the subject, where drawSpriteUpscaled would draw it, and `progress` runs from 0 (whole)
// to 255 (gone). A flat mask's slivers take `tint`, and a full-colour sprite keeps its pixels. Each
// row picks its own side, so the subject falls apart and is not pushed anywhere.
void drawShred(Framebuffer& fb, const PlacedSprite& at, Rgb565 tint, uint8_t progress);

} // namespace mal
