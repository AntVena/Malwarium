#include "core/ui/widgets.h"

#include <algorithm>
#include <cstdio>

#include "tunables.h"
#include "core/render/ascii.h"
#include "core/render/canvas.h"
#include "core/render/font.h"
#include "core/render/framebuffer.h"
#include "core/render/palette.h"
#include "core/ui/layout.h"
#include "core/model/lcg.h"
#include "generated/assets.h"

namespace mal {

void drawHeaderBand(Framebuffer& fb, const char* title, const char* right,
                    Rgb565 rightColor, Rgb565 titleColor) {
    fb.clear(palColor(Pal::PAPER));
    drawHeaderBandOver(fb, title, right, rightColor, titleColor);
}

void drawHeaderBandOver(Framebuffer& fb, const char* title, const char* right,
                        Rgb565 rightColor, Rgb565 titleColor) {
    // The band's title is the one piece of copy that says where you are, so it
    // carries the bold cut and nothing else on the screen does. Same cell and
    // advance as the regular face (font_glyphs.h), so the band does not move.
    drawText(fb, kMargin, kTitleY, title, titleColor, 1, FontFace::Bold);
    if (right && right[0])
        drawText(fb, kActiveW - kMargin - textWidth(right), kTitleY, right,
                 rightColor);
    fb.fillRect(0, kHeaderRule, kActiveW, 1, palColor(Pal::TRACK));
}

void drawTextMarquee(Framebuffer& fb, int x, int y, int w, const char* s,
                     Rgb565 color, int beat, Overflow mode, FontFace face) {
    const int overflow = textWidth(s) - w;
    if (overflow <= 0) { drawText(fb, x, y, s, color, 1, face); return; }

    if (mode == Overflow::Clip) {
        // Whole characters up to the last cell, then the ellipsis in that cell.
        const int shown = (w / kFontAdvance - 1) * kFontAdvance;
        if (shown > 0) {
            fb.setClip(x, y, shown, kFontH);
            drawText(fb, x, y, s, color, 1, face);
            fb.clearClip();
        }
        const int dotsX = x + (shown > 0 ? shown : 0) + 1;
        for (int i = 0; i < 3; ++i) fb.fillRect(dotsX + i * 2, y + kFontH - 1, 1, 1, color);
        return;
    }

    // Beats, not milliseconds: this rides the same heartbeat as the pet's wander and
    // the carousel's spin, so the whole screen moves on one clock. The two rates are in
    // widgets.h, because a caller that must hold a line on screen until it has finished
    // travelling has to read them (marqueeCycleBeats).
    const int travel = (overflow + kMarqueePxPerBeat - 1) / kMarqueePxPerBeat;
    const int phase = beat % (2 * kMarqueeHoldBeats + travel);
    int offset = 0;
    if (phase >= kMarqueeHoldBeats) offset = (phase - kMarqueeHoldBeats) * kMarqueePxPerBeat;
    if (offset > overflow) offset = overflow;   // the hold at the tail

    fb.setClip(x, y, w, kFontH);
    drawText(fb, x - offset, y, s, color, 1, face);
    fb.clearClip();
}

const SpriteData& teamGlyph(CrewTeam team) {
    return team == CrewTeam::Red ? ASSET_ICON_TEAM_RED : ASSET_ICON_TEAM_BLUE;
}

int marqueeCycleBeats(const char* s, int w) {
    const int overflow = (s && s[0]) ? textWidth(s) - w : 0;
    if (overflow <= 0) return 2 * kMarqueeHoldBeats;
    const int travel = (overflow + kMarqueePxPerBeat - 1) / kMarqueePxPerBeat;
    return 2 * kMarqueeHoldBeats + travel;
}

void drawLabelValueIn(Framebuffer& fb, int x, int y, int right, InkedText label,
                      InkedText value, int beat, Overflow overflow, FontFace face) {
    int room = right - x;
    if (value.text && value.text[0]) {
        const int vx = right - textWidth(value.text);
        drawText(fb, vx, y, value.text, value.color);
        room = vx - kMargin - x;          // a margin's gap between the two
    }
    if (room > 0)
        drawTextMarquee(fb, x, y, room, label.text, label.color, beat, overflow, face);
}

void drawLabelValue(Framebuffer& fb, int x, int y, InkedText label, InkedText value, int beat,
                    Overflow overflow) {
    drawLabelValueIn(fb, x, y, kActiveW - kMargin, label, value, beat, overflow);
}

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

void drawGauge(Framebuffer& fb, const GaugeBox& box, const GaugeReading& reading, int beat) {
    const auto [x, y, w, h] = box;
    const auto [value, zone, ink, pulse] = reading;
    const int cells = 10;
    const int full = value / 10;           // floor: 10 solid cells = 10% each
    const int cellW = w / cells;
    const Rgb565 dimCol = palColor(Pal::INK_DIM);
    const bool pulseDown = (zone == Zone::Critical) && pulse == PulsePhase::Dim;

    // Fragmentation's glitchy frontier (note in widgets.h): the leftover
    // value%10 breaks the next cell into a 3x3 roll instead of just dropping
    // it, and a roll collision "debt" can punch a few holes in the previous
    // solid cell so the corruption edge bleeds backward.
    bool frontierLit[9] = {};
    bool bleedHoles[9] = {};
    bool hasFrontier = false;
    bool hasBleed = false;
    if (ink == GaugeInk::FragRamp) {
        const int frac10 = value - full * 10;   // 0..9 leftover within the frontier cell
        if (frac10 > 0 && full < cells) {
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
            strokeRect(fb, cx, y, iw, h, 1, dimCol);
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
            if (dying && pulse == PulsePhase::Dim) c = rgb565(r8(c) / 2, g8(c) / 2, b8(c) / 2);
        }
        if (filled) {
            fb.fillRect(cx, y, pip, pip, c);
        } else {                            // empty pip: outline (shape carries it)
            strokeRect(fb, cx, y, pip, pip, 1, c);
        }
        cx += pip + gap;
    }
}

void drawProgressBar(Framebuffer& fb, int x, int y, int w, int h, float t,
                     Rgb565 c, BarEdge edge, int beat) {
    if (t < 0) t = 0;
    if (t > 1) t = 1;
    const Rgb565 frame = palColor(Pal::INK_DIM);
    // Outline frame: the empty track stays readable in grayscale.
    strokeRect(fb, x, y, w, h, 1, frame);
    // Fill from the left, inset 1px inside the frame.
    const int fillW = static_cast<int>((w - 2) * t);
    if (fillW > 0) fb.fillRect(x + 1, y + 1, fillW, h - 2, c);

    // Overflow churn: the same "value can't fit past its own cap" cue as the
    // Fragmentation frontier glitch (drawGauge above). A seeded dither of ink
    // flecks at the fill's leading edge, reseeded per `beat` so it shimmers in
    // place rather than animating a fill level the bar has no room to show.
    if (edge == BarEdge::Churn && fillW > 0) {
        const int innerH = h - 2;
        const int churnW = fillW < 6 ? fillW : 6;
        const Rgb565 fleck = palColor(Pal::INK);
        const int edgeX = x + 1 + fillW - churnW;
        uint32_t s = static_cast<uint32_t>(beat) * 733u + 91u +
                     static_cast<uint32_t>(x) * 17u + 1u;
        for (int cy = 0; cy < innerH; ++cy) {
            for (int cx = 0; cx < churnW; ++cx) {
                if ((lcgAdvance(s) & 1u) != 0u)
                    fb.set(edgeX + cx, y + 1 + cy, fleck);
            }
        }
    }
}

void drawScrollbar(Framebuffer& fb, int trackTop, int trackH, int total, int scrollTop,
                   int visible) {
    if (total <= visible) return;
    const int barX = kActiveW - 3;
    fb.fillRect(barX, trackTop, 2, trackH, palColor(Pal::TRACK));
    const int thumbH = std::max(8, trackH * visible / total);
    const int thumbY = trackTop + trackH * scrollTop / total;
    fb.fillRect(barX, thumbY, 2, thumbH, palColor(Pal::INK_DIM));
}

void drawRowCursor(Framebuffer& fb, int x, int y, Rgb565 c) {
    for (int row = 0; row < 7; ++row) {
        const int w = (row <= 3 ? row : 6 - row) + 1;  // 1,2,3,4,3,2,1
        fb.fillRect(x, y + row, w, 1, c);
    }
}

void strokeRect(Framebuffer& fb, int x, int y, int w, int h, int t, Rgb565 c) {
    fb.fillRect(x, y, w, t, c);
    fb.fillRect(x, y + h - t, w, t, c);
    fb.fillRect(x, y, t, h, c);
    fb.fillRect(x + w - t, y, t, h, c);
}

void drawTextCentered(Framebuffer& fb, int y, const char* s, Rgb565 c, int scale) {
    if (!s || !s[0]) return;
    drawText(fb, (kActiveW - textWidth(s, scale)) / 2, y, s, c, scale);
}

void drawIconRow(Framebuffer& fb, int y, RowFocus focus, const SpriteData* icon,
                 const char* label, InkedText status, int beat) {
    constexpr int kIconX = 16, kLabelX = 40;
    if (focus == RowFocus::Focused) drawRowSelection(fb, y, kRowH);
    if (icon) drawSprite(fb, *icon, 0, kIconX, y + (kRowH - kRowIcon) / 2);
    const int textY = y + (kRowH - kFontH) / 2;
    int labelRight = kActiveW - kMargin;
    if (status.text) {
        const int statusX = labelRight - textWidth(status.text);
        drawText(fb, statusX, textY, status.text, status.color);
        labelRight = statusX - kMargin;
    }
    drawTextMarquee(fb, kLabelX, textY, labelRight - kLabelX, label, palColor(Pal::INK), beat,
                    scrollWhen(focus));
}

void drawHeadingRule(Framebuffer& fb, int labelY) {
    fb.fillRect(kMargin, labelY + kFontH + 2, kActiveW - 2 * kMargin - 4, 1,
                palColor(Pal::TRACK));
}

void drawRowSelection(Framebuffer& fb, int rowY, int rowH) {
    fb.fillRect(4, rowY + 2, kActiveW - 8, rowH - 4, palColor(Pal::TRACK));
    drawRowCursor(fb, 8, rowY + (rowH - 7) / 2, palColor(Pal::ACCENT));
}

void drawCancelConfirm(Framebuffer& fb, int y, int choice) {
    const int cancelX = 24, confirmX = 120;
    drawRowCursor(fb, (choice == 0 ? cancelX : confirmX) - 12, y, palColor(Pal::ACCENT));
    drawText(fb, cancelX, y, "CANCEL",
             choice == 0 ? palColor(Pal::ACCENT) : palColor(Pal::INK));
    drawText(fb, confirmX, y, "CONFIRM",
             choice == 1 ? palColor(Pal::ACCENT) : palColor(Pal::INK));
}

void drawHintBand(Framebuffer& fb, const char* hint) {
    fb.fillRect(0, kActiveH - kHintBandH, kActiveW, kHintBandH, palColor(Pal::TRACK));
    // Centred, but never started left of the canvas: a hint wider than 224px would
    // otherwise be cut at BOTH ends, and the leading character is a button letter.
    // The one part of the line a player cannot infer. Clamping trades that for a lost
    // tail. tools/check_hint_bands.py is what keeps it from coming up.
    const int x = (kActiveW - textWidth(hint)) / 2;
    drawText(fb, x < 0 ? 0 : x, kActiveH - kHintBandH + 4, hint, palColor(Pal::INK));
}

void drawHackerHint(Framebuffer& fb, const char* secondary, const char* primary,
                    VerbState state) {
    const int textY = kHackerHintRuleY + 6;
    fb.fillRect(0, kHackerHintRuleY, kActiveW, 1, palColor(Pal::TRACK));
    if (secondary && secondary[0])
        drawText(fb, kMargin, textY, secondary, palColor(Pal::INK_DIM));
    drawText(fb, kActiveW - kMargin - textWidth(primary), textY, primary,
             palColor(state == VerbState::Ready ? Pal::ACCENT : Pal::INK_DIM));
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

namespace {

// A gap between the two columns, so a right-aligned value never touches the next
// column's label.
constexpr int kGridGutter = kFontAdvance;

// True if this row fits a half-width column (label + at least one space + value).
// A flag row always takes the full width: its label IS the whole statement, so
// splitting it across a column boundary would read as a truncation.
bool fitsHalf(const SpecRow& r, int colW) {
    if (r.flag()) return false;
    return textWidth(r.label) + kFontAdvance + textWidth(r.value) <= colW;
}

}  // namespace

int gridLines(int w, const SpecRow* rows, int n) {
    const int colW = (w - kGridGutter) / 2;
    int lines = 0;
    bool halfPending = false;
    for (int i = 0; i < n; ++i) {
        if (fitsHalf(rows[i], colW)) {
            if (halfPending) halfPending = false;   // fills the open right cell
            else { ++lines; halfPending = true; }   // opens a new line
        } else {
            if (halfPending) halfPending = false;   // the open line closes short
            ++lines;
        }
    }
    return lines;
}

int drawSpecGrid(Framebuffer& fb, int x, int y, int w, const SpecRow* rows, int n,
                 int lineH, Rgb565 labelColor, Rgb565 valueColor) {
    const int colW = (w - kGridGutter) / 2;
    // Draw one cell: label at the left edge, value pushed to the right edge, so the
    // digits of successive rows line up under each other.
    auto cell = [&](int cx, int cy, int cw, const SpecRow& r) {
        drawText(fb, cx, cy, r.label, labelColor);
        if (!r.flag())
            drawText(fb, cx + cw - textWidth(r.value), cy, r.value, valueColor);
    };
    int lineY = y;
    bool halfPending = false;
    for (int i = 0; i < n; ++i) {
        if (fitsHalf(rows[i], colW)) {
            if (halfPending) {                       // right cell of the open line
                cell(x + colW + kGridGutter, lineY, colW, rows[i]);
                lineY += lineH;
                halfPending = false;
            } else {                                 // left cell of a new line
                cell(x, lineY, colW, rows[i]);
                halfPending = true;
            }
        } else {
            if (halfPending) { lineY += lineH; halfPending = false; }
            cell(x, lineY, w, rows[i]);
            lineY += lineH;
        }
    }
    if (halfPending) lineY += lineH;                 // close a half-filled last line
    return lineY;
}

} // namespace mal
