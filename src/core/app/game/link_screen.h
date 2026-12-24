// link_screen.h: the Hacker face's LINK slot, as a feature that owns its own state.
//
// The challengeable operators in range, or, while a duel session is open, that session's
// state: a challenge out, one in, the seed being agreed, the verdict. The screen holds
// its cursor. The session, the frames and why the last one ended are LinkPlay's, because a
// session runs whatever screen is up.
#pragma once

#include <cstdint>

#include "core/app/game/link_play.h"
#include "core/device/platform.h"

namespace mal {

class Framebuffer;
struct PeerRow;
struct PvpSession;

// What LINK needs from the game. Game implements it; a test can too.
class LinkHost : public LinkPlayHost {
public:
    // Every known operator, live first (PeersHost's list): LINK offers the live ones.
    virtual int peerRows(PeerRow* rows, int max) const = 0;
    virtual bool linkAmbientStarved() const = 0;
    // Duels and the flag: the open session, the verdict and what B on a row would start.
    virtual LinkPlay& linkPlay() = 0;
    virtual const LinkPlay& linkPlay() const = 0;

protected:
    ~LinkHost() = default;
};

class LinkScreen {
public:
    void enter(int row = 0) { row_ = row; }
    void onButton(LinkHost& host, const ButtonEvent& ev);
    // The operator list is up only while no duel is in play; every session phase is a
    // prompt or a wait with no rows.
    bool listUp(const LinkHost& host) const;
    void stepList(const LinkHost& host, int dir);
    void draw(Framebuffer& fb, const LinkHost& host) const;

private:
    void onList(LinkHost& host, const ButtonEvent& ev);
    void drawSession(Framebuffer& fb, const PvpSession& s) const;
    void drawList(Framebuffer& fb, const LinkHost& host) const;

    int row_ = 0;
};

}  // namespace mal
