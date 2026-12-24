// sprite_seat.h: one placed sprite, asked "is this destination pixel on the
// body?". The effects that treat a body's outline differently from its inside (FX_CLOAK,
// FX_RAIN) read it here, so both mean the same edge.
#pragma once

#include <cstdint>

#include "core/render/sprite.h"

namespace mal {

// Offsets (ox, oy) are destination pixels from the drawn cell's top-left corner.
struct SpriteSeat {
    const PlacedSprite& at;

    int dw() const { return at.w(); }
    int dh() const { return at.h(); }
    bool inside(int ox, int oy) const {
        if (ox < 0 || oy < 0 || ox >= dw() || oy >= dh()) return false;
        return spriteAlphaAt(at.s, at.srcX(ox), at.srcY(oy)) >= kSpriteSolid;
    }
    // A pixel of the body with open space on any of its four sides. Ask only of one that
    // is inside().
    bool rim(int ox, int oy) const {
        return !inside(ox - 1, oy) || !inside(ox + 1, oy) || !inside(ox, oy - 1) ||
               !inside(ox, oy + 1);
    }
};

}  // namespace mal
