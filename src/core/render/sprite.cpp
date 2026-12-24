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

// Visit every pixel of one scaled cell as (destination x, y, sheet x, y).
template <typename Fn>
void forEachScaledPixel(const SpriteData& s, int frame, int destX, int destY, int num,
                        int den, int row, bool mirror, Fn fn) {
    const int fy0 = row * s.h;
    const int dw = s.frameW * num / den;
    const int dh = s.h * num / den;
    for (int oy = 0; oy < dh; ++oy) {
        const int py = fy0 + oy * den / num;
        for (int ox = 0; ox < dw; ++ox)
            fn(destX + ox, destY + oy, spriteSrcX(s, frame, ox * den / num, mirror), py);
    }
}

}  // namespace

void drawSpriteUpscaled(Framebuffer& fb, const SpriteData& s, int frame,
                        int destX, int destY, int num, int den, int row,
                        bool mirror) {
    if (!spriteHasCell(s, frame, row)) return;
    forEachScaledPixel(s, frame, destX, destY, num, den, row, mirror,
                       [&](int x, int y, int px, int py) {
                           fb.blendPixel(x, y, spriteColorAt(s, px, py),
                                         spriteAlphaAt(s, px, py));
                       });
}

void drawSpriteFlash(Framebuffer& fb, const SpriteData& s, int frame,
                     int destX, int destY, int num, int den,
                     Rgb565 flashColor, uint8_t flashAmt, int row, bool mirror) {
    if (!spriteHasCell(s, frame, row)) return;
    if (flashAmt == 0) {
        drawSpriteUpscaled(fb, s, frame, destX, destY, num, den, row, mirror);
        return;
    }
    forEachScaledPixel(s, frame, destX, destY, num, den, row, mirror,
                       [&](int x, int y, int px, int py) {
                           const Rgb565 c =
                               blend(spriteColorAt(s, px, py), flashColor, flashAmt);
                           fb.blendPixel(x, y, c, spriteAlphaAt(s, px, py));
                       });
}

} // namespace mal
