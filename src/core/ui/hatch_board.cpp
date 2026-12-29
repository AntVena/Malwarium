#include "core/ui/hatch_board.h"

#include <cstdio>

#include "core/render/font.h"
#include "core/render/palette.h"
#include "core/ui/widgets.h"

namespace mal {

HatchGain hatchSooner(int minutes) {
    return {minutes > 0 ? HatchGain::Kind::Sooner : HatchGain::Kind::None, minutes};
}

void drawHatchGain(Framebuffer& fb, const HatchGain& gain) {
    // Said as what happens to the EGG, in words a first-time player already has: this is the first
    // verdict the device ever shows, and "incubation" is not one of them.
    char line[32];
    switch (gain.kind) {
        case HatchGain::Kind::None:
            std::snprintf(line, sizeof(line), "HATCHES ON ITS OWN CLOCK");
            break;
        case HatchGain::Kind::Sooner:
            std::snprintf(line, sizeof(line), "HATCHES %d MIN SOONER", gain.minutes);
            break;
        case HatchGain::Kind::Halved:
            std::snprintf(line, sizeof(line), "HATCHES TWICE AS FAST");
            break;
        case HatchGain::Kind::Now:
            std::snprintf(line, sizeof(line), "HATCHING NOW");
            break;
    }
    drawTextCentered(fb, hatch_board::kEffectY, line,
                     palColor(gain.kind == HatchGain::Kind::None ? Pal::INK_DIM : Pal::ACCENT));
}

}  // namespace mal
