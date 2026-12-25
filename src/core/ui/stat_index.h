// stat_index.h: STAT's INDEX, which jumps between the pages (stat_pages.h).
//
// One row per destination in STAT, with the readout that destination is about beside
// it. It is the random-access half of the section: the A-cycle walks the pages in
// their fixed order, which is a lap of the whole reader to reach the last of them, and
// on a levelled pet each flowed page is several screens deep on top of that.
//
// The readouts are the other half of the point. A row that says "TIERS 7/12" has
// answered the question that would otherwise cost the page open plus a scroll, so the
// index is a status screen the way the LOADOUT hub (mods_screen.h) is: you enter a
// page when the summary is not enough, not to find out whether it is.
#pragma once

#include <vector>

namespace mal {

class Framebuffer;
struct StatIndexRow;

// The INDEX: `rows` from top to bottom, the focused one banded, each with its readout
// right-aligned. A roster longer than the screen windows around the cursor.
void drawStatIndex(Framebuffer& fb, const std::vector<StatIndexRow>& rows, int cursor,
                   int beat);

}  // namespace mal
