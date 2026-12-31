#include "core/app/game.h"

#include "tunables.h"
#include "core/model/lcg.h"

// game_port_knock.cpp: PORT KNOCK, the one cabinet no egg or process plays. Rules in
// core/model/port_knock.h, board in game/port_knock_screen.h. Here: the start, the sounds and the
// till. Each port has a note of its own, so a sequence can be learned by ear.

namespace mal {

namespace {

constexpr Sound kPortNotes[kKnockPorts] = {Sound::PortLow, Sound::PortMid, Sound::PortHigh};

}  // namespace

void Game::startPortKnock(ArcadeDifficulty dial) {
    portKnock_.reset(lcgAdvance(rng_), static_cast<uint32_t>(playStepMs(kKnockStepMs)),
                     dial == ArcadeDifficulty::Hard ? KnockOrder::Fresh : KnockOrder::Grown);
    openBoard(Nav::PortKnock);
}

Game::Cadence Game::tickPortKnock() {
    const uint32_t elapsed = portKnock_.clock().since(nowMs_);
    const Cadence c =
        boardCadence(Nav::PortKnock, portKnock_.running(), portKnock_.clock(), kFxAnimMs);
    if (c != Cadence::Fired) return c;
    const bool listening = portKnock_.state() == PortKnock::State::Listening;
    const int heard = portKnock_.heard();
    portKnock_.tick(elapsed);
    if (listening && portKnock_.heard() > heard && portKnock_.lit() >= 0)
        playSound(kPortNotes[portKnock_.lit()]);
    return c;
}

void Game::knockPort(int port) {
    switch (portKnock_.knock(port)) {
        case PortKnock::Knock::Ignored: break;
        case PortKnock::Knock::Right: playSound(kPortNotes[port]); break;
        case PortKnock::Knock::Opened: playSound(Sound::Point); break;
        case PortKnock::Knock::Wrong: playSound(Sound::Crash); break;
    }
}

void Game::finishPortKnock() {
    finishArcadeRun(portKnock_.best() >= kArcadeKnockWinLength, portKnock_.best(),
                    kArcadeKnockWinLength);
}

}  // namespace mal
