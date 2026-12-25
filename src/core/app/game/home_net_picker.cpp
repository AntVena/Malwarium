#include "core/app/game/home_net_picker.h"

#include <cstdio>

#include "core/app/game/radio_band.h"
#include "core/app/game_internal.h"   // kNetMaxRows
#include "core/app/operator.h"
#include "core/app/settings.h"
#include "core/render/font.h"
#include "core/render/framebuffer.h"
#include "core/render/palette.h"
#include "core/ui/layout.h"
#include "core/ui/button_hints.h"
#include "core/ui/widgets.h"

namespace mal {

namespace {
// The picker window. Each row is a name line plus room for the HOME/LIVE sub-tags
// beneath it; six of them clear the body between the header rule and the hint band.
constexpr int kNetRowPitch = kFontH + 14;
constexpr int kNetVisibleRows = 6;
}  // namespace

void HomeNetPicker::step(const HomeNetHost& host, int dir) {
    CrewNetRow rows[kNetMaxRows];
    row_ = stepRow(row_, host.crewNetworkRows(rows, kNetMaxRows), dir);
}

bool HomeNetPicker::choose(HomeNetHost& host) {
    CrewNetRow rows[kNetMaxRows];
    const int n = host.crewNetworkRows(rows, kNetMaxRows);
    if (n == 0) return false;
    if (row_ >= n) row_ = 0;
    host.setHomeNetwork(rows[row_].key, rows[row_].name);
    return true;
}

void HomeNetPicker::draw(Framebuffer& fb, const HomeNetHost& host) const {
    drawHeaderBand(fb, "HOME NET");
    CrewNetRow rows[kNetMaxRows];
    const int n = host.crewNetworkRows(rows, kNetMaxRows);
    // Entering this screen arms the scan by itself, so the band is also the notice that
    // the radio is live for a player who keeps AUDIT off.
    const RadioBlock block = host.settingsRecord().ap           ? RadioBlock::Ap
                             : host.captureHoldsRadio() ? RadioBlock::Capture
                                                        : RadioBlock::None;
    drawRadioBand(fb, block, "SCANNING");

    if (n == 0) {
        drawRadioEmpty(fb, 56, block, {"SCAN CANT RUN", "NO NETWORKS IN RANGE"});
    } else {
        const int sel = row_ < n ? row_ : 0;
        const int scrollTop = listScrollTop(sel, n, kNetVisibleRows);
        for (int v = 0; v < kNetVisibleRows && scrollTop + v < n; ++v) {
            const CrewNetRow& row = rows[scrollTop + v];
            const int rowY = 52 + v * kNetRowPitch;
            const bool s = scrollTop + v == sel;
            if (s) drawRowCursor(fb, 2, rowY + 1, palColor(Pal::ACCENT));
            // Sighting count doubles as the "is this really home?" evidence, and is
            // the grayscale-safe ordering cue for the sort. A network in range that
            // no walk has resolved yet has no tally, so it shows NEW.
            char seen[16];
            if (row.count == 0) std::snprintf(seen, sizeof(seen), "NEW");
            else std::snprintf(seen, sizeof(seen), "x%u",
                               static_cast<unsigned>(row.count));
            drawLabelValue(fb, kMargin + 10, rowY,
                           {row.name, s ? palColor(Pal::INK) : palColor(Pal::INK_DIM)},
                           {seen, palColor(Pal::INK_DIM)}, host.screenBeat(),
                           scrollWhen(s));
            // No LIVE tag: every row on this screen is in range by construction, so
            // the tag would mark nothing. HOME still needs saying: it's the one
            // row whose meaning differs. Word, never colour alone.
            if (row.key == host.operatorRecord().homeNetworkKey)
                drawText(fb, kMargin + 10, rowY + kFontH + 2, "HOME",
                         palColor(Pal::ACCENT));
        }
        drawScrollbar(fb, 52, kNetVisibleRows * kNetRowPitch, n, scrollTop,
                      kNetVisibleRows);
    }

    drawHackerHint(fb, "A NEXT  C BACK", "B SET",
                   n > 0 ? VerbState::Ready : VerbState::Unavailable);
}

}  // namespace mal
