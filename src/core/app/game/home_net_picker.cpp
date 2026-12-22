#include "core/app/game/home_net_picker.h"

#include <algorithm>
#include <cstdio>

#include "core/app/game_internal.h"   // kNetMaxRows, drawScrollbar
#include "core/app/operator.h"
#include "core/render/canvas.h"
#include "core/render/font.h"
#include "core/render/framebuffer.h"
#include "core/render/palette.h"
#include "core/ui/layout.h"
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
    // The radio has exactly ONE owner (platform RadioArbiter, priority AP >
    // CAPTURE > SCAN), so name whoever actually holds it rather than claiming
    // SCANNING unconditionally: an empty list means something completely
    // different when the 'Pedia AP has the radio than when nothing is in range.
    // Doubles as the notice that entering this screen arms the scan by itself, so
    // a player who deliberately keeps AUDIT off isn't surprised by a live radio.
    const bool starved = host.apEnabled() || host.captureHoldsRadio();
    const char* radioState = host.apEnabled()                 ? "AP HAS RADIO"
                             : host.captureHoldsRadio() ? "CAPTURE HAS RADIO"
                                                         : "SCANNING";
    // Alone on the context line: "CAPTURE HAS RADIO" is already 17 characters, and the
    // header band above has named the screen, so anything sharing this row overprints
    // it in exactly the case the message matters most.
    drawText(fb, kActiveW - kMargin - textWidth(radioState), kContextY, radioState,
             starved ? palColor(Pal::WARN) : palColor(Pal::INK_DIM));
    fb.fillRect(0, kContextRule, kActiveW, 1, palColor(Pal::TRACK));

    if (n == 0) {
        // Empty for two different reasons, and the screen says which, so a radio
        // that has not scanned never reads as nothing in range. Words, never
        // colour alone.
        drawText(fb, kMargin, 56, starved ? "SCAN CANT RUN" : "NO NETWORKS IN RANGE",
                 palColor(Pal::INK_DIM));
        drawText(fb, kMargin, 56 + kLineH,
                 host.apEnabled()                  ? "TURN OFF AP IN CFG"
                 : host.captureHoldsRadio() ? "CAPTURE IN PROGRESS"
                                             : "LISTENING...",
                 palColor(Pal::INK_DIM));
    } else {
        int sel = row_;
        if (sel >= n) sel = 0;
        int scrollTop = 0;
        if (n > kNetVisibleRows) {
            if (sel >= kNetVisibleRows) scrollTop = sel - kNetVisibleRows + 1;
            scrollTop = std::min(scrollTop, n - kNetVisibleRows);
        }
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
            drawLabelValue(fb, kMargin + 10, rowY, row.name,
                           s ? palColor(Pal::INK) : palColor(Pal::INK_DIM), seen,
                           palColor(Pal::INK_DIM), host.screenBeat(), scrollWhen(s));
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
