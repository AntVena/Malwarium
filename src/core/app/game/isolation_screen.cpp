#include "core/app/game/isolation_screen.h"

#include <cstdio>

#include "tunables.h"
#include "core/render/canvas.h"
#include "core/render/font.h"
#include "core/render/framebuffer.h"
#include "core/render/palette.h"
#include "core/ui/button_hints.h"
#include "core/ui/widgets.h"
#include "core/model/isolation.h"

namespace mal {

namespace {

// In ACTIVE pixels, drawn at x1: a 12px cell keeps the worm, the wall and the byte on whole
// pixels.
constexpr int kCell = 12;
constexpr int kBoardW = kIsolationCols * kCell;
constexpr int kBoardH = kIsolationRows * kCell;
constexpr int kBoardX = (kActiveW - kBoardW) / 2;
constexpr int kBoardY = 46;
constexpr int kWall = 2;          // the buffer wall, drawn just outside the play area

// Where the Clutch Pick, the other hatch minigame, puts its text.
constexpr int kTitleY = 14;
constexpr int kVerdictY = 30;
constexpr int kEffectY = 186;
constexpr int kHintY = 204;

int cellX(int cell) { return kBoardX + (cell % kIsolationCols) * kCell; }
int cellY(int cell) { return kBoardY + (cell / kIsolationCols) * kCell; }

}  // namespace

void isolationWorth(char* out, size_t cap, const Isolation& run, bool arcade) {
    if (arcade)
        std::snprintf(out, cap, "%d BYTES   GOAL %d", run.dots(), kArcadeIsolationWinBytes);
    else if (run.running())
        std::snprintf(out, cap, "-%d MIN   %d TO CLEAN", run.dots(), run.goal() - run.dots());
    else if (run.clean())
        std::snprintf(out, cap, "HATCHING NOW");
    else if (run.dots() == 0)
        std::snprintf(out, cap, "HATCHES ON ITS OWN CLOCK");
    else
        std::snprintf(out, cap, "HATCHES %d MIN SOONER", run.dots());
}

void IsolationScreen::onButton(IsolationHost& host, const ButtonEvent& ev) {
    if (host.onGameBriefInput(ev)) return;
    Isolation& run = host.liveIsolation();
    if (!run.running()) {
        // C is disabled, as on every hatch screen: there is no pet to go back to.
        if (ev.button == Button::B) host.finishIsolation();
        return;
    }
    // The outer buttons steer, so left is left. A run ends by crashing or finishing, and not by B.
    if (ev.button == Button::A) run.turnLeft();
    else if (ev.button == Button::C) run.turnRight();
}

// --- Render ----------------------------------------------------------------

void IsolationScreen::draw(Framebuffer& fb, const IsolationHost& host) const {
    if (host.gameBriefOpen()) { host.drawGameBrief(fb); return; }
    const Isolation& run = host.isolation();
    fb.clear(palColor(Pal::PAPER));

    drawTextCentered(fb, kTitleY, "ISOLATION PROTOCOL", palColor(Pal::INK));

    // The wall is lethal, so it is drawn outside the play area: a cell against it is whole.
    const Rgb565 ink = palColor(Pal::INK);
    strokeRect(fb, {kBoardX - kWall, kBoardY - kWall, kBoardW + 2 * kWall, kBoardH + 2 * kWall},
               kWall, ink);

    // The loose byte is HOLLOW against the worm's solid, which holds at any brightness.
    if (run.running())
        strokeRect(fb, {cellX(run.dot()) + 2, cellY(run.dot()) + 2, 8, 8}, 2, ink);

    // Tail first, so the head lands on its own neck. A body cell is inset, which leaves the seams
    // to count by, and the head fills its cell, which tells it apart in grayscale.
    for (int i = run.length() - 1; i > 0; --i)
        fb.fillRect(cellX(run.segment(i)) + 1, cellY(run.segment(i)) + 1,
                    kCell - 2, kCell - 2, ink);
    fb.fillRect(cellX(run.head()), cellY(run.head()), kCell, kCell,
                palColor(Pal::ACCENT));

    if (!run.running())
        drawTextCentered(fb, kVerdictY, run.clean() ? "BUFFER CLEAN" : "COLLISION - RUN ENDED",
                         ink);

    // In minutes off the incubation clock, which is what the run is paid in.
    char worth[32];
    isolationWorth(worth, sizeof(worth), run, host.inArcadeRun());
    drawTextCentered(fb, kEffectY, worth,
                     palColor(run.running()     ? Pal::INK
                              : run.dots() > 0 ? Pal::ACCENT
                                               : Pal::INK_DIM));

    drawButtonHintCentered(fb, kHintY, run.running() ? "A LEFT   C RIGHT" : "B CONTINUE",
                           palColor(Pal::INK_DIM));
}

}  // namespace mal
