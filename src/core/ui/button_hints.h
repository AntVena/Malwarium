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

// The Hacker face's hint line (VISUAL_LANGUAGE §4.2): the secondary verbs left, in ink-dim, and the
// verb the screen exists for right, in the accent, dimmed when it cannot fire. `secondary` may be
// null. A list stops at its rule.
constexpr int kHackerHintRuleY = kActiveH - 26;
void drawHackerHint(Framebuffer& fb, const char* secondary, const char* primary,
                    VerbState state = VerbState::Ready);

// A held B on a Hacker list, in the header's right end: the hint line is full of what a tap does.
void drawHeaderHold(Framebuffer& fb, const char* hint);

}  // namespace mal
