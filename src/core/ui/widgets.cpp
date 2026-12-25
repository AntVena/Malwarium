#include "core/ui/widgets.h"

#include <algorithm>
#include <cstdio>
#include <string>
#include <string_view>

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
    drawLabelValue(fb, kMargin, kTitleY, {title, titleColor, FontFace::Bold},
                   {right, rightColor}, 0, Overflow::Clip);
    fb.fillRect(0, kHeaderRule, kActiveW, 1, palColor(Pal::TRACK));
}

void drawTextMarquee(Framebuffer& fb, TextLine at, InkedText s, int beat, Overflow mode) {
    const auto [x, y, w] = at;
    const int overflow = textWidth(s.text) - w;
    if (overflow <= 0) { drawText(fb, x, y, s.text, s.color, 1, s.face); return; }

    if (mode == Overflow::Clip) {
        // Whole characters up to the last cell, then the ellipsis in that cell.
        const int shown = (w / kFontAdvance - 1) * kFontAdvance;
        if (shown > 0) {
            fb.setClip(x, y, shown, kFontH);
            drawText(fb, x, y, s.text, s.color, 1, s.face);
            fb.clearClip();
        }
        const int dotsX = x + (shown > 0 ? shown : 0) + 1;
        for (int i = 0; i < 3; ++i) fb.fillRect(dotsX + i * 2, y + kFontH - 1, 1, 1, s.color);
        return;
    }

    // Beats, not milliseconds: this rides the same heartbeat as the pet's wander and
    // the carousel's spin, so the whole screen moves on one clock. The two rates are in
    // widgets.h, because a caller that must hold a line on screen until it has finished
    // travelling has to read them (marqueeCycleBeats).
    const int phase = beat % marqueeCycleBeats(s.text, w);
    int offset = 0;
    if (phase >= kMarqueeHoldBeats) offset = (phase - kMarqueeHoldBeats) * kMarqueePxPerBeat;
    if (offset > overflow) offset = overflow;   // the hold at the tail

    fb.setClip(x, y, w, kFontH);
    drawText(fb, x - offset, y, s.text, s.color, 1, s.face);
    fb.clearClip();
}

const SpriteData& teamGlyph(CrewTeam team) {
    return team == CrewTeam::Red ? ASSET_ICON_TEAM_RED : ASSET_ICON_TEAM_BLUE;
}

int marqueeCycleBeats(const char* s, int w) {
    const int overflow = (s && s[0]) ? std::max(0, textWidth(s) - w) : 0;
    return 2 * kMarqueeHoldBeats + (overflow + kMarqueePxPerBeat - 1) / kMarqueePxPerBeat;
}

void drawLabelValueIn(Framebuffer& fb, TextLine at, InkedText label, InkedText value, int beat,
                      Overflow overflow) {
    if (value.text && value.text[0]) {
        const int vx = at.x + at.w - textWidth(value.text);
        drawText(fb, vx, at.y, value.text, value.color, 1, value.face);
        at.w = vx - kMargin - at.x;          // a margin's gap between the two
    }
    if (at.w > 0) drawTextMarquee(fb, at, label, beat, overflow);
}

void drawLabelValue(Framebuffer& fb, int x, int y, InkedText label, InkedText value, int beat,
                    Overflow overflow) {
    drawLabelValueIn(fb, {x, y, kActiveW - kMargin - x}, label, value, beat, overflow);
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

void drawScrollbar(Framebuffer& fb, int trackTop, int trackH, int total, int scrollTop,
                   int visible) {
    if (total <= visible) return;
    const int barX = kActiveW - 3;
    fb.fillRect(barX, trackTop, 2, trackH, palColor(Pal::TRACK));
    const int thumbH = std::max(8, trackH * visible / total);
    // A thumb held at its floor is longer than its share, so the last window's stops at the
    // foot of the track rather than running past it.
    const int thumbY = trackTop + std::min(trackH * scrollTop / total, trackH - thumbH);
    fb.fillRect(barX, thumbY, 2, thumbH, palColor(Pal::INK_DIM));
}

void drawRowCursor(Framebuffer& fb, int x, int y, Rgb565 c) {
    for (int row = 0; row < 7; ++row) {
        const int w = (row <= 3 ? row : 6 - row) + 1;  // 1,2,3,4,3,2,1
        fb.fillRect(x, y + row, w, 1, c);
    }
}

void strokeRect(Framebuffer& fb, const Rect& r, int t, Rgb565 c) {
    const auto [x, y, w, h] = r;
    fb.fillRect(x, y, w, t, c);
    fb.fillRect(x, y + h - t, w, t, c);
    fb.fillRect(x, y, t, h, c);
    fb.fillRect(x + w - t, y, t, h, c);
}

void drawTextCentered(Framebuffer& fb, int y, const char* s, Rgb565 c, int scale) {
    if (!s || !s[0]) return;
    drawText(fb, (kActiveW - textWidth(s, scale)) / 2, y, s, c, scale);
}

int drawTextRight(Framebuffer& fb, int y, const char* s, Rgb565 c, int scale) {
    const int x = kActiveW - kMargin - textWidth(s, scale);
    drawText(fb, x, y, s, c, scale);
    return x;
}

namespace {
constexpr int kIconRowIconX = 16, kIconRowLabelX = 40;

void drawIconRowAt(Framebuffer& fb, int y, int textY, RowFocus focus, const SpriteData* icon,
                   const char* label, InkedText status, int beat) {
    if (focus == RowFocus::Focused) drawRowSelection(fb, y, kRowH);
    if (icon) drawSprite(fb, *icon, 0, kIconRowIconX, y + (kRowH - kRowIcon) / 2);
    drawLabelValue(fb, kIconRowLabelX, textY, {label, palColor(Pal::INK)}, status, beat,
                   scrollWhen(focus));
}
}  // namespace

void drawIconRow(Framebuffer& fb, int y, RowFocus focus, const SpriteData* icon,
                 const char* label, InkedText status, int beat) {
    drawIconRowAt(fb, y, y + (kRowH - kFontH) / 2, focus, icon, label, status, beat);
}

void drawCaptionedIconRow(Framebuffer& fb, int y, RowFocus focus, const SpriteData* icon,
                          const char* label, const char* caption, InkedText status, int beat) {
    constexpr int kCaptionPitch = kFontH + 2;
    const int textY = y + (kRowH - kCaptionPitch - kFontH) / 2;
    drawIconRowAt(fb, y, textY, focus, icon, label, status, beat);
    drawText(fb, kIconRowLabelX, textY + kCaptionPitch, caption, palColor(Pal::INK_DIM));
}

void drawHeadingRule(Framebuffer& fb, int labelY) {
    fb.fillRect(kMargin, labelY + kFontH + 2, kActiveW - 2 * kMargin - 4, 1,
                palColor(Pal::TRACK));
}

void drawFocusPlate(Framebuffer& fb, int plateY, int plateH, int cursorY, Pal cursor) {
    fb.fillRect(4, plateY, kActiveW - 8, plateH, palColor(Pal::TRACK));
    drawRowCursor(fb, 8, cursorY, palColor(cursor));
}

void drawRowSelection(Framebuffer& fb, int rowY, int rowH) {
    drawFocusPlate(fb, rowY + 2, rowH - 4, rowY + (rowH - 7) / 2);
}

void drawConfirmRows(Framebuffer& fb, int pick, const char* yes, VerbState yesState) {
    const char* const opts[2] = {"NO", yes};
    for (int i = 0; i < 2; ++i) {
        const int y = 126 + i * 20;
        if (i == pick) drawFocusPlate(fb, y - 2, 18, y + 3);
        const bool off = i == 1 && yesState == VerbState::Unavailable;
        drawText(fb, 24, y + 3, opts[i],
                 palColor(off ? Pal::INK_DIM : i == 1 ? Pal::WARN : Pal::INK));
        if (off) fb.fillRect(24, y + 6, textWidth(opts[i]), 1, palColor(Pal::INK_DIM));
    }
    drawHintBand(fb, "A TOGGLE  B CONFIRM  C BACK");
}

void drawCancelConfirm(Framebuffer& fb, int y, int choice) {
    const int cancelX = 24, confirmX = 120;
    drawRowCursor(fb, (choice == 0 ? cancelX : confirmX) - 12, y, palColor(Pal::ACCENT));
    drawText(fb, cancelX, y, "CANCEL",
             choice == 0 ? palColor(Pal::ACCENT) : palColor(Pal::INK));
    drawText(fb, confirmX, y, "CONFIRM",
             choice == 1 ? palColor(Pal::ACCENT) : palColor(Pal::INK));
}

namespace {
// A word of a hint that names what to press: HOLD, or buttons alone or joined (A+C, A/C).
bool namesButtons(std::string_view word) {
    if (word == "HOLD") return true;
    for (size_t i = 0; i < word.size(); ++i) {
        const char c = word[i];
        const bool fits = i % 2 == 0 ? c >= 'A' && c <= 'C' : c == '+' || c == '/';
        if (!fits) return false;
    }
    return word.size() % 2 == 1;
}
}  // namespace

void drawButtonHint(Framebuffer& fb, int x, int y, const char* hint, Rgb565 verbs) {
    std::string_view rest(hint);
    while (!rest.empty()) {
        const size_t len = std::min(rest.find(' '), rest.size());
        const std::string word(rest.substr(0, len));
        x = drawText(fb, x, y, word.c_str(),
                     namesButtons(word) ? palColor(Pal::ACCENT) : verbs);
        const size_t next = std::min(rest.find_first_not_of(' ', len), rest.size());
        x += static_cast<int>(next - len) * textWidth(" ");
        rest.remove_prefix(next);
    }
}

void drawButtonHintCentered(Framebuffer& fb, int y, const char* hint, Rgb565 verbs) {
    // Centred, but never started left of the canvas: a hint wider than 224px would
    // otherwise be cut at BOTH ends, and the leading character is a button letter.
    // The one part of the line a player cannot infer. Clamping trades that for a lost
    // tail. tools/check_hint_bands.py is what keeps it from coming up.
    drawButtonHint(fb, std::max(0, (kActiveW - textWidth(hint)) / 2), y, hint, verbs);
}

void drawHintBand(Framebuffer& fb, const char* hint) {
    fb.fillRect(0, kActiveH - kHintBandH, kActiveW, kHintBandH, palColor(Pal::TRACK));
    drawButtonHintCentered(fb, kActiveH - kHintBandH + 4, hint, palColor(Pal::INK));
}

void drawHackerHint(Framebuffer& fb, const char* secondary, const char* primary,
                    VerbState state) {
    const int textY = kHackerHintRuleY + 6;
    fb.fillRect(0, kHackerHintRuleY, kActiveW, 1, palColor(Pal::TRACK));
    if (secondary && secondary[0])
        drawButtonHint(fb, kMargin, textY, secondary, palColor(Pal::INK_DIM));
    drawTextRight(fb, textY, primary,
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

// Lays the rows out in a `w`-wide grid, handing each one its line, its x from the grid's
// left edge and its width. Returns how many lines that took.
template <typename Cell>
int packGrid(int w, const SpecRow* rows, int n, Cell cell) {
    const int colW = (w - kGridGutter) / 2;
    int lines = 0;
    bool rightOpen = false;   // the last line's right half is still free
    for (int i = 0; i < n; ++i) {
        const bool half = fitsHalf(rows[i], colW);
        if (half && rightOpen) {
            cell(rows[i], lines - 1, colW + kGridGutter, colW);
            rightOpen = false;
        } else {
            cell(rows[i], lines++, 0, half ? colW : w);
            rightOpen = half;
        }
    }
    return lines;
}

}  // namespace

int gridLines(int w, const SpecRow* rows, int n) {
    return packGrid(w, rows, n, [](const SpecRow&, int, int, int) {});
}

int drawSpecGrid(Framebuffer& fb, TextLine at, const SpecRow* rows, int n, int lineH) {
    // Label at the cell's left edge, value pushed to its right, so the digits of successive
    // rows line up under each other.
    const int lines = packGrid(at.w, rows, n, [&](const SpecRow& r, int line, int dx, int w) {
        const int x = at.x + dx, y = at.y + line * lineH;
        drawText(fb, x, y, r.label, palColor(Pal::INK_DIM));
        if (!r.flag())
            drawText(fb, x + w - textWidth(r.value), y, r.value, palColor(Pal::ACCENT));
    });
    return at.y + lines * lineH;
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

} // namespace mal
