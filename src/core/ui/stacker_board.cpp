#include "core/ui/stacker_board.h"

#include <cstdio>

#include "core/model/stacker.h"
#include "core/render/canvas.h"
#include "core/render/font.h"
#include "core/render/framebuffer.h"
#include "core/render/palette.h"
#include "core/ui/layout.h"
#include "core/ui/widgets.h"

namespace mal {

void drawStackerBoard(Framebuffer& fb, const Stacker& s, const PlayHud& hud) {
    drawHeaderBand(fb, hud.title);

    // Drawn bottom-up: row 0 is the base, so it sits at the FOOT of the well and the run
    // climbs toward the header. Cells are WIDE and short (a disk block, not a tile), and
    // their size is derived from the grid rather than typed twice, so changing
    // kStackerCols/kStackerRows can't desync the drawing from the rules. One row more
    // than the grid is laid out: the open row above the well the intruder starts in.
    constexpr int kWellTop = 30;
    constexpr int kWellBottom = 176;
    constexpr int kCellH = (kWellBottom - kWellTop) / (kStackerRows + 1);
    constexpr int kCellW = 28;
    constexpr int kGap = 2;
    constexpr int kX0 = (kActiveW - kStackerCols * kCellW) / 2;
    // Bottom-align the grid in the well, so any rounding in kCellH is slack at the TOP
    // (against the header) rather than a floating stack with a gap under its base row.
    const int y0 = kWellBottom - (kStackerRows + 1) * kCellH;

    auto cellAt = [&](int r, int c, int& x, int& y) {
        x = kX0 + c * kCellW;
        y = y0 + (kStackerRows - r) * kCellH;   // row 0 at the bottom
    };

    for (int r = 0; r < kStackerRows; ++r)
        for (int c = 0; c < kStackerCols; ++c) {
            int x, y;
            cellAt(r, c, x, y);
            // The well floor: empty space still reads as somewhere blocks GO.
            fb.fillRect(x + kGap, y + kGap, kCellW - 2 * kGap, kCellH - 2 * kGap,
                        palColor(Pal::TRACK));
            if (!s.locked(r, c)) continue;
            fb.fillRect(x + kGap, y + kGap, kCellW - 2 * kGap, kCellH - 2 * kGap,
                        palColor(Pal::ACCENT));
        }

    // Each intruder's drop line: a dotted guide down its column to the top of the wall
    // there, so where it will hit is read off the board rather than worked out. Dotted
    // rather than solid so it never reads as a block in grayscale. An intruder still
    // queued above the open row is a small down-pointing wedge over its column, in the
    // gap under the header: where the next one comes from, not yet when.
    for (int i = 0; i < s.threatCount(); ++i) {
        const int col = s.threatCol(i), row = s.threatRow(i);
        if (row > kStackerRows) {
            const int mx = kX0 + col * kCellW + kCellW / 2;
            for (int k = 0; k < 3; ++k)
                fb.fillRect(mx - 3 + k, y0 - 6 + k, 6 - 2 * k, 1, palColor(Pal::HOT));
            continue;
        }
        int ix, iy;
        cellAt(row, col, ix, iy);
        if (row > s.height(col)) {
            int fx, fy;
            cellAt(s.height(col), col, fx, fy);
            for (int y = iy + kCellH; y < fy + kCellH; y += 3)
                fb.fillRect(ix + kCellW / 2 - 1, y, 2, 1, palColor(Pal::INK_DIM));
        }

        drawThreatBlock(fb, ix + kGap, iy + kGap, kCellW - 2 * kGap, kCellH - 2 * kGap);
    }

    // The two budgets, as pip bars in the gutters either side of the well, filled from
    // the floor up: locks left on the LEFT, one solid pip each (a spent one is an empty
    // slot, so the bar reads as a supply running down), and intruders still to stop on
    // the RIGHT, one hollow pip each. The shape, not the side's colour, is what says
    // which bar is the threat. Drops share the cells' row pitch; intruders run at half
    // of it, since a ground lock can call several.
    {
        constexpr int kPipW = 6;
        const int lx = (kX0 - kPipW) / 2;
        const int rx = kX0 + kStackerCols * kCellW + (kX0 - kPipW) / 2;
        for (int i = 0; i < kStackerDrops; ++i) {
            const int py = kWellBottom - (i + 1) * kCellH + kGap;
            fb.fillRect(lx, py, kPipW, kCellH - 2 * kGap,
                        palColor(i < s.dropsLeft() ? Pal::ACCENT : Pal::TRACK));
        }
        constexpr int kThreatPitch = kCellH / 2;
        for (int i = 0; i < s.threatCount(); ++i) {
            const int py = kWellBottom - (i + 1) * kThreatPitch + 1;
            strokeRect(fb, {rx, py, kPipW, kThreatPitch - 2}, 1, palColor(Pal::HOT));
        }
    }

    // The run in hand: an OUTLINE, not a fill. Filled means committed everywhere else on
    // this board, so the distinction survives grayscale without needing a second colour,
    // and its own motion is what says the run is live: no blink, which at this cadence
    // would only read as flicker.
    if (s.running() && s.dropsLeft() > 0)
        for (int c = s.left(); c < s.left() + s.width(); ++c) {
            int x, y;
            cellAt(s.row(), c, x, y);
            strokeRect(fb, {x + kGap, y + kGap, kCellW - 2 * kGap, kCellH - 2 * kGap}, 1,
                       palColor(Pal::INK));
        }

    // The status/control pair below the well is a live HUD, not a static hint: its
    // right column changes every drop (SCORE or FRAG) rather than naming a fixed
    // button set, which is why it isn't drawHintBand. But every OTHER screen's
    // footer sits on the same TRACK-filled band, and this one was bare background:
    // the one place in the app that band vanishes the moment play starts.
    fb.fillRect(0, 178, kActiveW, kActiveH - 178, palColor(Pal::TRACK));

    char line[40];
    if (s.running()) {
        // The two gutter bars in numbers: locks left, and the intruders still to stop
        // (queued ones included). FOES rather than INTRUDERS so both fit beside the
        // right column; the hand needs no number, the run's outline is it.
        std::snprintf(line, sizeof(line), "DROPS %d  FOES %d", s.dropsLeft(),
                      s.threatCount());
        drawText(fb, kMargin, 182, line, palColor(Pal::INK_DIM));
        drawText(fb, kMargin, 196, s.dropsLeft() > 0 ? "B DROP    C STOP" : "HOLD ON   C STOP",
                 palColor(Pal::ACCENT));
    } else if (s.won()) {
        drawText(fb, kMargin, 182, "LINE HELD.", palColor(Pal::CALM));
        drawText(fb, kMargin, 196, "ANY BUTTON", palColor(Pal::ACCENT));
    } else {
        drawText(fb, kMargin, 182, "BREACH!", palColor(Pal::HOT));
        drawText(fb, kMargin, 196, "ANY BUTTON", palColor(Pal::ACCENT));
    }
    drawPlayHudWorth(fb, hud);
}

}  // namespace mal
