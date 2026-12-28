// absorb.h (FX_ABSORB): a glyph breaking into blocks that stream into the pet
// (RENDER_PIPELINE.md, SPRITE_MODS stage). A block's whole flight is a hash of where it started,
// so the same progress always draws the same frame and nothing is stored between them.
#pragma once

#include <cstdint>

#include "core/render/color.h"

namespace mal {

class Framebuffer;
struct PlacedSprite;
struct SpriteData;

// One frame of the dissolve, into the mouth at (toX, toY). `tint` colours a flat ICON_* mask; a
// full-colour sprite comes apart in its own.
//
// `bite` is HOW MUCH of the glyph goes, nearest the mouth first, and `progress` HOW FAR ALONG
// that is: at 255 a half bite leaves half a glyph standing and nothing in the air.
struct AbsorbStream {
    int toX, toY;
    Rgb565 tint;
    uint8_t progress, bite;
};
void drawAbsorb(Framebuffer& fb, const PlacedSprite& at, const AbsorbStream& stream);

// One frame of an absorb, as the numbers a screen hands to the two draws it makes.
struct AbsorbPhase {
    uint8_t progress;   // -> drawAbsorb
    uint8_t bite;       // -> drawAbsorb
    uint8_t flash;      // -> the amt of the pet's SpriteFlash
};

// The phase of a `bite`-sized absorb over `beats` from `startBeat`. Afterwards the pet's glow
// decays over a couple of beats more. A bite of 0 is a glyph the pet declines: nothing ever moves.
AbsorbPhase absorbPhase(int beat, int startBeat, int beats, uint8_t bite = 255);

// The pet centred on (cx, cy), flashing as it swallows, with `glyph` off its left shoulder coming
// apart into its mouth, both at the habitat's scale. Either may be null and is then not drawn.
struct SeatedEater {
    const SpriteData* pet;
    int cx, cy;
};
struct AbsorbedGlyph {
    const SpriteData* glyph;
    Rgb565 tint;
};
void drawPetAbsorbing(Framebuffer& fb, const SeatedEater& eater, const AbsorbedGlyph& food,
                      AbsorbPhase phase, int beat);

} // namespace mal
