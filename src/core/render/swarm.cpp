#include "core/render/swarm.h"

#include "core/render/framebuffer.h"

namespace mal {
namespace {

// Headings are in 1/16 px a step (kFlockShift, core/model/flock.h).
constexpr int kVelShift = 4;

// Px. Any longer and a fast flock is lines and not marks.
constexpr int kStreakMax = 3;

// Nothing is opaque, or it reads as a hole in the backdrop. The fringe is close behind the core:
// any fainter and nobody sees it, which leaves bright dots and no creature.
constexpr uint8_t kCoreAlpha = 240;
constexpr uint8_t kFringeAlpha = 132;

// The wash around a body mark, as a share of its alpha, so near ones run together. The fringe has
// none: the edge has to stay granular.
constexpr int kHaloNum = 1, kHaloDen = 3;

// THE MESH: threads between near marks. Two dozen marks alone read as stars, and a guardian is
// what has been watching a network. The cap keeps a tight knot as cheap to draw as a loose cloud.
constexpr int kLinkR = 15;
constexpr int kLinkPerMark = 4;
constexpr uint8_t kLinkAlpha = 118;

int absv(int v) { return v < 0 ? -v : v; }
int chebyshev(int dx, int dy) { const int a = absv(dx), b = absv(dy); return a > b ? a : b; }

uint8_t lerpAlpha(uint8_t from, uint8_t to, int num, int den) {
    if (num >= den) return to;
    return static_cast<uint8_t>(from + (to - from) * num / den);
}

// Nothing else on the device draws a diagonal, so this is not on Framebuffer.
void blendLine(Framebuffer& fb, int x0, int y0, int x1, int y1, Rgb565 c, uint8_t a) {
    int dx = absv(x1 - x0), dy = -absv(y1 - y0);
    const int sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1;
    int err = dx + dy;
    for (;;) {
        fb.blendPixel(x0, y0, c, a);
        if (x0 == x1 && y0 == y1) return;
        const int e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
}

}  // namespace

void drawSwarm(Framebuffer& fb, const SwarmView& v, const Rect& cell, SwarmInk ink) {
    const auto [x, y, w, h] = cell;
    const auto [core, fringe] = ink;

    // The model keeps marks inside, and a streak reaches past its mark.
    fb.setClip(x, y, w, h);

    // Twice the mean spread, so about half the flock is core. Never 0, for one drawn to a point.
    const int bodyR = (v.spread > 1 ? v.spread : 1) * 2;
    const int n = v.n;
    // 0 at the centre, bodyR at the edge.
    const auto outOf = [&v](const SwarmMark& m) { return chebyshev(m.x - v.cx, m.y - v.cy); };
    const auto inside = [&](const SwarmMark& m) { return outOf(m) * 2 < bodyR; };

    for (int i = 0; i < n; ++i) {
        int opened = 0;
        for (int j = i + 1; j < n && opened < kLinkPerMark; ++j) {
            const int dx = v.marks[j].x - v.marks[i].x;
            const int dy = v.marks[j].y - v.marks[i].y;
            const int d = chebyshev(dx, dy);
            if (d > kLinkR) continue;
            ++opened;
            // Fading to nothing at the reach, so the reach has no visible edge.
            const uint8_t la = static_cast<uint8_t>(kLinkAlpha * (kLinkR - d) / kLinkR);
            // Bright only inside the body, or it grows a halo of spokes.
            const bool bothIn = inside(v.marks[i]) && inside(v.marks[j]);
            blendLine(fb, x + v.marks[i].x, y + v.marks[i].y,
                      x + v.marks[j].x, y + v.marks[j].y, bothIn ? core : fringe, la);
        }
    }

    for (int i = 0; i < n; ++i) {
        const SwarmMark& m = v.marks[i];
        const int px = x + m.x;
        const int py = y + m.y;

        const bool inBody = inside(m);
        const uint8_t a = lerpAlpha(kCoreAlpha, kFringeAlpha, outOf(m), bodyR);
        const Rgb565 c = inBody ? core : fringe;

        // Bigger in the body, so it still has a middle in grayscale.
        fb.blendPixel(px, py, c, a);
        if (inBody) {
            fb.blendPixel(px + 1, py, c, a);
            fb.blendPixel(px, py + 1, c, a);
            fb.blendPixel(px + 1, py + 1, c, a);
            const uint8_t ha = static_cast<uint8_t>(a * kHaloNum / kHaloDen);
            fb.blendPixel(px - 1, py, c, ha);
            fb.blendPixel(px + 2, py, c, ha);
            fb.blendPixel(px - 1, py + 1, c, ha);
            fb.blendPixel(px + 2, py + 1, c, ha);
            fb.blendPixel(px, py - 1, c, ha);
            fb.blendPixel(px + 1, py - 1, c, ha);
            fb.blendPixel(px, py + 2, c, ha);
            fb.blendPixel(px + 1, py + 2, c, ha);
        }

        // Behind it, as long as it is fast: the mood shows in the strokes first.
        const int speed = chebyshev(m.vx, m.vy);
        int tail = speed >> kVelShift;
        if (tail > kStreakMax) tail = kStreakMax;
        for (int s = 1; s <= tail; ++s) {
            const int tx = px - (m.vx * s) / (1 << kVelShift);
            const int ty = py - (m.vy * s) / (1 << kVelShift);
            fb.blendPixel(tx, ty, c, static_cast<uint8_t>(a / (s + 1)));
        }
    }

    fb.clearClip();
}

}  // namespace mal
