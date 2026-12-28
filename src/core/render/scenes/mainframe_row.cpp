#include "core/render/scenes/draws.h"

#include "core/render/canvas.h"
#include "core/render/framebuffer.h"
#include "core/render/palette.h"

namespace mal {

namespace {

// A DATACENTRE AISLE: a corridor of identical dark faces with lights on them, all of it
// perspective and blinking. A cabinet is placed by the row where it MEETS THE FLOOR, and how far
// that is from the horizon scales everything else about it.
constexpr uint8_t kToneFar = 20;       // the dark at the end of the aisle
constexpr uint8_t kToneFace = 60;      // a cabinet face
constexpr uint8_t kToneEdge = 108;     // the lit leading edge of one
constexpr uint8_t kToneLed = 205;
constexpr uint8_t kToneLedOff = 42;
constexpr uint8_t kToneTile = 70;
constexpr uint8_t kToneSeam = 46;
constexpr uint8_t kToneLip = 128;
constexpr uint8_t kToneCeiling = 40;   // faint: a screen's copy sits on it

// The walkway at the foot of the canvas, wide because the middle is where a screen draws, and the
// ranks along it, as many as read before they merge into one wall.
constexpr int kAisleHalf = 54;
constexpr int kRanks = 6;
constexpr int kCabH = 96;              // the nearest cabinet's

// The lamps blink on a pattern off the beat and the rank.
constexpr int kLedRows = 4;
constexpr int kLedPeriod = 7;
constexpr int kLedDuty = 3;

void drawWalkway(Framebuffer& fb, const SceneGround& g) {
    fb.fillRect(0, g.horizonY, kActiveW, kActiveH - g.horizonY, sceneTone(kToneFar));
    sceneFloor(fb, g, kToneTile, kToneLip);
    sceneFloorSeams(fb, g, /*seamPitch=*/28, kToneSeam);
    for (int y = g.floorY + 14; y < kActiveH; y += 14)
        fb.fillRect(0, y, kActiveW, 1, sceneTone(kToneSeam));
}

// Two lines from the top corners to the vanishing point: a filled ceiling would be the upper half
// of the panel, behind whatever a screen writes there.
void drawCeiling(Framebuffer& fb, const SceneGround& g) {
    for (int y = 0; y + 1 < g.horizonY; ++y) {
        const int a = kActiveW * y / (2 * g.horizonY);
        const int b = kActiveW * (y + 1) / (2 * g.horizonY);
        fb.fillRect(a, y, b - a + 1, 1, sceneTone(kToneCeiling));
        fb.fillRect(kActiveW - b - 1, y, b - a + 1, 1, sceneTone(kToneCeiling));
    }
}

// The cabinet of one rank on one `side` of the aisle, -1 or 1.
void drawCabinet(Framebuffer& fb, const SceneGround& g, int rank, int side, int beat) {
    const int span = kActiveH - g.horizonY;
    const int near = span * (kRanks - rank) / kRanks;   // of span
    const int foot = g.horizonY + near;
    const int h = kCabH * near / span, top = foot - h;
    const int inner = sceneConverge(g, kActiveW / 2 + side * kAisleHalf, foot);
    fb.fillRect(side < 0 ? 0 : inner, top, side < 0 ? inner : kActiveW - inner, h,
                sceneTone(kToneFace));
    fb.fillRect(inner, top, 1, h, sceneTone(kToneEdge));

    if (h <= 6) return;   // too far off to show a lamp
    const int lamp = h > kCabH / 2 ? 2 : 1;
    for (int i = 0; i < kLedRows; ++i) {
        const bool lit = (beat + rank * 3 + i * 5) % kLedPeriod < kLedDuty;
        fb.fillRect(inner + side * (4 + lamp), top + (i + 1) * h / (kLedRows + 1), lamp, lamp,
                    sceneTone(lit ? kToneLed : kToneLedOff));
    }
}

}  // namespace

void drawMainframeRowScene(Framebuffer& fb, int beat, const SceneGround& g) {
    fb.clear(palColor(Pal::PAPER));
    drawWalkway(fb, g);
    drawCeiling(fb, g);
    for (int rank = kRanks - 1; rank >= 0; --rank)   // far to near
        for (const int side : {-1, 1}) drawCabinet(fb, g, rank, side, beat);
}

}  // namespace mal
