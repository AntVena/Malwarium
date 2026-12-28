#include "core/ui/spec_sheet.h"

#include <algorithm>

#include "core/render/font.h"
#include "core/render/framebuffer.h"
#include "core/render/palette.h"
#include "core/ui/layout.h"

namespace mal {

namespace {

int proseTop(int w, int y, const SpecRows& spec) {
    return spec.count > 0 ? y + gridLines(w, spec) * kLineH + kSpecBlockGap : y;
}

}  // namespace

int specProseRoom(int w, int y, int maxY, const SpecRows& spec) {
    return std::max(0, (maxY - proseTop(w, y, spec)) / kLineH);
}

int proseLineCount(int w, const char* prose) {
    return (prose && prose[0]) ? textWrapLines(prose, w) : 0;
}

int drawSpecSheet(Framebuffer& fb, TextLine at, int maxY, const SpecRows& spec, const char* prose,
                  int proseScroll) {
    drawSpecGrid(fb, at, spec, kLineH);
    const int top = proseTop(at.w, at.y, spec);
    const int total = proseLineCount(at.w, prose);
    const int room = specProseRoom(at.w, at.y, maxY, spec);
    if (total == 0 || room == 0) return top;
    return drawTextWrapped(fb,
                           {at.x, top, at.w, kLineH, room, std::clamp(proseScroll, 0, total - 1)},
                           {prose, palColor(Pal::INK)});
}

}  // namespace mal
