#include "core/app/game/peers_screen.h"

#include <cstdio>

#include "core/app/game/radio_band.h"
#include "core/app/game_internal.h"   // kPeerMaxRows
#include "core/render/canvas.h"
#include "core/render/font.h"
#include "core/render/framebuffer.h"
#include "core/render/palette.h"
#include "core/render/sprite.h"
#include "core/ui/layout.h"
#include "core/ui/theme.h"
#include "core/ui/widgets.h"
#include "generated/assets.h"

namespace mal {

namespace {
// Three blocks clear the body under the header rule, leaving room for the hint band.
constexpr int kPeerVisibleRows = 3;
}  // namespace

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
    const Rgb565 side = teamColor(row.crewRed);
    drawSpriteTinted(fb, row.crewRed ? ASSET_ICON_TEAM_RED : ASSET_ICON_TEAM_BLUE, 0,
                     kMargin + 6, crewY - 5, side);
    drawText(fb, kMargin + 28, crewY, row.crewName, side);
}

void PeersScreen::stepList(const PeersHost& host, int dir) {
    PeerRow rows[kPeerMaxRows];
    row_ = stepRow(row_, host.peerRows(rows, kPeerMaxRows), dir);
}

void PeersScreen::onButton(PeersHost& host, const ButtonEvent& ev) {
    if (ev.button == Button::C) { host.leaveToCarousel(); return; }
    PeerRow rows[kPeerMaxRows];
    const int n = host.peerRows(rows, kPeerMaxRows);
    if (n == 0) return;                        // empty state: A inert
    if (row_ >= n) row_ = 0;                   // the roster shrank under the cursor
    if (ev.button == Button::A) row_ = stepRow(row_, n, +1);
}

void PeersScreen::draw(Framebuffer& fb, const PeersHost& host) const {
    drawHeaderBand(fb, "PEERS");
    PeerRow rows[kPeerMaxRows];
    const int n = host.peerRows(rows, kPeerMaxRows);

    // Entering this screen raises LINK by itself, so the band is also the notice that this
    // device is announcing for an operator who keeps LINK off.
    const RadioBlock block = host.apEnabled() ? RadioBlock::Ap : RadioBlock::None;
    drawRadioBand(fb, block, "LINKING");

    if (n == 0) {
        drawRadioEmpty(fb, 54, block, {"LINK CANT RUN", "NOBODY MET YET"});
    } else {
        const int sel = row_ < n ? row_ : 0;
        const int scrollTop = listScrollTop(sel, n, kPeerVisibleRows);
        for (int v = 0; v < kPeerVisibleRows && scrollTop + v < n; ++v) {
            const PeerRow& row = rows[scrollTop + v];
            const int rowY = 52 + v * kPeerBlockH;
            const bool s = scrollTop + v == sel;
            drawPeerBlock(fb, row, rowY, s ? RowFocus::Focused : RowFocus::Resting);

            // LIVE vs. how many times we've met is the one thing that must survive
            // grayscale, so it's a word and a count, never a colour.
            char state[16];
            if (row.live) std::snprintf(state, sizeof(state), "LIVE");
            else std::snprintf(state, sizeof(state), "x%u",
                               static_cast<unsigned>(row.timesMet));
            drawText(fb, kActiveW - kMargin - textWidth(state), rowY, state,
                     row.live ? palColor(Pal::ACCENT) : palColor(Pal::INK_DIM));
            // Beside the state: the crew line below has no room for it.
            char rank[8];
            std::snprintf(rank, sizeof(rank), "R%u", static_cast<unsigned>(row.rank));
            drawText(fb, kActiveW - kMargin - textWidth(state) - 8 - textWidth(rank), rowY, rank,
                     palColor(Pal::INK_DIM));
        }
        drawScrollbar(fb, 52, kPeerVisibleRows * kPeerBlockH, n, scrollTop,
                      kPeerVisibleRows);
    }

    // Ambient discovery borrows the audit scan's radio window, so with the scan off
    // this screen is the ONLY place meetings happen. Saying so keeps a
    // LINK-on/AUDIT-off device from looking broken: the toggle works but has no
    // ambient airtime.
    if (host.linkAmbientStarved())
        drawText(fb, kMargin, kActiveH - 34, "AMBIENT NEEDS AUDIT SCAN",
                 palColor(Pal::WARN));

    drawHackerHint(fb, n > 0 ? "A NEXT" : "", "C BACK");
}

}  // namespace mal
