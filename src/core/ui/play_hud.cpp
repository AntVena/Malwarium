#include "core/ui/play_hud.h"

#include <cstdio>

#include "core/render/canvas.h"
#include "core/render/font.h"
#include "core/render/framebuffer.h"
#include "core/render/palette.h"
#include "core/ui/layout.h"
#include "core/ui/widgets.h"

namespace mal {

// The right column of a played board's footer: what the run is FOR, the one thing its
// contexts don't share. A cabinet banks a score against its line; a MAINT run counts
// the disk down live, and either the Bits it is earning or the Fragmentation it is worth
// below that. It climbs as the run goes rather than arriving afterwards: that is the
// whole reason to keep playing.
void drawPlayHudWorth(Framebuffer& fb, const PlayHud& hud) {
    char line[24];
    auto right = [&](int y, Rgb565 c) {
        drawText(fb, kActiveW - kMargin - textWidth(line), y, line, c);
    };
    if (hud.arcade) {
        std::snprintf(line, sizeof(line), "GOAL %d", hud.scoreMax);
        right(182, palColor(Pal::INK_DIM));
        std::snprintf(line, sizeof(line), "SCORE %d", hud.score);
        right(196, hud.score > 0 ? palColor(Pal::CALM) : palColor(Pal::INK_DIM));
        return;
    }
    std::snprintf(line, sizeof(line), "FRAG %d", hud.fragNow);
    right(182, hud.fragOff > 0 ? palColor(Pal::CALM) : palColor(Pal::INK_DIM));
    const bool bitsLine = hud.bits > 0 || hud.paysBits;
    if (bitsLine) std::snprintf(line, sizeof(line), "+%d B", hud.bits);
    else std::snprintf(line, sizeof(line), "-%d FRAG", hud.fragOff);
    right(196, (bitsLine ? hud.bits : hud.fragOff) > 0 ? palColor(Pal::CALM)
                                                       : palColor(Pal::INK_DIM));
}

void drawThreatBlock(Framebuffer& fb, int x, int y, int w, int h) {
    const Rgb565 hot = palColor(Pal::HOT);
    fb.fillRect(x, y, w, h, palColor(Pal::PAPER));
    strokeRect(fb, {x, y, w, h}, 1, hot);
    // A square cross in the middle of the frame, two pixels wide so it holds its shape at
    // x1.75: a cross stretched corner to corner of a block this flat reads as an envelope.
    const int cross = h - 2;
    const int cx = x + (w - cross) / 2, cy = y + 1;
    for (int d = 0; d < cross; ++d) {
        fb.fillRect(cx + d, cy + d, 2, 1, hot);
        fb.fillRect(cx + cross - 1 - d, cy + d, 2, 1, hot);
    }
}

}  // namespace mal
