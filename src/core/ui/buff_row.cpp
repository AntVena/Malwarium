#include "core/ui/buff_row.h"

#include "core/render/font.h"
#include "core/render/framebuffer.h"
#include "core/render/palette.h"
#include "core/render/sprite.h"
#include "core/ui/layout.h"

namespace mal {

std::vector<BuffMark> buffRow(std::vector<BuffMark> armed, int x, int y) {
    // A full row trades its last place for the count of what it leaves out.
    if (const int held = static_cast<int>(armed.size()); held > kBuffMarksMax) {
        const int shown = kBuffMarksMax - 1;
        armed.erase(armed.begin() + shown, armed.end());
        BuffMark rest{nullptr, ""};
        std::snprintf(rest.text, sizeof rest.text, "+%d", held - shown);
        armed.push_back(rest);
    }
    for (BuffMark& m : armed) {
        m.x = x;
        m.y = y;
        x += (m.icon ? m.icon->frameW : 0) + (m.icon && m.text[0] ? 2 : 0) + textWidth(m.text) + 4;
    }
    return armed;
}

void drawBuffRow(Framebuffer& fb, const std::vector<BuffMark>& row) {
    for (const BuffMark& m : row) {
        const int mid = m.y + kRowIcon / 2;
        if (m.icon && m.text[0]) {
            drawSpriteTinted(fb, *m.icon, 0, m.x, mid - m.icon->h / 2, palColor(Pal::CALM));
            drawText(fb, m.x + m.icon->frameW + 2, mid - kFontH / 2, m.text, palColor(Pal::CALM));
        } else if (m.icon) {
            drawSprite(fb, *m.icon, 0, m.x, m.y);
        } else {
            drawText(fb, m.x, mid - kFontH / 2, m.text, palColor(Pal::INK));
        }
    }
}

}  // namespace mal
