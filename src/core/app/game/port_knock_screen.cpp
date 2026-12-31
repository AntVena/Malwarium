#include "core/app/game/port_knock_screen.h"

#include <cstdio>

#include "tunables.h"
#include "core/content/registry.h"
#include "core/model/pet.h"
#include "core/model/port_knock.h"
#include "core/render/canvas.h"
#include "core/render/font.h"
#include "core/render/framebuffer.h"
#include "core/render/palette.h"
#include "core/render/sprite.h"
#include "core/ui/button_hints.h"
#include "core/ui/hatch_board.h"
#include "core/ui/widgets.h"

namespace mal {

namespace {

using namespace hatch_board;

// In button order, by the port a real knock would open: SSH, HTTP and HTTPS.
struct Port {
    const char* number;
    const char* button;
};
constexpr Port kPorts[kKnockPorts] = {{"22", "A"}, {"80", "B"}, {"443", "C"}};

constexpr int kPetTop = 42;
constexpr int kPetCentreY = 78;
constexpr int kPortY = 116;
constexpr int kPortW = 56;
constexpr int kPortH = 44;
constexpr int kPortGap = 12;
constexpr int kPortsX = (kActiveW - kKnockPorts * kPortW - (kKnockPorts - 1) * kPortGap) / 2;

// One mark a knock. Past the last that fits, the row shows the end the knocking has reached.
constexpr int kMarkY = 169;
constexpr int kMarkSize = 6;
constexpr int kMarkPitch = 10;
constexpr int kMarksShown = 20;

int portX(int port) { return kPortsX + port * (kPortW + kPortGap); }

// Lit is a filled plate, and the number turns to paper on it, so it reads without colour. The port
// that was right is ringed once the run is over.
void drawPort(Framebuffer& fb, const PortKnock& run, int port) {
    const Rect box{portX(port), kPortY, kPortW, kPortH};
    const bool lit = run.lit() == port || run.missed() == port;
    const bool wanted = !run.running() && run.wanted() == port;
    fb.fillRect(box.x, box.y, box.w, box.h, palColor(lit ? Pal::ACCENT : Pal::TRACK));
    strokeRect(fb, box, wanted ? 3 : 1, palColor(wanted ? Pal::INK : Pal::INK_DIM));
    const Rgb565 ink = palColor(lit ? Pal::PAPER : Pal::INK);
    const char* number = kPorts[port].number;
    drawText(fb, box.x + (box.w - textWidth(number, 2)) / 2, box.y + 8, number, ink, 2);
    const char* button = kPorts[port].button;
    drawText(fb, box.x + (box.w - textWidth(button)) / 2, box.y + box.h - kFontH - 6, button,
             lit ? ink : palColor(Pal::INK_DIM));
}

// Filled up to the knock reached: the daemon's while it plays, and the player's after.
void drawMarks(Framebuffer& fb, const PortKnock& run) {
    const int done = run.state() == PortKnock::State::Listening ? run.heard() : run.answered();
    const int shown = run.length() < kMarksShown ? run.length() : kMarksShown;
    const int first = done >= shown ? done - shown + (done < run.length() ? 1 : 0) : 0;
    const int x0 = (kActiveW - (shown * kMarkPitch - (kMarkPitch - kMarkSize))) / 2;
    for (int i = 0; i < shown; ++i) {
        const Rect mark{x0 + i * kMarkPitch, kMarkY, kMarkSize, kMarkSize};
        if (first + i < done) fb.fillRect(mark.x, mark.y, mark.w, mark.h, palColor(Pal::INK));
        else strokeRect(fb, mark, 1, palColor(Pal::INK_DIM));
    }
}

void drawKnocker(Framebuffer& fb, const PortKnockHost& host) {
    const CreatureDef* pet = host.petRecord().creature;
    const SpriteData* sprite = pet ? host.content().creatureSprite(*pet) : nullptr;
    if (!sprite) return;
    fb.setClip(0, kPetTop, kActiveW, kPortY - kPetTop);
    drawSpriteUpscaled(fb, centredAt(*sprite, idleFrame(*sprite, host.screenBeat()),
                                     kActiveW / 2, kPetCentreY));
    fb.clearClip();
}

}  // namespace

void PortKnockScreen::onButton(PortKnockHost& host, const ButtonEvent& ev) {
    if (host.onGameBriefInput(ev)) return;
    if (!host.portKnock().running()) {
        if (ev.button == Button::B) host.finishPortKnock();
        return;
    }
    // All three buttons are ports, in the order they are drawn, so an answer is as quick as the
    // hand that knows it.
    host.knockPort(static_cast<int>(ev.button));
}

void PortKnockScreen::draw(Framebuffer& fb, const PortKnockHost& host) const {
    if (host.gameBriefOpen()) { host.drawGameBrief(fb); return; }
    const PortKnock& run = host.portKnock();
    fb.clear(palColor(Pal::PAPER));
    drawTextCentered(fb, kTitleY, "PORT KNOCK", palColor(Pal::INK));
    const bool listening = run.state() == PortKnock::State::Listening;
    drawTextCentered(fb, kVerdictY,
                     !run.running() ? "PORTS SHUT" : listening ? "LISTEN" : "KNOCK IT BACK",
                     palColor(listening ? Pal::INK_DIM : Pal::INK));
    drawKnocker(fb, host);
    for (int port = 0; port < kKnockPorts; ++port) drawPort(fb, run, port);
    drawMarks(fb, run);

    char score[32];
    std::snprintf(score, sizeof(score), "%d KNOCKS   GOAL %d", run.best(), kArcadeKnockWinLength);
    drawTextCentered(fb, kEffectY, score,
                     palColor(run.best() > 0 ? Pal::ACCENT : Pal::INK_DIM));
    drawButtonHintCentered(fb, kHintY, run.running() ? "A 22  B 80  C 443" : "B CONTINUE",
                           palColor(Pal::INK_DIM));
}

}  // namespace mal
