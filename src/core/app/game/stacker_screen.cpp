#include "core/app/game/stacker_screen.h"

#include "core/model/stacker.h"
#include "core/ui/stacker_board.h"

namespace mal {

PlayOutcome stackerOutcome(const Stacker& s) {
    PlayOutcome o;
    o.units = s.blocks();
    o.won = s.won();
    o.score = s.score();
    o.scoreMax = kStackerMaxScore;
    return o;
}

void StackerScreen::onButton(StackerHost& host, const ButtonEvent& ev) {
    if (host.onGameBriefInput(ev)) return;
    Stacker& s = host.liveStacker();
    if (!s.running()) {                  // parked on the result: any press moves on
        host.finishStacker();
        return;
    }
    if (ev.button == Button::B) {
        const int hand = s.width();
        const int threats = s.threatCount();
        s.drop();
        // A shrunk hand is the louder news; a clean lock that touched the ground still
        // has to say it called an intruder.
        if (s.width() < hand) host.playSound(Sound::Miss);
        else if (s.threatCount() > threats) host.playSound(Sound::Probe);
        else host.playSound(Sound::Point);
    } else if (ev.button == Button::C) {
        // A MAINT run was paid for, so stopping it banks what it locked. A cabinet pays for a run
        // that was played, which one with drops still in hand was not.
        if (host.inArcadeRun() && s.dropsLeft() > 0) host.quitArcadeRun();
        else host.finishStacker();
    }
}

void StackerScreen::draw(Framebuffer& fb, const StackerHost& host) const {
    if (host.gameBriefOpen()) { host.drawGameBrief(fb); return; }
    const Stacker& s = host.stacker();
    drawStackerBoard(fb, s, host.playHud(stackerOutcome(s)));
}

}  // namespace mal
