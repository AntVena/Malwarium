// expl_screen.h: the EXPL submenu's rows (core/ui/expl_rows.h) drawn one level at a time: the
// story's areas, one area's gauntlet and sub-areas, or the endless zones. core/ui/expl_picker.h
// is the level above them.
#pragma once

#include "core/ui/expl_rows.h"

namespace mal {

class ContentRegistry;
class Framebuffer;

// The word in a row's state tag. `movesToLearn` is what separates BEAT from DONE.
const char* explRowTagWord(ExplRowState s, int movesToLearn);

// The widest a "?n" lead draws, for the names to be budgeted against.
constexpr const char* kExplLearnLeadMax = "?99";

struct ExplListView {
    int cursor = 0;                  // focused row, 0..explRowCount()-1
    // Any of its blocks may be null, for all false (expl_rows.h).
    ExplProgress progress;
    ExplCat cat = ExplCat::Story;    // which activity is open: STORY or ENDLESS
    int navArea = -1;                // the nav level: see explRowInLevel
    // The armed sub-area's, on its row.
    int streakWins = 0;
    int winsToBoss = 0;
    int bestDepth[kEndlessZoneCount] = {};   // each endless row's own progress (0 = none)
    // How many moves the pet has still to learn in each place, drawn "?n" beside the state tag. It
    // is the one thing a cleared row could not otherwise say, and a place that has some left reads
    // BEAT and not DONE. Locked rows never show it. Row-major, and null for none.
    const int* areaMovesToLearn = nullptr;      // [kExplSectors]:   the top-level zone row
    const int* gauntletMovesToLearn = nullptr;  // [kExplSectors]:   the AREA GAUNTLET row
    const int* subMovesToLearn = nullptr;       // [kExplSectors * kExplSubAreas]
    int endlessMovesToLearn[kEndlessZoneCount] = {};   // ...and each endless row's own
    // Pulses a focused zone title, so a heading still reads as the selection.
    int beat = 0;
};

// One level at a time (explRowInLevel). An area with no glyph of its own draws an empty frame.
void drawExplList(Framebuffer& fb, const ContentRegistry& reg, const ExplListView& v);

} // namespace mal
