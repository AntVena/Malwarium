// stat_index.h: STAT's INDEX, which jumps between the pages (stat_pages.h). A row per destination
// with the readout it is about beside it: "TIERS 7/12" answers what would otherwise cost the page
// and a scroll.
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
