// spec_sheet.cpp: the shared name / readout / prose panel (see spec_sheet.h).
#include "core/ui/spec_sheet.h"

#include <algorithm>

#include "core/render/font.h"
#include "core/render/framebuffer.h"
#include "core/render/palette.h"
#include "core/ui/layout.h"
#include "core/ui/widgets.h"

namespace mal {

int proseLineCount(int w, const char* prose) {
    return (prose && prose[0]) ? textWrapLines(prose, w) : 0;
}

int drawSpecSheet(Framebuffer& fb, int x, int y, int w, int maxY, const SpecSheet& s) {
    int cy = y;

    if (s.name && s.name[0]) {
        drawText(fb, x, cy, s.name, palColor(Pal::INK));
        if (s.tag && s.tag[0])
            drawText(fb, x + w - textWidth(s.tag), cy, s.tag, s.tagColor);
        cy += kLineH;
    }

    // The readout takes exactly the height it needs: reserved, never clipped, so a
    // magnitude can't be the thing that falls off the bottom.
    if (s.rowCount > 0) {
        cy = drawSpecGrid(fb, {x, cy, w}, s.rows, s.rowCount, kLineH);
        cy += kSpecBlockGap;
    }

    // Prose gets whatever is left.
    const int total = proseLineCount(w, s.prose);
    const int room = (maxY - cy) / kLineH;
    if (total > 0 && room > 0) {
        const int first = std::clamp(s.proseScroll, 0, total - 1);
        cy = drawTextWrapped(fb, {x, cy, w, kLineH, room, first},
                             {s.prose, palColor(Pal::INK)});
    }
    return cy;
}

}  // namespace mal
