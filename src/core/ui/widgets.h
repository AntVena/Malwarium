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

// UI_SUBMENU_HEADER: the band every list and viewer screen opens with. `title`
// at the left margin, `right` (optional) right-aligned opposite it, and the
// divider rule under both, all on layout.h's grid.
//
// The title gives way: one that would reach `right`, or the far margin, is cut on a whole
// character and marked, as any clipped line is (drawTextMarquee).
//
// It clears the canvas to PAPER first, because opening a screen with this band IS
// what every list and viewer does, and thirty copies of the same clear is how the
// per-screen header helpers drifted apart. drawHeaderBandOver below skips that
// clear, for a screen that has already painted under the band (ROCK THE DOCK's dock
// scene, ui/tourney_screen.h). The two share a body so the title sits at the same
// height with or without a backdrop.
//
// Both colours are the caller's because what a label MEANS varies: ARCH's slot
// count is secondary information (INK_DIM), SHOP's Bits wallet is the thing the
// screen is about (ACCENT), the cache screens tint by rarity, and the wild
// encounter's title is the alarm itself (WARN). Only ever emphasis: the words are
// already there, so the band survives the grayscale gate either way.
void drawHeaderBand(Framebuffer& fb, const char* title,
                    const char* right = nullptr,
                    Rgb565 rightColor = palColor(Pal::INK_DIM),
                    Rgb565 titleColor = palColor(Pal::INK));

// The same band drawn ONTO whatever is already on the canvas. It draws the same
// title, right label, rule and grid, and skips the clear.
void drawHeaderBandOver(Framebuffer& fb, const char* title,
                        const char* right = nullptr,
                        Rgb565 rightColor = palColor(Pal::INK_DIM),
                        Rgb565 titleColor = palColor(Pal::INK));

// Whether a list's cursor is on this row.
enum class RowFocus : uint8_t { Resting, Focused };
constexpr RowFocus rowFocus(int row, int cursor) {
    return row == cursor ? RowFocus::Focused : RowFocus::Resting;
}

// What a line does when it is wider than its column. Only the FOCUSED row of a list
// scrolls; every other row clips. scrollWhen(focused) states that choice at a call site
// that computes it.
enum class Overflow : uint8_t { Scroll, Clip };
constexpr Overflow scrollWhen(bool focused) { return focused ? Overflow::Scroll : Overflow::Clip; }
constexpr Overflow scrollWhen(RowFocus focus) { return scrollWhen(focus == RowFocus::Focused); }

// One line's place: its cell's top left, and the room it has.
struct TextLine {
    int x, y, w;
};

// Text in a column narrower than it needs. Draws `s` at (x,y) clipped to `w`; if
// it fits, this is exactly drawText and costs nothing extra.
//
// When it doesn't fit and `mode` is Scroll, the line travels: it holds at the head
// long enough to read, walks to the tail, holds again, and snaps back. Driven by
// `beat`, so it advances on the ~4fps heartbeat like every other motion on the
// device rather than on a timer of its own.
//
// Only the FOCUSED row of a list should scroll. An unfocused overflowing row is
// clipped instead: a screen of lines all travelling at once is unreadable, and
// the cursor is already the thing that says which row the player is asking about.
// A clipped line stops on a whole character and ends in a one-cell ellipsis, three dots
// drawn as pixels because the glyph table is ASCII (the content tests enforce it). A
// clip that happened to land between letters read as the whole name ("DEFRAGMENTATIO").
//
// It scrolls in its own face, because a row's name is often its heading and also too long
// for it.
void drawTextMarquee(Framebuffer& fb, TextLine at, InkedText s, int beat, Overflow mode);

// The marquee's own clock, in heartbeats. Public so anything that must stay up long
// enough to be read derives its dwell from the numbers the scroll runs on. A constant
// chosen for one string is too short for a longer one, and whoever tested it with a
// short string never sees the long one leave early.
constexpr int kMarqueeHoldBeats = 6;    // ~1.5s parked at each end: time to read it
constexpr int kMarqueePxPerBeat = 2;    // ~8px/s, about a character a second

// Heartbeats for one full pass of `s` through a `w`-wide window: both holds, plus the
// travel between them when it overflows. A line that fits still returns the two holds,
// because the caller is asking how long it takes to read.
int marqueeCycleBeats(const char* s, int w);

// A one-line label/value pair: `value` right-aligned against the right margin, `label`
// running from `x` and yielding to it, scrolling or clipping as `overflow` says.
//
// Nearly every readout and list row on the device is this shape, and drawn as two
// independent drawText calls it fails the same way every time: the label grows, the
// two overlap, and the row still "renders". Going through here makes the gap a
// property of the pair instead of an assumption about the copy.
void drawLabelValue(Framebuffer& fb, int x, int y, InkedText label, InkedText value, int beat,
                    Overflow overflow);
// The same pair in the room the caller passes, for a row inside a panel whose content stops
// short of the canvas margin (the CREW allegiance card).
void drawLabelValueIn(Framebuffer& fb, TextLine at, InkedText label, InkedText value, int beat,
                      Overflow overflow);

// UI_SCROLLBAR: the slim right-edge rail beside a scrolling list or page. Drawn only
// when the list is longer than its window, so a list that fits shows no chrome and a
// caller needs no overflow test of its own. `trackTop`/`trackH` are the window it runs
// beside; `total` and `visible` are row counts and `scrollTop` the first visible row
// (listScrollTop). The thumb is measured in ROWS, not pixels, because the list position
// is what the reader is tracking. Every scrolling surface draws through this one, so no
// two lists can disagree on where their thumb sits.
void drawScrollbar(Framebuffer& fb, int trackTop, int trackH, int total, int scrollTop,
                   int visible);

// UI_CURSOR_ROW: a 5x7 right-pointing triangle marker for a focused list row, and nothing
// else (VISUAL_LANGUAGE §4.1). Left-anchored, tapering to a point at the right.
void drawRowCursor(Framebuffer& fb, int x, int y, Rgb565 c);

// The rule under a section heading, which fences the heading off from the rows it names
// (the ITEMS list's groups, the prose pages' MOVES/MODS and stat headings). `labelY` is
// the heading text's y; the rule stops short of the scrollbar.
void drawHeadingRule(Framebuffer& fb, int labelY);

// UI_ROW_SEL, the focused row of a full-width list: the `track` fill (separable from
// `paper` in grayscale) inset 2px inside the row's pitch, with the cursor centred on
// it. Every list draws focus through this, so a row pitch is all a list says about it.
void drawRowSelection(Framebuffer& fb, int rowY, int rowH);

// The same plate and cursor for a row whose pitch isn't its plate's, so the row says where
// each goes. `cursor` dims on a row that can be reached but would do nothing.
void drawFocusPlate(Framebuffer& fb, int plateY, int plateH, int cursorY,
                    Pal cursor = Pal::ACCENT);

// The NO and YES under a question that cannot be taken back lightly, and the band that
// answers it. `pick` is 0 = NO, 1 = YES, and every caller starts on NO. A refused YES is
// struck through as well as dimmed, so the refusal reads without colour.
void drawConfirmRows(Framebuffer& fb, int pick, const char* yes,
                     VerbState yesState = VerbState::Ready);

// The CANCEL / CONFIRM pair under an inline overwrite confirm (the MOVES and MODS
// pickers). `choice` 0 focuses CANCEL, 1 CONFIRM; the cursor carries the focus without
// colour.
void drawCancelConfirm(Framebuffer& fb, int y, int choice);

// A crew side's glyph: two shapes, so the side reads without its colour (theme.h's
// teamColor).
const SpriteData& teamGlyph(CrewTeam team);

// A rectangle's outline, `t` px thick, drawn inside its bounds.
void strokeRect(Framebuffer& fb, const Rect& r, int t, Rgb565 c);

// One line of text centred across the canvas at `y`. A null or empty string draws nothing.
void drawTextCentered(Framebuffer& fb, int y, const char* s, Rgb565 c, int scale = 1);

// One line of text ending at the right margin. Returns the x it starts at, which is where
// whatever shares its line has to stop.
int drawTextRight(Framebuffer& fb, int y, const char* s, Rgb565 c, int scale = 1);

// One kRowH menu row at `y`: the 20px icon, the label, and a status owning the right end.
// The label takes what the status leaves and scrolls when focused. `icon` may be null, and
// so may the status's text.
void drawIconRow(Framebuffer& fb, int y, RowFocus focus, const SpriteData* icon,
                 const char* label, InkedText status, int beat);
// The same row with a dim caption under the label, the pair centred in the row so its strip
// holds both.
void drawCaptionedIconRow(Framebuffer& fb, int y, RowFocus focus, const SpriteData* icon,
                          const char* label, const char* caption, InkedText status, int beat);

// The derived readout (effect_text.h's specRows) as an aligned grid: label left
// and magnitude right-aligned in its column, so the numbers in a list line up and
// compare at a glance.
//
// Packs two cells per line where both clear a column, and gives a wide pair or a
// flag row (SpecRow::flag: a behaviour with no magnitude) the full width. Returns
// the y just past the last line. Labels dim, magnitudes in the accent. It never truncates:
// the caller is responsible for handing it enough room, which is what gridLines() below is
// for.
//
// Consumers: the MODS/ITEMS/MOVES detail + picker panels (spec_sheet.h).
int drawSpecGrid(Framebuffer& fb, TextLine at, const SpecRow* rows, int n, int lineH);

// How many lines drawSpecGrid will take for the same arguments, so a screen can
// reserve exactly that and lay out whatever follows, without drawing twice.
int gridLines(int w, const SpecRow* rows, int n);

} // namespace mal
