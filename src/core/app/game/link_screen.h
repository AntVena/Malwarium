// link_screen.h: the Hacker face's LINK slot, as a feature that owns its own state.
//
// The challengeable operators in range, or, while a duel session is open, that session's
// state: a challenge out, one in, the seed being agreed, the verdict. The screen holds
// its cursor. The session, the frames and why the last one ended are the game's, reached
// through LinkHost, because a session runs whatever screen is up.
#pragma once

#include <cstdint>

#include "core/device/platform.h"

namespace mal {

class Framebuffer;
struct Pet;
struct PeerRow;
struct PvpSession;
struct DuelCardSide;
enum class DuelVerdict : uint8_t;

// What LINK needs from the game. Game implements it; a test can too.
class LinkHost {
public:
    // Every known operator, live first (PeersHost's list): LINK offers the live ones.
    virtual int peerRows(PeerRow* rows, int max) const = 0;
    virtual bool apEnabled() const = 0;
    virtual bool captureHoldsRadio() const = 0;
    virtual bool linkAmbientStarved() const = 0;
    virtual const Pet& petRecord() const = 0;
    // The open session, or null between sessions; and why the last one ended (empty when
    // it did not end early).
    virtual const PvpSession* pvpSession() const = 0;
    virtual const char* pvpStatusText() const = 0;
    // A finished duel, for the verdict card.
    virtual void duelSides(DuelCardSide* local, DuelCardSide* rival) const = 0;
    virtual DuelVerdict duelVerdict() const = 0;
    virtual int screenBeat() const = 0;
    // The handshake CTF (game_flag.cpp): seconds left on a flag this device holds (0 =
    // none), and whether B on a live peer challenges for its flag rather than a friendly
    // duel. `bssid` may be null.
    virtual uint32_t heldFlagSecs() const = 0;
    virtual bool peerFlagOpen(uint64_t key, uint64_t* bssid) const = 0;

    virtual bool pvpChallenge(uint64_t key) = 0;
    virtual void pvpAcceptChallenge() = 0;
    virtual void pvpDeclineChallenge() = 0;
    virtual void pvpCancel() = 0;
    virtual void dismissPvpVerdict() = 0;   // a press on it: finish the card, or the list
    virtual void leaveToCarousel() = 0;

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
