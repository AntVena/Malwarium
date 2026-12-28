// spec_sheet.h: the panel that says what a thing does: its readout as a grid, then its prose. The
// readout is never cut and the prose takes what is left, so a page either scrolls the prose or its
// words are held to the room (test_effect_text_fits_its_screen_budget).
#pragma once

#include "core/content/effect_text.h"
#include "core/ui/widgets.h"   // TextLine

namespace mal {

class Framebuffer;

// Between the readout and the prose, when there is a readout.
constexpr int kSpecBlockGap = 4;

// From `at` down to `maxY`, the prose starting at line `proseScroll`. Returns the y past the last
// line drawn.
int drawSpecSheet(Framebuffer& fb, TextLine at, int maxY, const SpecRows& spec, const char* prose,
                  int proseScroll = 0);

// The prose lines that leaves room for, and the lines `prose` takes.
int specProseRoom(int w, int y, int maxY, const SpecRows& spec);
int proseLineCount(int w, const char* prose);

}  // namespace mal
