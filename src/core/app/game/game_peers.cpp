#include "core/app/game.h"

#include <algorithm>
#include <cstdio>
#include <cstring>

#include "core/content/content_crews.h"
#include "core/net/flag_wire.h"

// game_peers.cpp (the Hacker-face PEERS slot): the operators this device has met.
//
// A device announces itself (buildPeerHello -> the platform tier's ESP-NOW beacon,
// platform/esp32/net_link.h) and remembers whoever it hears (registerPeer). The
// announcing is gated on Game::linkWanted() (the persisted CFG opt-in, plus the
// stretch this screen raises it for), so a device with LINK off neither sends nor
// listens, and opening this screen is the explicit act that turns it on.
//
// Who is in range and who has ever been met are Airwaves' (core/net/airwaves.h), and so is
// the one list the screens draw from both.
//
// Everything but the key and the meeting tally is UNAUTHENTICATED (peer_link.h):
// it is what a device in range claimed about itself, sanitized but never verified.

namespace mal {

// --- The LINK opt-in ---------------------------------------------------------

void Game::setLinkMode(LinkMode m) {
    if (!settings_.setLink(m)) return;
    markSaveDirty();   // a persisted CFG opt-in: survives a reboot (save v37)
    dirty_ = true;
}

// --- Announcing --------------------------------------------------------------

void Game::buildPeerHello(PeerHello* out) const {
    if (!out) return;
    PeerHello h;
    std::strncpy(h.tag, player_.op.hackerTag, sizeof(h.tag) - 1);

    // An operator with no pet yet (a fresh device on the Hatch screen) broadcasts an
    // empty species: the row reads "no pet".
    if (player_.pet.creature) {
        std::strncpy(h.petName, player_.pet.creature->displayName, sizeof(h.petName) - 1);
        h.stage = static_cast<uint8_t>(player_.pet.creature->stage);
    }

    if (const CrewDef* c = activeCrew()) {
        std::strncpy(h.crewName, c->displayName, sizeof(h.crewName) - 1);
        h.team = c->team;
    }

    // Rank is unbounded in the model but one byte on the wire; clamping beats
    // wrapping a rank-260 operator back to 4.
    h.rank = static_cast<uint8_t>(std::min(player_.op.hackerRank, 255));

    if (flag_ && air_.capture().broadcasting()) {
        h.flagNonce = flag_->nonce;
        h.flagDigest = flagDigest(flag_->bssid, flag_->nonce);
        h.flagSecs = static_cast<uint8_t>(std::min<uint32_t>(heldFlagSecs(), 255));
    }
    *out = h;
}

// --- Hearing -----------------------------------------------------------------

bool Game::registerPeer(const uint8_t* mac, const uint8_t* payload, size_t len) {
    PeerHello hello;
    const PeerHeard heard = air_.hearPeer(mac, payload, len, nowMs_, &hello);
    if (heard == PeerHeard::NotAPeer || heard == PeerHeard::StillHere) return false;
    log_.push(LogEventType::ItemGained, hello.tag[0] ? hello.tag : "UNKNOWN OP");
    dirty_ = true;
    return heard == PeerHeard::MetNew;
}

void Game::meetPeer(uint64_t key, const PeerHello& hello) {
    air_.meetPeer(key, hello, nowMs_);
    dirty_ = true;
}

}  // namespace mal
