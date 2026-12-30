#include "core/app/game/hatch_reveal_screen.h"

#include <algorithm>

#include "tunables.h"
#include "core/render/canvas.h"
#include "core/render/font.h"
#include "core/render/framebuffer.h"
#include "core/render/palette.h"
#include "core/ui/widgets.h"
#include "core/render/sprite.h"

namespace mal {

void HatchRevealScreen::tick(HatchRevealHost& host) {
    const SpriteData* egg = host.hatchEggSprite();
    const int last = (egg ? egg->frames : 1) - 1;
    if (++beat_ >= last + kHatchRevealHoldBeats) host.completeHatch();
}

int HatchRevealScreen::frame(const HatchRevealHost& host) const {
    const SpriteData* egg = host.hatchEggSprite();
    return egg ? std::min(beat_, egg->frames - 1) : 0;
}

void HatchRevealScreen::draw(Framebuffer& fb, const HatchRevealHost& host) const {
    fb.clear(palColor(Pal::PAPER));
    const char* title = "HATCHING";
    drawTextCentered(fb, 20, title, palColor(Pal::INK));

    // The shell's own one-shot, played big and centred with nothing else on screen.
    if (const SpriteData* egg = host.hatchEggSprite())
        drawSpriteUpscaled(fb, centredAt(*egg, frame(host), kActiveW / 2, kActiveH / 2));
}

}  // namespace mal
