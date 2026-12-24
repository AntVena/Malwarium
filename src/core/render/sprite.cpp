// sprite.cpp: alpha-composite a sprite frame into the framebuffer.
//
// Every blitter walks SHEET COORDINATES and reads through spriteAlphaAt/spriteColorAt
// (sprite.h) rather than indexing rgb[]/a[] directly, so the same four loops serve both
// the full-colour and the 1-bit-mask storage forms. The upscaled pair source their
// column through spriteSrcX, which is also the whole of how a mirrored draw works:
// the destination walk is identical either way.
#include "core/render/sprite.h"

#include "core/render/framebuffer.h"

namespace mal {

void drawSprite(Framebuffer& fb, const SpriteData& s, int frame, int x, int y,
                int row) {
    if (!spriteHasCell(s, frame, row)) return;
    const int fx0 = frame * s.frameW;
    const int fy0 = row * s.h;
    for (int r = 0; r < s.h; ++r) {
        for (int col = 0; col < s.frameW; ++col) {
            const int px = fx0 + col, py = fy0 + r;
            fb.blendPixel(x + col, y + r, spriteColorAt(s, px, py),
                          spriteAlphaAt(s, px, py));
        }
    }
}

void drawSpriteTinted(Framebuffer& fb, const SpriteData& s, int frame, int x, int y,
                      Rgb565 tint, int row, bool mirror, uint8_t alpha) {
    if (!spriteHasCell(s, frame, row)) return;
    const int fy0 = row * s.h;
    for (int r = 0; r < s.h; ++r) {
        for (int col = 0; col < s.frameW; ++col) {
            // shape from alpha, colour from the caller
            const int cov = spriteAlphaAt(s, spriteSrcX(s, frame, col, mirror), fy0 + r);
            fb.blendPixel(x + col, y + r, tint,
                          static_cast<uint8_t>(cov * alpha / 255));
        }
    }
}

namespace {

// Visit every pixel of one placed cell as (destination x, y, sheet x, y).
template <typename Fn>
void forEachScaledPixel(const PlacedSprite& at, Fn fn) {
    const int dw = at.w(), dh = at.h();
    for (int oy = 0; oy < dh; ++oy) {
        const int py = at.srcY(oy);
        for (int ox = 0; ox < dw; ++ox) fn(at.x + ox, at.y + oy, at.srcX(ox), py);
    }
}

}  // namespace

void drawSpriteUpscaled(Framebuffer& fb, const PlacedSprite& at) {
    if (!at.drawable()) return;
    forEachScaledPixel(at, [&](int x, int y, int px, int py) {
        fb.blendPixel(x, y, spriteColorAt(at.s, px, py), spriteAlphaAt(at.s, px, py));
    });
}

void drawSpriteFlash(Framebuffer& fb, const PlacedSprite& at, SpriteFlash flash) {
    if (!at.drawable()) return;
    if (flash.amt == 0) {
        drawSpriteUpscaled(fb, at);
        return;
    }
    forEachScaledPixel(at, [&](int x, int y, int px, int py) {
        const Rgb565 c = blend(spriteColorAt(at.s, px, py), flash.color, flash.amt);
        fb.blendPixel(x, y, c, spriteAlphaAt(at.s, px, py));
    });
}

} // namespace mal
