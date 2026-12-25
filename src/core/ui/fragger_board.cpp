#include "core/ui/fragger_board.h"

#include <cstdio>

#include "core/model/fragger.h"
#include "core/render/canvas.h"
#include "core/render/font.h"
#include "core/render/framebuffer.h"
#include "core/render/palette.h"
#include "core/ui/layout.h"
#include "core/ui/button_hints.h"
#include "core/ui/widgets.h"

namespace mal {

void drawFraggerBoard(Framebuffer& fb, const Fragger& f, const PlayHud& hud, int shotLane,
                      int shotRow) {
    drawHeaderBand(fb, hud.title);

    // The lanes of wide, short disk blocks over a scan head, the Stacker well's cell
    // shape turned into a fall. Lanes are as wide as the run's count allows, so fewer
    // of them means bigger targets rather than a narrow strip in the middle. Every state
    // differs by SHAPE so the board reads in grayscale: an empty slot is plain track, a
    // file a solid block, a fragment the threat block.
    constexpr int kMaxLaneW = 48;
    constexpr int kRowH = 13;
    constexpr int kInset = 2;
    constexpr int kTop = 28;
    constexpr int kHeadY = kTop + kFraggerRows * kRowH + 2;
    constexpr int kHeadH = 8;
    constexpr int kBlockH = kRowH - 2 * kInset;
    const int lanes = f.lanes();
    const int laneW = (kActiveW - 2 * kMargin) / lanes < kMaxLaneW
                           ? (kActiveW - 2 * kMargin) / lanes : kMaxLaneW;
    const int x0 = (kActiveW - lanes * laneW) / 2;
    const int blockW = laneW - 2 * kInset;

    auto blockX = [&](int lane) { return x0 + lane * laneW + kInset; };
    auto blockY = [&](int row) { return kTop + row * kRowH + kInset; };

    for (int r = 0; r < kFraggerRows; ++r)
        for (int l = 0; l < lanes; ++l) {
            const int x = blockX(l), y = blockY(r);
            switch (f.cell(r, l)) {
                case Fragger::Cell::Empty:
                    fb.fillRect(x, y, blockW, kBlockH, palColor(Pal::TRACK));
                    break;
                case Fragger::Cell::File:
                    fb.fillRect(x, y, blockW, kBlockH, palColor(Pal::CALM));
                    break;
                case Fragger::Cell::Fragment:
                    drawThreatBlock(fb, x, y, blockW, kBlockH);
                    break;
            }
        }

    // The beam, from the head up to whatever stopped it: the top of the disk for a shot
    // that met nothing. It stays until the next row falls, which at this cadence is the
    // difference between seeing the shot and having to take it on trust.
    if (shotLane >= 0) {
        const int bx = x0 + shotLane * laneW + laneW / 2 - 1;
        const int top = shotRow >= 0 ? blockY(shotRow) + kBlockH : kTop;
        fb.fillRect(bx, top, 2, kHeadY - top, palColor(Pal::ACCENT));
    }

    // The scan head: a wide base with a muzzle, solid ACCENT. The one thing on the
    // board that moves on a press. A run that crashed marks the lane it crashed in.
    if (f.running()) {
        const int hx = x0 + f.lane() * laneW + kInset;
        fb.fillRect(hx, kHeadY + 3, blockW, kHeadH - 3, palColor(Pal::ACCENT));
        fb.fillRect(hx + blockW / 2 - 3, kHeadY, 6, 3, palColor(Pal::ACCENT));
    } else if (f.crashLane() >= 0) {
        fb.fillRect(x0 + f.crashLane() * laneW + kInset, kHeadY, blockW, kHeadH,
                    palColor(Pal::HOT));
    }

    // The live HUD on the footer band, the Stacker's layout: the run on the left, what
    // it is worth on the right.
    fb.fillRect(0, 178, kActiveW, kActiveH - 178, palColor(Pal::TRACK));
    char line[40];
    if (f.running()) {
        std::snprintf(line, sizeof(line), "HITS %d  CATCH %d", f.hits(), f.caught());
        drawText(fb, kMargin, 182, line, palColor(Pal::INK_DIM));
        drawButtonHint(fb, kMargin, 196, "A/C MOVE  B FIRE", palColor(Pal::INK));
    } else {
        drawText(fb, kMargin, 182, "FRAGMENT LANDED.", palColor(Pal::HOT));
        drawText(fb, kMargin, 196, "ANY BUTTON", palColor(Pal::ACCENT));
    }
    drawPlayHudWorth(fb, hud);
}

}  // namespace mal
