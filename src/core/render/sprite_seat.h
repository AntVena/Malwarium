// sprite_seat.h: one sprite cell drawn at a scale, asked "is this destination pixel on the
// body?". The effects that treat a body's outline differently from its inside (FX_CLOAK,
// FX_RAIN) read it here, so both mean the same edge.
#pragma once

#include <cstdint>

#include "core/render/sprite.h"

namespace mal {

// Offsets (ox, oy) are destination pixels from the drawn cell's top-left corner.
struct SpriteSeat {
    const SpriteData& s;
    int frame, fy0, num, den;
    bool mirror;
    int dw, dh;

    SpriteSeat(const SpriteData& sprite, int frameIdx, int row, int scaleNum, int scaleDen,
               bool mirrored)
        : s(sprite), frame(frameIdx), fy0(row * sprite.h), num(scaleNum), den(scaleDen),
          mirror(mirrored), dw(sprite.frameW * scaleNum / scaleDen),
          dh(sprite.h * scaleNum / scaleDen) {}

    int srcX(int ox) const { return spriteSrcX(s, frame, ox * den / num, mirror); }
    int srcY(int oy) const { return fy0 + oy * den / num; }
    bool inside(int ox, int oy) const {
        if (ox < 0 || oy < 0 || ox >= dw || oy >= dh) return false;
        return spriteAlphaAt(s, srcX(ox), srcY(oy)) >= kSpriteSolid;
    }
    // A pixel of the body with open space on any of its four sides. Ask only of one that
    // is inside().
    bool rim(int ox, int oy) const {
        return !inside(ox - 1, oy) || !inside(ox + 1, oy) || !inside(ox, oy - 1) ||
               !inside(ox, oy + 1);
    }
};

}  // namespace mal
