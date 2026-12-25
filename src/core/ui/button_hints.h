// button_hints.h: the lines that say what the buttons do.
//   UI_HINT_BAND     centred control hint in a filled strip at the canvas foot
#pragma once

#include "core/render/canvas.h"   // kActiveH: where the hint lines sit
#include "core/render/color.h"

namespace mal {

class Framebuffer;

// Whether a verb the screen names can fire right now.
enum class VerbState : uint8_t { Ready, Unavailable };

// UI_HINT_BAND: the control hint, centred in a filled strip pinned to the foot of
// the canvas. The fill sets the band apart from the list. Bare text a row-pitch
// under a list reads as another entry even when dimmed, because readers scan shape
// first.
//
// Pinned to the bottom rather than following the content, so it lands in the same
// place whether the list above it is full or half empty. Consumers: the list and
// picker screens that end in one (EXPL, SHOP, TITLE).
//
// The height is named because a screen that FLOWS its content (STAT's prose pages
// size each row to the text it holds) must subtract the band's height before
// laying anything out. The band is drawn last, so a page that ignores it
// overprints its strip.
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
