// peers_screen.h: the Hacker face's PEERS slot: the operators this device has met, live ones first.
// The meetings are the game's (game_link.cpp). B is unbound: what a peer enables is on LINK.
#pragma once

#include <cstdint>

#include "core/app/game/screen_host.h"
#include "core/device/platform.h"
#include "core/net/airwaves.h"   // PeerRow

namespace mal {

class Framebuffer;

// What PEERS needs from the game. Game implements it; a test can too.
class PeersHost : public virtual ScreenHost {
public:
    // Every known operator, live first, capped at `max`. Returns the count.
    virtual int peerRows(PeerRow* rows, int max) const = 0;
    // LINK is on but has no ambient airtime, because the audit scan it borrows is off.
    virtual bool linkAmbientStarved() const = 0;

protected:
    ~PeersHost() = default;
};

class PeersScreen {
public:
    void enter() { row_ = 0; }
    void onButton(PeersHost& host, const ButtonEvent& ev);
    void stepList(const PeersHost& host, int dir);
    void draw(Framebuffer& fb, const PeersHost& host) const;

private:
    int row_ = 0;
};

}  // namespace mal
