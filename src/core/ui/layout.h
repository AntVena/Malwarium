// layout.h (the UI layout grid): the insets and vertical zones every screen
// lays out against.
//
// assets/VISUAL_LANGUAGE.md §4 describes this grid in prose for whoever is
// drawing art against it; this header is what the code reads. They are one
// decision written twice, and these numbers are the ones that ship.
//
// A screen that needs a different value gives it its own name (expl_screen's
// kTrackRowTop, items_screen's kPickRowH), so the grid stays one set of values
// and every deviation is visible. Redeclaring one at namespace scope inside
// `mal` is an ambiguity the compiler catches. Beware the one hole it does not: a
// `constexpr int kMargin` declared inside a FUNCTION shadows silently.
//
// Consumers: every src/core/ui/*_screen.cpp and every game_*.cpp unit that draws
// a list. The band itself is drawn by widgets.h's drawHeaderBand.
#pragma once

#include "core/render/font.h"  // kFontH: kLineH is derived from it

namespace mal {

// --- Insets ---------------------------------------------------------------

// Text inset from the active canvas edge, and its mirror: a right-aligned label
// sits at kActiveW - kMargin - textWidth(s). One value serves both faces, so a
// pet submenu and a Hacker sub-screen line their text up on the same column.
constexpr int kMargin = 8;

// --- The header band ------------------------------------------------------
//
// Every list and viewer screen opens with the same band: a title on the left at
// kTitleY, an optional right-aligned label opposite it, and a divider rule.

constexpr int kTitleY = 6;
constexpr int kHeaderRule = 22;

// --- List rows ------------------------------------------------------------

constexpr int kRowTop = 26;   // first row, immediately under the header rule
constexpr int kRowH = 28;     // row pitch
constexpr int kRowIcon = 20;  // the 20x20 icon tier (VISUAL_LANGUAGE §3.1)

// Rows that fit between kRowTop and the bottom hint band. A list longer than
// this scrolls rather than growing the screen; the scrollbar geometry in
// arch/items/mods/cfg is all derived from it.
constexpr int kVisibleRows = 6;

// The first visible row when a `n`-row list is focused on `cursor`: it holds the
// cursor inside the window and clamps to a window that exists. A scrolling list
// derives both the rows it draws AND its scrollbar thumb from this one number, so
// the two cannot disagree about where the list is.
constexpr int listScrollTop(int cursor, int n, int visible) {
    if (n <= visible) return 0;
    const int top = cursor >= visible ? cursor - visible + 1 : 0;
    const int maxTop = n - visible;
    return top < 0 ? 0 : (top > maxTop ? maxTop : top);
}

// The row a list cursor lands on stepping `dir` from `cur` through `n` rows, wrapping. An
// empty list leaves it where it is.
constexpr int stepRow(int cur, int n, int dir) {
    return n > 0 ? ((cur + dir) % n + n) % n : cur;
}

// The same walk, stopping only on a row `ok` accepts. With none acceptable the cursor
// stays where the player last saw it rather than snapping to a row that isn't there.
template <typename Ok>
int stepRow(int cur, int n, int dir, Ok ok) {
    for (int step = 1; step <= n; ++step) {
        const int next = stepRow(cur, n, dir * step);
        if (ok(next)) return next;
    }
    return cur;
}

// Where a paged reader's next window opens: just past the `shown` rows of the window at
// `top`, or back at row 0 once that window reached the last of `total` rows. The press
// steps by what the draw fitted, so the two never disagree about where a window ends.
constexpr int nextWindowTop(int top, int shown, int total) {
    return top + shown < total ? top + shown : 0;
}

// How many windows a `total`-row page takes end to end, and which of them (0-based) opens
// at `scrollTop`. `fits(top)` is the page's own measure of how many rows a window from
// `top` holds, at least one while rows remain.
template <typename Fits>
int windowCount(int total, Fits fits) {
    int n = 0;
    for (int top = 0; top < total; ++n) {
        const int shown = fits(top);
        if (shown <= 0) break;
        top += shown;
    }
    return n;
}
template <typename Fits>
int windowIndex(int total, int scrollTop, Fits fits) {
    int n = 0;
    for (int top = 0; top < total && top < scrollTop; ++n) {
        const int shown = fits(top);
        if (shown <= 0) break;
        top += shown;
    }
    return n;
}

// Text line pitch for a block of prose or a stacked multi-line row: one glyph
// height plus leading.
constexpr int kLineH = kFontH + 5;

// --- The Hacker face's second band ----------------------------------------
//
// The Hacker sub-screens (CREW, PEERS, LINK, PROFILE) carry a context line under
// the title (who owns the radio, which network is home), and rule it off before
// their own content starts. It is a real second band rather than a first row:
// the state it reports changes what the rows below it MEAN, so it reads as
// chrome. The pet submenus have no equivalent and start straight at kRowTop.

constexpr int kContextY = 28;
constexpr int kContextRule = 44;

}  // namespace mal
