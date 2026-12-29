#include "core/ui/peer_block.h"

#include <cstdio>

#include "core/render/font.h"
#include "core/render/framebuffer.h"
#include "core/render/palette.h"
#include "core/render/sprite.h"
#include "core/ui/theme.h"

namespace mal {

void drawPeerBlock(Framebuffer& fb, const PeerRow& row, int y, RowFocus focus) {
    if (focus == RowFocus::Focused) drawRowCursor(fb, 2, y + 1, palColor(Pal::ACCENT));
    drawText(fb, kMargin, y, row.tag[0] ? row.tag : "UNKNOWN OP",
             palColor(focus == RowFocus::Focused ? Pal::INK : Pal::INK_DIM));
    // An operator between pets broadcasts none.
    char pet[40];
    if (row.petName[0])
        std::snprintf(pet, sizeof(pet), "%s  %s", row.petName,
                      stageName(static_cast<Stage>(row.stage)));
    else
        std::snprintf(pet, sizeof(pet), "NO PET");
    drawText(fb, kMargin + 6, y + kLineH, pet, palColor(Pal::INK_DIM));
    // The CREW screen's three channels: the name, the side's glyph and its colour.
    const int crewY = y + kLineH * 2;
    if (!row.crewName[0]) {
        drawText(fb, kMargin + 6, crewY, "NO CREW", palColor(Pal::INK_DIM));
        return;
    }
    const Rgb565 side = teamColor(row.team);
    drawSpriteTinted(fb, teamGlyph(row.team), 0,
                     kMargin + 6, crewY - 5, side);
    drawText(fb, kMargin + 28, crewY, row.crewName, side);
}

void drawAmbientNote(Framebuffer& fb) {
    drawText(fb, kMargin, kAmbientNoteY, "AMBIENT NEEDS AUDIT SCAN", palColor(Pal::WARN));
}

}  // namespace mal
