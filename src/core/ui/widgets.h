// widgets.h: reusable engine-drawn UI primitives (no art files).
//   UI_SUBMENU_HEADER   title + optional right label + divider rule
//   UI_SCROLLBAR     the rail beside a list longer than its window
//   UI_ROW_SEL       the focused row of a list
// What shows an amount is gauges.h's, and the lines naming buttons are button_hints.h's.
#pragma once

#include "core/content/content_crews.h"   // CrewTeam: teamGlyph's key
#include "core/content/effect_text.h"   // SpecRow: drawSpecGrid's input
#include "core/render/canvas.h"
#include "core/render/color.h"
#include "core/render/font.h"   // InkedText
#include "core/render/palette.h"   // palColor: drawHeaderBand's default right colour
#include "core/ui/button_hints.h"   // VerbState

namespace mal {

class Framebuffer;
struct SpriteData;

// UI_SUBMENU_HEADER: the band every list and viewer opens with, over a canvas it clears first. The
// title gives way to `right`, cut on a whole character and marked.
// A colour here is only ever emphasis: the words already say it.
void drawHeaderBand(Framebuffer& fb, const char* title,
                    const char* right = nullptr,
                    Rgb565 rightColor = palColor(Pal::INK_DIM),
                    Rgb565 titleColor = palColor(Pal::INK));

// The same band on whatever is already painted.
void drawHeaderBandOver(Framebuffer& fb, const char* title,
                        const char* right = nullptr,
                        Rgb565 rightColor = palColor(Pal::INK_DIM),
                        Rgb565 titleColor = palColor(Pal::INK));

enum class RowFocus : uint8_t { Resting, Focused };
constexpr RowFocus rowFocus(int row, int cursor) {
    return row == cursor ? RowFocus::Focused : RowFocus::Resting;
}

// Only a list's FOCUSED row scrolls: a screen of lines all travelling is unreadable.
enum class Overflow : uint8_t { Scroll, Clip };
constexpr Overflow scrollWhen(bool focused) { return focused ? Overflow::Scroll : Overflow::Clip; }
constexpr Overflow scrollWhen(RowFocus focus) { return scrollWhen(focus == RowFocus::Focused); }

// Its top left, and the room it has.
struct TextLine {
    int x, y, w;
};

// `s` in `at.w`. One too long either travels, holding at each end, or is clipped on a whole
// character with an ellipsis: a clip between letters reads as the whole name ("DEFRAGMENTATIO").
void drawTextMarquee(Framebuffer& fb, TextLine at, InkedText s, int beat, Overflow mode);

// Public so that whatever must stay up long enough to be read takes its dwell from these, whatever
// the string.
constexpr int kMarqueeHoldBeats = 6;    // ~1.5s parked at each end: time to read it
constexpr int kMarqueePxPerBeat = 2;    // ~8px/s, about a character a second

// One full pass: both holds, and the travel if it overflows. A line that fits still takes the holds
// to read.
int marqueeCycleBeats(const char* s, int w);

// `value` against the right margin, and `label` yielding to it. Two drawText calls would overlap
// the day the label grows.
void drawLabelValue(Framebuffer& fb, int x, int y, InkedText label, InkedText value, int beat,
                    Overflow overflow);
// The other way about: `label` whole, and `value` yielding to it. For a value somebody else chose
// the length of, as a network's name.
void drawLabelLongValue(Framebuffer& fb, int x, int y, InkedText label, InkedText value, int beat,
                        Overflow overflow);
// drawLabelValue() in a panel whose content stops short of the margin.
void drawLabelValueIn(Framebuffer& fb, TextLine at, InkedText label, InkedText value, int beat,
                      Overflow overflow);

// UI_SCROLLBAR, beside the window `trackTop`/`trackH`. Draws nothing when the list fits, so no
// caller tests for that. `total`, `visible` and `scrollTop` (listScrollTop) are in ROWS.
void drawScrollbar(Framebuffer& fb, int trackTop, int trackH, int total, int scrollTop,
                   int visible);

// UI_CURSOR_ROW: a 5x7 triangle, and nothing else (VISUAL_LANGUAGE §4.1).
void drawRowCursor(Framebuffer& fb, int x, int y, Rgb565 c);

// UI_ROW_BAR: the focused row of a list whose text starts at kMargin, with the cursor in the margin
// beside it at `cursorY`. The bar marks the row, so a list keeps every usable name in ink.
void drawRowBar(Framebuffer& fb, int y, int h, int cursorY);

// `labelY` is the heading text's y. Stops short of the scrollbar.
void drawHeadingRule(Framebuffer& fb, int labelY);

// UI_ROW_SEL: the `track` fill and the cursor, inside the row's pitch.
void drawRowSelection(Framebuffer& fb, int rowY, int rowH);

// For a row whose pitch is not its plate's. `cursor` dims on a row that can be reached but would do
// nothing.
void drawFocusPlate(Framebuffer& fb, int plateY, int plateH, int cursorY,
                    Pal cursor = Pal::ACCENT);

// Under a question that cannot be taken back lightly. `pick` 0 is NO, where every caller starts. A
// refused YES is struck through as well as dimmed.
void drawConfirmRows(Framebuffer& fb, int pick, const char* yes,
                     VerbState yesState = VerbState::Ready);

// Under an inline overwrite (the MOVES and MODS pickers). `choice` 0 is CANCEL.
void drawCancelConfirm(Framebuffer& fb, int y, int choice);

// Two shapes, so a side reads without its colour (theme.h's teamColor).
const SpriteData& teamGlyph(CrewTeam team);

// `t` px thick, inside its bounds.
void strokeRect(Framebuffer& fb, const Rect& r, int t, Rgb565 c);

// Null or empty draws nothing.
void drawTextCentered(Framebuffer& fb, int y, const char* s, Rgb565 c, int scale = 1);

// Against the right margin. Returns the x it starts at, where whatever shares the line must stop.
int drawTextRight(Framebuffer& fb, int y, const char* s, Rgb565 c, int scale = 1);

// One kRowH menu row. The label takes what the status leaves. `icon` and the status's text may be
// null.
void drawIconRow(Framebuffer& fb, int y, RowFocus focus, const SpriteData* icon,
                 const char* label, InkedText status, int beat);
// With a dim caption under the label.
void drawCaptionedIconRow(Framebuffer& fb, int y, RowFocus focus, const SpriteData* icon,
                          const char* label, const char* caption, InkedText status, int beat);

// effect_text.h's specRows as a grid, two cells to a line where both fit; a wide pair or a flag
// takes a whole one. Returns the y past the last line. Never truncates, so reserve gridLines() of
// room.
int drawSpecGrid(Framebuffer& fb, TextLine at, const SpecRows& spec, int lineH);

// The lines drawSpecGrid will take.
int gridLines(int w, const SpecRows& spec);

} // namespace mal
