// hatch_board.h: what the hatch minigames' boards share: the rows their text sits on, and how a
// finished run says what it did for the egg.
#pragma once

namespace mal {

class Framebuffer;

namespace hatch_board {
constexpr int kTitleY = 14;
constexpr int kVerdictY = 30;
constexpr int kEffectY = 186;
constexpr int kHintY = 204;
}  // namespace hatch_board

struct HatchGain {
    enum class Kind { None, Sooner, Halved, Now };
    Kind kind = Kind::None;
    int minutes = 0;   // Sooner: off the clock
};

// Sooner by `minutes`, or None at 0.
HatchGain hatchSooner(int minutes);

// The line at kEffectY: lit for a gain, dim for none.
void drawHatchGain(Framebuffer& fb, const HatchGain& gain);

}  // namespace mal
