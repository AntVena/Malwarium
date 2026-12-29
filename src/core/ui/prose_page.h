// prose_page.h: a scrolling page of rows, each a name, a short tag and its prose. The prose was
// written to be read and not to a size, so every row is measured and takes the height it needs.
// What does not fit is where the next window starts.
//
// A HEADING ENDS A WINDOW, so each press goes to the next group wherever one fits, and STAT's index
// can jump to the same places (StatIndexRow).
#pragma once

#include <vector>

#include "core/content/effect_text.h"
#include "core/render/font.h"   // kFontH: the row heights are derived from it
#include "core/render/canvas.h"
#include "core/ui/layout.h"
#include "core/ui/row_kind.h"
#include "core/ui/button_hints.h"   // kHintBandH: the foot the layout stops at

namespace mal {

class Framebuffer;

// `label` is borrowed, from a content row or a literal. `tag` sits right-aligned beside it, on a
// heading too. `suffix` goes in the accent straight after it, never on a heading or beside a tag.
// Any but `label` may be empty.
struct ProseRow {
    RowKind kind = RowKind::Item;   // Header: a section heading (MOVES/MODS), dim, no prose
    const char* label = "";
    char tag[12] = {0};
    EffectText body;
    char suffix[16] = {0};
};

// Public for the pages that lay a header of their own out above the flow.
constexpr int kProseW = kActiveW - 2 * kMargin;
constexpr int kProseLineH = kFontH + 2;
constexpr int kProseNameGap = 3;   // name line -> its first prose line
constexpr int kProseRowGap = 8;    // last prose line -> the next row's name
// A heading belongs to what is UNDER it, so its air is above. Keep kProseHeaderTail < kProseRowGap
// < kProseGroupLead, or the groups run together. The first row takes no lead: the header band is
// already above it.
constexpr int kProseGroupLead = 14;
constexpr int kProseHeaderTail = 5;
constexpr int kProseHeaderH = kFontH + kProseHeaderTail;
// The hint band's strip is kept clear whether or not a hint is drawn.
constexpr int kProseBottom = kActiveH - kHintBandH;

// For the window that starts at `top`, whose first heading takes no lead. A lead is part of its
// heading's height.
std::vector<int> proseRowHeights(const std::vector<ProseRow>& rows, int top);

// At least one, so a row taller than the page draws cut short and does not stop the scroll. The
// draw and whoever moves the window both ask this, or rows would be skipped or repeated.
int proseRowsFitting(const std::vector<ProseRow>& rows, int top, int rowTop);

// For a page to say "3/5": how much is left to read, which a scrollbar only hints at.
int proseWindowCount(const std::vector<ProseRow>& rows, int rowTop);
int proseWindowIndex(const std::vector<ProseRow>& rows, int scrollTop, int rowTop);

// The window of `rows` from `scrollTop`, clamped, drawn from `rowTop`. A page longer than one
// window adds the scrollbar and `hint`. Null leaves the band to the caller.
struct ProseView {
    const std::vector<ProseRow>& rows;
    int scrollTop = 0;
    int rowTop = 0;
    int beat = 0;
    const char* hint = "B SCROLL";
};
void drawProseRows(Framebuffer& fb, const ProseView& v);

// Cut short past what it holds.
void setProseTag(ProseRow& row, const char* fmt, ...);

}  // namespace mal
