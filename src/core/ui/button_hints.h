// button_hints.h: the lines that say what the buttons do.
//   UI_HINT_BAND     centred control hint in a filled strip at the canvas foot
#pragma once

#include "core/render/canvas.h"   // kActiveH: where the hint lines sit
#include "core/render/color.h"

namespace mal {

class Framebuffer;

// Whether a verb the screen names can fire right now.
enum class VerbState : uint8_t { Ready, Unavailable };

// UI_HINT_BAND: the control hint in a filled strip at the foot of the canvas. Filled, since bare
// text under a list reads as another entry, and pinned, so it lands in one place however full the
// list is.
//
// A screen that FLOWS its content must subtract this height first: the band is drawn last, over it.
constexpr int kHintBandH = 16;

// One line of button hints from `x`: the buttons (A, A+C, HOLD) in the accent and what they do
// in `verbs`. The colour is what sets each pair apart where a full band has one space between
// words. Every line that names buttons beside their verbs draws through this.
void drawButtonHint(Framebuffer& fb, int x, int y, const char* hint, Rgb565 verbs);
// The same, centred on the canvas: what a modal draws where a screen has its band.
void drawButtonHintCentered(Framebuffer& fb, int y, const char* hint, Rgb565 verbs);

void drawHintBand(Framebuffer& fb, const char* hint);

// The Hacker face's hint line (VISUAL_LANGUAGE §4.2): a rule with the secondary verbs
// left, words in ink-dim, and the one verb the screen exists for right-aligned in the accent.
// `secondary` may be null or empty. Unavailable dims the primary verb when it cannot
// fire right now. Its rule sits at kHackerHintRuleY, which is where a Hacker-face list
// has to stop.
constexpr int kHackerHintRuleY = kActiveH - 26;
void drawHackerHint(Framebuffer& fb, const char* secondary, const char* primary,
                    VerbState state = VerbState::Ready);

}  // namespace mal
