#include "core/app/game/radio_band.h"

#include "core/render/canvas.h"
#include "core/render/font.h"
#include "core/render/framebuffer.h"
#include "core/render/palette.h"
#include "core/ui/layout.h"

namespace mal {

void drawRadioBand(Framebuffer& fb, RadioBlock block, const char* running) {
    const char* state = block == RadioBlock::Ap        ? "AP HAS RADIO"
                        : block == RadioBlock::Capture ? "CAPTURE HAS RADIO"
                                                       : running;
    // Alone on the line: the title above has named the screen, and a label beside the
    // longest of these would touch it.
    drawText(fb, kActiveW - kMargin - textWidth(state), kContextY, state,
             palColor(block == RadioBlock::None ? Pal::INK_DIM : Pal::WARN));
    fb.fillRect(0, kContextRule, kActiveW, 1, palColor(Pal::TRACK));
}

void drawRadioEmpty(Framebuffer& fb, int y, RadioBlock block, const RadioEmptyCopy& copy) {
    drawText(fb, kMargin, y, block == RadioBlock::None ? copy.nobody : copy.blocked,
             palColor(Pal::INK_DIM));
    drawText(fb, kMargin, y + kLineH,
             block == RadioBlock::Ap        ? "TURN OFF AP IN CFG"
             : block == RadioBlock::Capture ? "CAPTURE IN PROGRESS"
                                            : copy.detail,
             palColor(Pal::INK_DIM));
}

}  // namespace mal
