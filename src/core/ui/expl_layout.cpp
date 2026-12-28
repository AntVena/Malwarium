#include "core/ui/expl_layout.h"

#include "core/is_index.h"
#include "core/content/areas/area_defs.h"
#include "core/content/registry.h"
#include "core/render/framebuffer.h"
#include "core/render/palette.h"
#include "core/render/sprite.h"
#include "core/ui/gauges.h"

namespace mal {

void drawExplRowFocus(Framebuffer& fb, int y, int pitch) {
    fb.fillRect(2, y, kActiveW - 4, pitch - 2, palColor(Pal::TRACK));
    drawRowCursor(fb, 3, y + (pitch - 7) / 2, palColor(Pal::ACCENT));
}

Rgb565 explNameInk(RowFocus focus, int beat) {
    const bool lit = focus == RowFocus::Focused && pulseAt(beat) == PulsePhase::Bright;
    return palColor(lit ? Pal::ACCENT : Pal::INK);
}

void drawExplIconSlot(Framebuffer& fb, const SpriteData* icon, int rowY, int pitch) {
    const int y = rowY + (pitch - kRowIcon) / 2;
    if (icon) {
        drawSpriteTinted(fb, *icon, 0, kExplIconX, y, palColor(Pal::INK));
        return;
    }
    fb.fillRect(kExplIconX, y, kRowIcon, kRowIcon, palColor(Pal::TRACK));
    fb.fillRect(kExplIconX + 1, y + 1, kRowIcon - 2, kRowIcon - 2, palColor(Pal::PAPER));
}

const SpriteData* explSectorIcon(const ContentRegistry& reg, int areaIdx) {
    if (!isIndex(areaIdx, kAreaCount)) return nullptr;
    return reg.derivedSprite("ICON_SECTOR_", area(areaIdx).id);
}

}  // namespace mal
