// layout.h: the insets and vertical zones every screen lays out against, which VISUAL_LANGUAGE.md
// §4 describes for whoever draws art.
//
// A screen that needs another value gives it its own name, so every deviation is visible. The
// compiler catches a redeclaration at namespace scope, but one inside a FUNCTION shadows silently.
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

// The first visible row of an `n`-row list focused on `cursor`. A list takes both its rows AND its
// scrollbar thumb from this one number.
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

// The row to stand on in a list `n` long: a list that shrank under its cursor starts again at
// the top.
constexpr int rowInList(int row, int n) { return row < n ? row : 0; }

// The same walk as stepRow, stopping only on a row `ok` accepts. With none acceptable the cursor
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
// CREW, PEERS, LINK and PROFILE carry a context line under the title (who owns the radio, which
// network is home), ruled off from their rows, since it changes what those rows MEAN.

constexpr int kContextY = 28;
constexpr int kContextRule = 44;

// The Hacker face's one-line-per-row list, so the VAULT and SHOP > SERVICES read as one kind.
constexpr int kHackerListTop = 34;
constexpr int kHackerListRowH = 22;
constexpr int kHackerListRows = 7;

}  // namespace mal
