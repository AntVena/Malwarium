#include "core/render/scenes/draws.h"

#include "core/render/canvas.h"
#include "core/render/framebuffer.h"
#include "core/render/palette.h"

namespace mal {

namespace {

// THE LINE: the pass of a working kitchen, from the cook's side. Stainless has no colour of its
// own, so the room is the plain ramp, and the one tint is FRAG_HI at the burners, low enough to be
// warmth and not a hue. Indoors the horizon is the far wall, so the sky band is tile.
constexpr uint8_t kToneWall = 26;        // the backsplash, behind everything
constexpr uint8_t kToneGrout = 44;       // its tiling, which is the only thing making it a wall
constexpr uint8_t kToneHood = 52;        // the extraction hood hanging over the pass
constexpr uint8_t kToneHoodLip = 96;     // its lit lower edge
constexpr uint8_t kToneBaffle = 34;      // the filter baffles across its face
constexpr uint8_t kToneRail = 74;        // the ticket rail
constexpr uint8_t kToneTicket = 132;     // paper on it: the brightest wide thing here
constexpr uint8_t kTonePan = 84;         // hanging pans
constexpr uint8_t kTonePanLit = 134;     // the side of one facing the hood
constexpr uint8_t kToneRange = 46;       // the range front, under the pass
constexpr uint8_t kToneSteel = 72;       // the pass surface
constexpr uint8_t kToneSeam = 48;
constexpr uint8_t kToneEdge = 126;       // its lit near lip
constexpr uint8_t kToneBurner = 82;      // a ring with nothing on it
constexpr uint8_t kToneFlame = 190;      // ...and one alight
constexpr uint8_t kToneGlow = 52;        // the wash a lit ring throws on the range front

constexpr int kTileW = 16, kTileH = 12;

// Shallow, so the rows a screen writes up here still land on wall. The baffles are what make it an
// extraction hood and not a black bar.
constexpr int kHoodDepth = 14;
constexpr int kBafflePitch = 12;

constexpr int kRailDrop = 26;            // rows below the top of the canvas
struct Ticket { uint8_t x, w, h; };
constexpr Ticket kTickets[] = {
    {18, 9, 13}, {32, 7, 17}, {44, 9, 11}, {66, 8, 16},
    {120, 9, 12}, {134, 7, 18}, {146, 8, 12}, {184, 9, 15}, {198, 7, 11},
};

// To the sides, so the middle, where a screen puts its sprite, keeps the plainest wall.
struct Pan { uint8_t x, r; };
constexpr Pan kPans[] = {{86, 8}, {104, 6}, {170, 7}};
constexpr int kPanDropBelowRail = 22;

// Two of the four are alight at a time, and the pair walks along the line.
constexpr int kBurners = 4;
constexpr int kBurnerR = 9;
constexpr int kBurnerPeriod = 4;

void drawBacksplash(Framebuffer& fb, const SceneGround& g) {
    fb.fillRect(0, 0, kActiveW, g.horizonY, sceneTone(kToneWall));
    const Rgb565 grout = sceneTone(kToneGrout);
    for (int x = 0; x < kActiveW; x += kTileW) fb.fillRect(x, 0, 1, g.horizonY, grout);
    for (int y = kTileH; y < g.horizonY; y += kTileH) fb.fillRect(0, y, kActiveW, 1, grout);
}

// Its lower edge is lit, which is the light the pans' rims catch.
void drawHood(Framebuffer& fb) {
    fb.fillRect(0, 0, kActiveW, kHoodDepth, sceneTone(kToneHood));
    for (int x = 0; x < kActiveW; x += kBafflePitch)
        fb.fillRect(x, 3, 2, kHoodDepth - 5, sceneTone(kToneBaffle));
    fb.fillRect(0, kHoodDepth, kActiveW, 1, sceneTone(kToneHoodLip));
}

void drawTickets(Framebuffer& fb) {
    const Rgb565 rail = sceneTone(kToneRail);
    fb.fillRect(0, kRailDrop, kActiveW, 1, rail);
    for (const Ticket& t : kTickets) {
        fb.fillRect(t.x, kRailDrop - 2, 1, 3, rail);          // the clip
        fb.fillRect(t.x - t.w / 2, kRailDrop + 1, t.w, t.h, sceneTone(kToneTicket));
    }
}

// Without its lit rim a pan this size is a hole in the wall.
void drawPan(Framebuffer& fb, const Pan& p) {
    const Rgb565 pan = sceneTone(kTonePan);
    const Rgb565 rim = sceneTone(kTonePanLit);
    const int cy = kRailDrop + kPanDropBelowRail + p.r;
    for (int dy = -p.r + 1; dy < p.r; ++dy) {
        const int w = sceneDiscReach(p.r, dy);
        fb.fillRect(p.x - w, cy + dy, 2 * w, 1, pan);
        fb.fillRect(p.x - w, cy + dy, 1, 1, rim);
        fb.fillRect(p.x + w - 1, cy + dy, 1, 1, rim);
    }
    fb.fillRect(p.x - p.r + 1, cy - p.r + 1, 2 * p.r - 2, 1, rim);
    fb.fillRect(p.x - 1, cy - p.r - 5, 2, 5, pan);         // the handle, hung up
}

// A ring on the pass line, half as tall as wide, for the angle the floor is seen at.
void drawBurner(Framebuffer& fb, const SceneGround& g, int cx) {
    constexpr int kH = kBurnerR / 2;
    for (int dy = -kH; dy <= kH; ++dy) {
        int w = 0;
        while ((w + 1) * (w + 1) * kH * kH + dy * dy * kBurnerR * kBurnerR <=
               kBurnerR * kBurnerR * kH * kH)
            ++w;
        fb.fillRect(cx - w, g.horizonY - 3 + dy, 2 * w, 1, sceneTone(kToneBurner));
    }
}

// An arc of flame across a ring, and the warmth of it on the range front below.
void drawFlame(Framebuffer& fb, const SceneGround& g, int cx) {
    for (int k = -kBurnerR / 2; k <= kBurnerR / 2; ++k)
        fb.fillRect(cx + k, g.horizonY - 4 - (k * k) / (kBurnerR + 1), 1, 3,
                    sceneTint(kToneFlame, Pal::FRAG_HI));
    fb.fillRect(cx - kBurnerR, g.horizonY, 2 * kBurnerR, g.floorY - g.horizonY,
                sceneTint(kToneGlow, Pal::FRAG_HI));
}

}  // namespace

void drawTheLineScene(Framebuffer& fb, int beat, const SceneGround& g) {
    fb.clear(palColor(Pal::PAPER));
    drawBacksplash(fb, g);
    drawHood(fb);
    drawTickets(fb);
    for (const Pan& p : kPans) drawPan(fb, p);
    sceneMiddle(fb, g, kToneRange);
    for (int i = 0; i < kBurners; ++i) {
        const int cx = kActiveW * (2 * i + 1) / (2 * kBurners);
        drawBurner(fb, g, cx);
        if ((beat + i) % kBurnerPeriod < 2) drawFlame(fb, g, cx);
    }
    sceneFloor(fb, g, kToneSteel, kToneEdge);
    sceneFloorSeams(fb, g, /*seamPitch=*/38, kToneSeam);
}

}  // namespace mal
