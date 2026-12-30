#include "core/ui/widgets.h"

#include <algorithm>

#include "core/render/canvas.h"
#include "core/render/font.h"
#include "core/render/framebuffer.h"
#include "core/render/palette.h"
#include "core/ui/layout.h"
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

void drawLabelLongValue(Framebuffer& fb, int x, int y, InkedText label, InkedText value, int beat,
                        Overflow overflow) {
    drawText(fb, x, y, label.text, label.color, 1, label.face);
    const int right = kActiveW - kMargin;
    const int room = right - (x + textWidth(label.text) + kMargin);
    const int w = std::min(textWidth(value.text), room);
    drawTextMarquee(fb, {right - w, y, w}, value, beat, overflow);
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

void drawRowBar(Framebuffer& fb, int y, int h, int cursorY) {
    fb.fillRect(2, y, kActiveW - 4, h, palColor(Pal::TRACK));
    drawRowCursor(fb, 3, cursorY, palColor(Pal::ACCENT));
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
// left edge and its width. A row left alone on its line takes all of it, so its value stands
// under the others and not halfway. Returns how many lines that took.
template <typename Cell>
int packGrid(int w, const SpecRows& spec, Cell cell) {
    const int colW = (w - kGridGutter) / 2;
    int lines = 0;
    bool rightOpen = false;   // the last line's right half is still free
    for (int i = 0; i < spec.count; ++i) {
        const SpecRow& row = spec.rows[i];
        const bool half = fitsHalf(row, colW);
        if (half && rightOpen) {
            cell(row, lines - 1, colW + kGridGutter, colW);
            rightOpen = false;
        } else {
            rightOpen = half && i + 1 < spec.count && fitsHalf(spec.rows[i + 1], colW);
            cell(row, lines++, 0, rightOpen ? colW : w);
        }
    }
    return lines;
}

}  // namespace

int gridLines(int w, const SpecRows& spec) {
    return packGrid(w, spec, [](const SpecRow&, int, int, int) {});
}

int drawSpecGrid(Framebuffer& fb, TextLine at, const SpecRows& spec, int lineH) {
    // Label at the cell's left edge, value pushed to its right, so the digits of successive
    // rows line up under each other.
    const int lines = packGrid(at.w, spec, [&](const SpecRow& r, int line, int dx, int w) {
        const int x = at.x + dx, y = at.y + line * lineH;
        drawText(fb, x, y, r.label, palColor(Pal::INK_DIM));
        if (!r.flag())
            drawText(fb, x + w - textWidth(r.value), y, r.value, palColor(Pal::ACCENT));
    });
    return at.y + lines * lineH;
}

} // namespace mal
