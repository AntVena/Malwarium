#include "core/app/game/peers_screen.h"

#include <cstdio>

#include "core/app/game/radio_band.h"
#include "core/app/settings.h"
#include "core/render/canvas.h"
#include "core/render/font.h"
#include "core/render/framebuffer.h"
#include "core/render/palette.h"
#include "core/render/sprite.h"
#include "core/ui/layout.h"
#include "core/ui/peer_block.h"
#include "core/ui/theme.h"
#include "core/ui/button_hints.h"
#include "core/ui/widgets.h"

namespace mal {

namespace {
// Three blocks clear the body under the header rule, leaving room for the hint band.
constexpr int kPeerVisibleRows = 3;
// The newest this many are listed (Airwaves::peerRows). The card keeps everyone.
constexpr int kPeerMaxRows = 64;
}  // namespace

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
    const RadioBlock block = host.settingsRecord().ap ? RadioBlock::Ap : RadioBlock::None;
    drawRadioBand(fb, block, "LINKING");

    if (n == 0) {
        drawRadioEmpty(fb, 54, block, {"LINK CANT RUN", "NOBODY MET YET"});
    } else {
        const int sel = row_ < n ? row_ : 0;
        const int scrollTop = listScrollTop(sel, n, kPeerVisibleRows);
        for (int v = 0; v < kPeerVisibleRows && scrollTop + v < n; ++v) {
            const PeerRow& row = rows[scrollTop + v];
            const int rowY = 52 + v * kPeerBlockH;
            drawPeerBlock(fb, row, rowY, rowFocus(scrollTop + v, sel));

            // LIVE vs. how many times we've met is the one thing that must survive
            // grayscale, so it's a word and a count, never a colour.
            char state[16];
            if (row.live) std::snprintf(state, sizeof(state), "LIVE");
            else std::snprintf(state, sizeof(state), "x%u",
                               static_cast<unsigned>(row.timesMet));
            const int stateX = drawTextRight(
                fb, rowY, state, palColor(row.live ? Pal::ACCENT : Pal::INK_DIM));
            // Beside the state: the crew line below has no room for it.
            char rank[8];
            std::snprintf(rank, sizeof(rank), "R%u", static_cast<unsigned>(row.rank));
            drawText(fb, stateX - 8 - textWidth(rank), rowY, rank,
                     palColor(Pal::INK_DIM));
        }
        drawScrollbar(fb, 52, kPeerVisibleRows * kPeerBlockH, n, scrollTop,
                      kPeerVisibleRows);
    }

    if (host.linkAmbientStarved()) drawAmbientNote(fb);

    drawHackerHint(fb, n > 0 ? "A NEXT" : "", "C BACK");
}

}  // namespace mal
