// expl_picker.h: EXPL's top level, the ACTIVITY PICKER: four fixed rows (STORY, ENDLESS, the
// arena, CHAPTERS), each saying what it is for and how far into it the player has got.
#pragma once

#include "core/content/areas/area_defs.h"
#include "core/render/canvas.h"   // kActiveW: the category row's own text budget
#include "core/ui/layout.h"     // kMargin / kRowIcon: ...and its two insets
#include "core/ui/ui_state.h"   // ExplCat

namespace mal {

class ContentRegistry;
class Framebuffer;

struct ExplPickerView {
    int cursor = 0;                          // 0..kExplCatRows-1
    const bool* areaCleared = nullptr;       // [kAreaCount]; null reads as none
    int bestDepth[kEndlessZoneCount] = {};   // 0 = no run yet
    // How many STORY chapters the walk has written so far: the CHAPTERS row's readout, and
    // what locks it.
    int storyChapters = 0;
    // The arena's readout: whether a bracket is part-fought, how many entrants are still
    // standing in it and which round it is on, from 0.
    bool tourneyRunning = false;
    int tourneyAlive = 0;
    int tourneyRound = 0;
    int beat = 0;                            // the focused name's pulse
};
void drawExplPicker(Framebuffer& fb, const ContentRegistry& reg, const ExplPickerView& v);

// Is category `c` reachable at all? LOCKED categories still draw (as a "??????" row,
// the same promise a locked zone makes) but the cursor skips them. STORY is never
// locked (area 0 is always open), and CHAPTERS opens the moment the walk has written
// its first chapter. Derived from the same flag blocks a row state is, so the picker
// and the level behind it can never disagree about whether there is anything there.
bool explCatOpen(ExplCat c, const ExplPickerView& v);

// The width a category row's own two dim lines are held to: the gap from the glyph
// column to the right margin. Public because the blurb below is AUTHORED copy and a
// native gate measures it against this: a line that overruns travels (drawTextMarquee)
// rather than being cut, which costs the reader a still line for nothing.
constexpr int kExplCatTextW = kActiveW - kMargin - (kMargin + kRowIcon + 2);

// What each category is CALLED and what it is FOR, in the two lines its row draws. The
// id itself is ui_state.h's (Game holds it as a member); these are the words this
// screen puts on it. Public so a gate can assert what the picker says rather than read
// it out of pixels.
const char* explCatName(ExplCat c);
const char* explCatBlurb(ExplCat c);

} // namespace mal
