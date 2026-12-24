#include "core/render/cloak.h"

#include "core/render/dissolve.h"
#include "core/render/framebuffer.h"
#include "core/render/sprite.h"
#include "core/render/sprite_seat.h"

namespace mal {

namespace {

// The ripple: bands kBandPx tall, each bending the scene kBendPx one way or the other,
// drifting down a band a beat. One rim pixel in kGlintEvery catches the light.
constexpr int kBandPx = 3;
constexpr int kBendPx = 2;
constexpr int kGlintEvery = 3;

}  // namespace

void drawSpriteCloak(Framebuffer& fb, const SpriteData& s, int frame, int destX, int destY,
                     int num, int den, uint8_t amount, Rgb565 glint, int phase, int row,
                     bool mirror) {
    if (!spriteHasCell(s, frame, row)) return;
    const SpriteSeat seat(s, frame, row, num, den, mirror);
    for (int oy = 0; oy < seat.dh; ++oy) {
        const int band = oy / kBandPx + phase;
        const int bend = (band & 1 ? kBendPx : -kBendPx) * amount / 255;
        // Walk away from the side being read, so every read is of the scene and never of
        // a pixel this pass already wrote.
        const int step = bend > 0 ? 1 : -1;
        const int ox0 = step > 0 ? 0 : seat.dw - 1;
        for (int ox = ox0; ox >= 0 && ox < seat.dw; ox += step) {
            if (!seat.inside(ox, oy)) continue;
            const int x = destX + ox, y = destY + oy;
            const Rgb565 own = spriteColorAt(s, seat.srcX(ox), seat.srcY(oy));
            const Rgb565 behind = fb.get(x + bend, y);
            Rgb565 out = blend(own, behind, amount);
            if (seat.rim(ox, oy) && dissolveHash(ox * 7 + oy, phase) % kGlintEvery == 0)
                out = blend(out, glint, amount / 2);
            fb.set(x, y, out);
        }
    }
}

}  // namespace mal
