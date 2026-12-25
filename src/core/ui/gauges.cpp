#include "core/ui/gauges.h"

#include <algorithm>

#include "core/model/lcg.h"
#include "core/render/ascii.h"
#include "core/render/font.h"
#include "core/render/framebuffer.h"
#include "core/render/palette.h"
#include "core/ui/widgets.h"   // strokeRect
#include "tunables.h"

namespace mal {

namespace {

Rgb565 zoneColor(Zone z) {
    switch (z) {
        case Zone::Ok: return palColor(Pal::CALM);
        case Zone::Caution: return palColor(Pal::WARN);
        case Zone::Critical: return palColor(Pal::HOT);
    }
    return palColor(Pal::CALM);
}

// Dim an RGB565 toward black for the Critical "off" pulse phase.
Rgb565 dim(Rgb565 c, int pct) {
    return rgb565(static_cast<uint8_t>(r8(c) * pct / 100),
                  static_cast<uint8_t>(g8(c) * pct / 100),
                  static_cast<uint8_t>(b8(c) * pct / 100));
}

} // namespace

int fragDitherPattern(bool lit[9], int draws, uint32_t seed) {
    for (int j = 0; j < 9; ++j) lit[j] = false;
    uint32_t s = seed;
    int distinct = 0;
    for (int k = 0; k < draws; ++k) {
        const int idx = static_cast<int>(lcgAdvance(s) % 9u);
        if (!lit[idx]) ++distinct;
        lit[idx] = true;
    }
    return draws - distinct;      // collisions -> spillover debt
}

void drawSubGrid(Framebuffer& fb, int x, int y, int w, int h, const bool lit[9],
                 Rgb565 c) {
    const int sw = w / 3;
    const int sh = h / 3;
    for (int j = 0; j < 9; ++j) {
        if (!lit[j]) continue;
        const int row = j / 3, col = j % 3;
        const int sx = x + col * sw;
        const int sy = y + row * sh;
        const int fw = (col == 2) ? (w - col * sw) : sw;  // absorb rounding at the far edge
        const int fh = (row == 2) ? (h - row * sh) : sh;
        fb.fillRect(sx, sy, fw, fh, c);
    }
}

void drawGauge(Framebuffer& fb, const Rect& box, const GaugeReading& reading, int beat) {
    const auto [x, y, w, h] = box;
    const auto [value, zone, ink, pulse] = reading;
    const int cells = 10;
    // 10% a cell, rounded down, and a value with anything left keeps one: an empty gauge has
    // to mean empty, and a Critical one needs a lit cell to pulse. Fragmentation's frontier
    // says its own last few.
    const bool sliver = value > 0 && value < 10 && ink != GaugeInk::FragRamp;
    const int full = sliver ? 1 : value / 10;
    const int cellW = w / cells;
    const Rgb565 dimCol = palColor(Pal::INK_DIM);
    const bool pulseDown = (zone == Zone::Critical) && pulse == PulsePhase::Dim;

    // Fragmentation's glitchy frontier (note in gauges.h): the leftover
    // value%10 breaks the next cell into a 3x3 roll instead of just dropping
    // it, and a roll collision "debt" can punch a few holes in the previous
    // solid cell so the corruption edge bleeds backward.
    bool frontierLit[9] = {};
    bool bleedHoles[9] = {};
    bool hasFrontier = false;
    bool hasBleed = false;
    if (ink == GaugeInk::FragRamp) {
        const int frac10 = value - full * 10;   // 0..9 leftover within the frontier cell
        if (frac10 > 0) {
            hasFrontier = true;
            const int draws = (frac10 * 9 + 5) / 10;  // round frac10/10 * 9 sub-cells
            const uint32_t s1 = static_cast<uint32_t>(beat) * 977u + 101u +
                                static_cast<uint32_t>(value) * 7u + 1u;
            const int debt = fragDitherPattern(frontierLit, draws, s1);
            if (debt > 0 && full - 1 >= 0) {
                hasBleed = true;
                uint32_t s2 = static_cast<uint32_t>(beat) * 131u + 202u +
                              static_cast<uint32_t>(value) * 13u + 1u;
                for (int k = 0; k < debt; ++k)
                    bleedHoles[lcgAdvance(s2) % 9u] = true;
            }
        }
    }

    for (int i = 0; i < cells; ++i) {
        const int cx = x + i * cellW;
        const int iw = cellW - 1;          // 1px gap keeps cells crisp upscaled
        Rgb565 c = ink == GaugeInk::FragRamp ? fragRamp(static_cast<float>(i) / (cells - 1))
                   : ink == GaugeInk::Neutral ? palColor(Pal::INK)
                                              : zoneColor(zone);
        if (pulseDown) c = dim(c, 45);

        if (hasBleed && i == full - 1) {
            bool keep[9];
            for (int j = 0; j < 9; ++j) keep[j] = !bleedHoles[j];
            drawSubGrid(fb, cx, y, iw, h, keep, c);
        } else if (hasFrontier && i == full) {
            drawSubGrid(fb, cx, y, iw, h, frontierLit, c);
        } else if (i < full) {
            fb.fillRect(cx, y, iw, h, c);
        } else {
            // Empty cell: thin outline so the count reads without colour.
            strokeRect(fb, {cx, y, iw, h}, 1, dimCol);
        }
    }
}

void drawCarePips(Framebuffer& fb, int x, int y, int mistakes, PulsePhase pulse) {
    const int pip = 9, gap = 3;
    const Rgb565 calm = palColor(Pal::CALM);
    const Rgb565 hot = palColor(Pal::HOT);
    const Rgb565 dimCol = palColor(Pal::INK_DIM);
    const bool dying = mistakes >= kCareDying;

    int cx = x;
    for (int i = 0; i < 5; ++i) {
        if (i == kCareGoodMax) {           // gate divider between Good and Bad
            fb.fillRect(cx, y - 1, 1, pip + 2, palColor(Pal::INK));
            cx += gap + 1;
        }
        const bool filled = i < mistakes;
        Rgb565 c = dimCol;
        if (filled) {
            c = (i < kCareGoodMax) ? calm : hot;
            if (dying && pulse == PulsePhase::Dim) c = dim(c, 50);
        }
        if (filled) {
            fb.fillRect(cx, y, pip, pip, c);
        } else {                            // empty pip: outline (shape carries it)
            strokeRect(fb, {cx, y, pip, pip}, 1, c);
        }
        cx += pip + gap;
    }
}

int barFillW(const Rect& bar, float t) {
    return static_cast<int>((bar.w - 2) * std::min(1.0f, std::max(0.0f, t)));
}

void drawProgressBar(Framebuffer& fb, const Rect& bar, float t, Rgb565 c) {
    // Outline frame: the empty track stays readable in grayscale.
    strokeRect(fb, bar, 1, palColor(Pal::INK_DIM));
    // Fill from the left, inset 1px inside the frame.
    const int fillW = barFillW(bar, t);
    if (fillW > 0) fb.fillRect(bar.x + 1, bar.y + 1, fillW, bar.h - 2, c);
}

void drawChurningBar(Framebuffer& fb, const Rect& bar, float t, Rgb565 c, int beat) {
    drawProgressBar(fb, bar, t, c);
    const int fillW = barFillW(bar, t);
    const int churnW = std::min(fillW, 6);
    const int edgeX = bar.x + 1 + fillW - churnW;
    const Rgb565 fleck = palColor(Pal::INK);
    uint32_t s = static_cast<uint32_t>(beat) * 733u + 91u + static_cast<uint32_t>(bar.x) * 17u + 1u;
    for (int cy = 0; cy < bar.h - 2; ++cy)
        for (int cx = 0; cx < churnW; ++cx)
            if ((lcgAdvance(s) & 1u) != 0u) fb.set(edgeX + cx, bar.y + 1 + cy, fleck);
}

void drawStageIndicator(Framebuffer& fb, int x, int y, int w, Stage current) {
    // The current node's label is the stage SPELLED OUT, in the accent: this is where
    // STAT names the stage, so the header row above it doesn't have to and the pet's
    // own name gets that column back. Only the current node is labelled, so the four
    // words never have to fit side by side; the widest of them ("BOOT SECTOR", under
    // the leftmost node) clears the row on its own.
    const int cur = stageIndex(current);
    const int node = 7;
    const int step = w / 4;
    for (int i = 0; i < 4; ++i) {
        const int nx = x + i * step;
        Rgb565 c = (i <= cur) ? palColor(Pal::INK) : palColor(Pal::INK_DIM);
        if (i < 3)  // connector
            fb.fillRect(nx + node, y + node / 2, step - node, 1,
                        palColor(Pal::INK_DIM));
        if (i == cur) {  // current: accent box + label
            fb.fillRect(nx - 1, y - 1, node + 2, node + 2, palColor(Pal::ACCENT));
            fb.fillRect(nx, y, node, node, c);
            char label[16];
            asciiUpperCopy(label, sizeof(label), stageName(current));
            drawText(fb, nx, y + node + 2, label, palColor(Pal::ACCENT));
        } else {
            fb.fillRect(nx, y, node, node, c);
        }
    }
}

void drawDifficultyPips(Framebuffer& fb, int x, int y, int filled, int total) {
    for (int i = 0; i < total; ++i) {
        const int cx = x + i * 8 + 2;
        const bool lit = i < filled;
        const Rgb565 ink = palColor(lit ? Pal::ACCENT : Pal::TRACK);
        for (int r = 0; r < 5; ++r) {
            const int half = r < 3 ? r : 4 - r;
            fb.fillRect(cx - half, y + r, 2 * half + 1, 1, ink);
            if (!lit && half > 0)
                fb.fillRect(cx - half + 1, y + r, 2 * half - 1, 1, palColor(Pal::PAPER));
        }
    }
}

}  // namespace mal
