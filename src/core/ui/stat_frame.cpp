#include "core/ui/stat_frame.h"

#include <cstdio>

#include "core/render/canvas.h"
#include "core/render/framebuffer.h"
#include "core/render/palette.h"
#include "core/ui/stat_pages.h"
#include "core/ui/button_hints.h"
#include "core/ui/widgets.h"

namespace mal {

void drawStatHeader(Framebuffer& fb, const char* title, StatPager pager) {
    drawHeaderBand(fb, title);
    for (int i = 0; i < pager.count; ++i) {
        const int x = kActiveW - 8 - (pager.count - i) * 8;
        fb.fillRect(x, 8, 4, 4, i == pager.index ? palColor(Pal::INK) : palColor(Pal::INK_DIM));
    }
}

void drawStatHintBand(Framebuffer& fb, int window, int windows) {
    char hint[32];
    if (windows > 1)
        std::snprintf(hint, sizeof(hint), "B MORE %d/%d  HOLD B INDEX", window, windows);
    else
        std::snprintf(hint, sizeof(hint), "A PAGE  HOLD B INDEX");
    drawHintBand(fb, hint);
}

}  // namespace mal
