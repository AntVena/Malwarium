// peers_screen.h: the Hacker face's PEERS slot, as a feature that owns its own state.
//
// The operators this device has met: the live radio snapshot merged over the SD roster,
// live ones first. The screen holds its cursor and reports; the meetings themselves are
// the game's (game_link.cpp), read through PeersHost. B is unbound here: what a
// selected peer would enable lives on the LINK slot.
#pragma once

#include <cstdint>

#include "core/app/game/screen_host.h"
#include "core/device/platform.h"
#include "core/net/airwaves.h"   // PeerRow
#include "core/ui/layout.h"   // kLineH
#include "core/ui/button_hints.h"
#include "core/ui/widgets.h"  // RowFocus

namespace mal {

class Framebuffer;

// One operator as every list of them draws it: tag, pet and crew, with the cursor when
// focused. The right end of the tag line is the list's own.
constexpr int kPeerBlockH = kLineH * 3 + 6;

// The note LINK and PEERS close on while linkAmbientStarved: ambient discovery borrows the
// audit scan's radio window, so with the scan off the toggle works and finds nobody. Said, so
// the device does not look broken. A list on the same screen ends above kAmbientNoteY.
constexpr int kAmbientNoteY = kHackerHintRuleY - 8;
void drawAmbientNote(Framebuffer& fb);
void drawPeerBlock(Framebuffer& fb, const PeerRow& row, int y, RowFocus focus);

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
