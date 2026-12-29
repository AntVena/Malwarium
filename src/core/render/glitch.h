// glitch.h (FX_GLITCH): the wild-malbeast corruption shader, applied at draw time so every malbeast
// shares it and each sheet stays a two-pose still.
//
// Bands shear sideways, scattered blocks flip to `hot` or drop out, and a torn band leaves a `hot`
// fringe at its leading edge. All of it in the sprite's own 4px block: a smoother tear would read
// as a cleaner renderer.
#pragma once

#include <cstdint>

#include "core/render/color.h"

namespace mal {

class Framebuffer;
struct PlacedSprite;

// `base` colours a one-ink mask; a sheet with colours of its own keeps them. A pure function of the
// pixel and `phase` (0..255): step it and the corruption re-rolls, hold it and the frame is frozen.
void drawSpriteGlitch(Framebuffer& fb, const PlacedSprite& at, Rgb565 base, Rgb565 hot,
                      uint8_t phase);

// Whether `beat` is inside a burst: kGlitchBurstLen beats in every kGlitchBurstPeriod, somewhere
// different in each. The wild is drawn clean between them, since torn on every beat the drawing
// does not read. On the combat stage (kCombatAnimMs) that is a quarter-second tear in each second
// and a half.
constexpr int kGlitchBurstPeriod = 12;
constexpr int kGlitchBurstLen = 2;
bool glitchBurst(int beat);

} // namespace mal
