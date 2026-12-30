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

// Why the focused row's B does nothing, over the band it is missing from: right under a description
// it would read as the last line of it.
constexpr int kHintReasonY = kActiveH - kHintBandH - 14;
void drawHintReason(Framebuffer& fb, const char* reason);

// A held B, in the header's right end, for a list whose band is full of what a tap does.
void drawHeaderHold(Framebuffer& fb, const char* hint);

}  // namespace mal
