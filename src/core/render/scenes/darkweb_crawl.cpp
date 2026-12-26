#include "core/render/scenes/draws.h"

#include <algorithm>
#include <cstdlib>
#include <iterator>

#include "core/render/canvas.h"
#include "core/render/framebuffer.h"
#include "core/render/palette.h"

namespace mal {

namespace {

// THE DARK WEB, TAKEN AT ITS WORD. Every thread the program followed is still open and
// leads out of one place, the machine room, so the place is a web with a lit doorway at its
// hub and nothing but dark between the threads. The dive's light falls from above; here it
// all comes from that one door behind the pet, and the threads fade as they leave it.
//
// The hub sits high and central, over a resting pet's head and between two fighters. What
// is worth looking at besides is in the margins: the signs hung on the outer threads, and
// whatever is watching.
constexpr uint8_t kToneFar = 14;        // the glow the door throws into the dark
constexpr uint8_t kToneNear = 8;
constexpr uint8_t kToneThreadIn = 104;  // a thread at the door...
constexpr uint8_t kToneThreadOut = 44;  // ...and where it leaves the canvas
constexpr uint8_t kToneCross = 40;
constexpr uint8_t kToneDoor = 136;
constexpr uint8_t kToneDoorway = 210;   // the lit gap down the middle of it
constexpr uint8_t kToneFrame = 84;
constexpr uint8_t kToneCrawler = 200;
constexpr uint8_t kToneCrawlerTail = 120;
constexpr uint8_t kToneSign = 52;
constexpr uint8_t kToneSignLip = 92;
constexpr uint8_t kToneGlyph = 8;
constexpr uint8_t kToneEye = 170;
constexpr uint8_t kToneFloor = 20;
constexpr uint8_t kToneFloorEdge = 88;
constexpr uint8_t kToneFloorThread = 50;

constexpr int kHubX = kActiveW / 2;
constexpr uint8_t kHubUp = 142;

constexpr int kGlowR[] = {74, 48};
constexpr int kDoorW = 9, kDoorH = 17, kDoorFrame = 2, kDoorGap = 3;

// Where each thread leaves the canvas, clockwise from the upper left: a column, and a row
// in 256ths of the way from the top to the floor.
struct ThreadEnd { int16_t x; int16_t down; };
constexpr ThreadEnd kThreads[] = {{0, 20},    {44, 0},     {104, 0},   {166, 0},
                                  {kActiveW, 34}, {kActiveW, 142}, {kActiveW, 236}, {176, 256},
                                  {122, 256}, {58, 256},   {0, 228},   {0, 118}};
constexpr int kThreadCount = static_cast<int>(std::size(kThreads));

// The rings strung between neighbouring threads, as 256ths of the way out, sagging back
// toward the hub in the middle of each span. That sag is what makes it a web.
constexpr int kRings[] = {58, 104, 160, 222};
constexpr int kRingSag = 24;    // 256ths of the way back in, at the middle of a span

// What crawls: a bright bead with a short tail, each on its own thread and `phase` along it.
struct Crawler { uint8_t thread, phase; };
constexpr Crawler kCrawlers[] = {{0, 0}, {3, 120}, {5, 60}, {7, 200}, {9, 30}, {11, 160}};
constexpr int kCrawlSpeed = 3;   // 256ths of a thread per beat
constexpr int kTailLen = 18;

// A sign hung in the dark, written in a hand nobody here reads: 5x5 marks, two to a sign.
struct Sign { uint8_t x, up, marks; };
constexpr Sign kSigns[] = {{14, 196, 0}, {190, 214, 2}, {8, 74, 4}, {196, 92, 1}};
constexpr int kSignW = 19, kSignH = 11, kSignDrop = 8;
constexpr int kMarkN = 5;
constexpr uint8_t kMarks[][kMarkN] = {
    {0b10001, 0b01010, 0b00100, 0b00100, 0b11111}, {0b11111, 0b00000, 0b01110, 0b01010, 0b01110},
    {0b00100, 0b01110, 0b10101, 0b00100, 0b11011}, {0b11111, 0b10001, 0b10101, 0b10000, 0b11110},
    {0b01010, 0b11111, 0b01010, 0b10001, 0b01110}, {0b10101, 0b10101, 0b11111, 0b00100, 0b01110}};
constexpr int kMarkCount = static_cast<int>(std::size(kMarks));

// Pairs of eyes in the dark between the threads, each shut for a few beats of its own cycle.
struct Eyes { uint8_t x, up, gap, phase; };
constexpr Eyes kEyes[] = {{52, 168, 4, 0}, {162, 176, 5, 17}, {36, 48, 5, 31}, {182, 44, 4, 9},
                          {74, 226, 3, 24}};
constexpr int kBlinkCycle = 40, kBlinkShut = 5;

struct Point { int x, y; };

// The point `t` 256ths of the way out along thread `i`.
Point along(const SceneGround& g, int hubY, int i, int t) {
    const ThreadEnd& e = kThreads[i];
    const int endY = g.floorY * e.down / 256;
    return {kHubX + (e.x - kHubX) * t / 256, hubY + (endY - hubY) * t / 256};
}

void line(Framebuffer& fb, Point a, Point b, Rgb565 c) {
    const int n = std::max({std::abs(b.x - a.x), std::abs(b.y - a.y), 1});
    for (int k = 0; k <= n; ++k)
        fb.fillRect(a.x + (b.x - a.x) * k / n, a.y + (b.y - a.y) * k / n, 1, 1, c);
}

void sign(Framebuffer& fb, const SceneGround& g, const Sign& s) {
    const int y = sceneSkyY(g, s.up);
    fb.fillRect(s.x + 3, y - kSignDrop, 1, kSignDrop, sceneTone(kToneCross));
    fb.fillRect(s.x + kSignW - 4, y - kSignDrop, 1, kSignDrop, sceneTone(kToneCross));
    fb.fillRect(s.x, y, kSignW, kSignH, sceneTone(kToneSign));
    fb.fillRect(s.x, y, kSignW, 1, sceneTone(kToneSignLip));
    for (int m = 0; m < 2; ++m)
        for (int r = 0; r < kMarkN; ++r)
            for (int c = 0; c < kMarkN; ++c)
                if (kMarks[(s.marks + m) % kMarkCount][r] >> (kMarkN - 1 - c) & 1)
                    fb.fillRect(s.x + 3 + m * (kMarkN + 3) + c, y + 3 + r, 1, 1,
                                sceneTone(kToneGlyph));
}

}  // namespace

void drawDarkWebCrawlScene(Framebuffer& fb, int beat, const SceneGround& g) {
    fb.clear(palColor(Pal::PAPER));
    const int hubY = sceneSkyY(g, kHubUp);

    sceneDisc(fb, kHubX, hubY, kGlowR[0], kToneNear);
    sceneDisc(fb, kHubX, hubY, kGlowR[1], kToneFar);

    // The web: rings first, so the threads they hang on cross over them.
    const Rgb565 cross = sceneTone(kToneCross);
    for (const int ring : kRings)
        for (int i = 0; i < kThreadCount; ++i) {
            const int j = (i + 1) % kThreadCount;
            const Point a = along(g, hubY, i, ring), b = along(g, hubY, j, ring);
            const Point ma = along(g, hubY, i, ring - kRingSag);
            const Point mb = along(g, hubY, j, ring - kRingSag);
            const Point mid = {(ma.x + mb.x) / 2, (ma.y + mb.y) / 2};
            line(fb, a, mid, cross);
            line(fb, mid, b, cross);
        }
    constexpr int kFade = 4;   // steps a thread darkens in on its way out
    for (int i = 0; i < kThreadCount; ++i)
        for (int s = 0; s < kFade; ++s)
            line(fb, along(g, hubY, i, 256 * s / kFade), along(g, hubY, i, 256 * (s + 1) / kFade),
                 sceneTone(static_cast<uint8_t>(
                     kToneThreadIn - (kToneThreadIn - kToneThreadOut) * s / (kFade - 1))));

    for (const Sign& s : kSigns) sign(fb, g, s);

    for (const Eyes& e : kEyes) {
        if ((beat + e.phase) % kBlinkCycle < kBlinkShut) continue;
        const int y = sceneSkyY(g, e.up);
        fb.fillRect(e.x, y, 2, 2, sceneTone(kToneEye));
        fb.fillRect(e.x + 2 + e.gap, y, 2, 2, sceneTone(kToneEye));
    }

    for (const Crawler& c : kCrawlers) {
        const int t = (c.phase + beat * kCrawlSpeed) % 256;
        const Point head = along(g, hubY, c.thread, t);
        line(fb, along(g, hubY, c.thread, std::max(0, t - kTailLen)), head,
             sceneTone(kToneCrawlerTail));
        fb.fillRect(head.x - 1, head.y - 1, 3, 3, sceneTone(kToneCrawler));
    }

    // The door back to the machine room, standing open at the hub.
    const int doorX = kHubX - kDoorW / 2, doorY = hubY - kDoorH / 2;
    fb.fillRect(doorX - kDoorFrame, doorY - kDoorFrame, kDoorW + 2 * kDoorFrame,
                kDoorH + kDoorFrame, sceneTone(kToneFrame));
    fb.fillRect(doorX, doorY, kDoorW, kDoorH, sceneTone(kToneDoor));
    fb.fillRect(kHubX - kDoorGap / 2, doorY, kDoorGap, kDoorH, sceneTone(kToneDoorway));

    // What the pet stands on: more of the same web, seen edge on and running away from it.
    sceneFloor(fb, g, kToneFloor, kToneFloorEdge);
    sceneGrid(fb, g, /*cols=*/9, /*phase=*/0, kToneFloorThread);
}

}  // namespace mal
