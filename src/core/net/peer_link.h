// peer_link.h: the HELLO beacon's wire format, "who is standing next to me?". Pure: the radio is
// platform/esp32/net_link.h (ESP-NOW) and the roster that remembers a sender is peer_ledger.h.
//
// A BROADCAST: it asks for nothing and changes nothing on the receiver past their met-list. A held
// flag's digest rides on it (flag_wire.h), which is how a nearby device learns there is one to
// contest.
//
// UNTRUSTED INPUT, unauthenticated from any device in range. decodePeerHello makes a frame safe to
// draw and store; nothing makes it honest.
//
// One frame, well under ESP-NOW's 250 bytes. To grow it, append fields and bump kPeerProtoVersion.
#pragma once

#include <cstddef>
#include <cstdint>

#include "core/content/content_crews.h"
#include "tunables.h"

namespace mal {

constexpr uint8_t kPeerProtoVersion = 2;

// Terminator included, and what the wire reserves: a longer string is truncated at encode.
constexpr int kPeerTagCap = kHackerTagMax + 1;
constexpr int kPeerPetCap = 24;
constexpr int kPeerCrewCap = 28;

// Every field is a fixed-width slot, so a frame of any other length is rejected.
constexpr size_t kPeerHelloSize = 4 + 1 + 1 + 1 + 1 + 1 + kPeerTagCap + kPeerPetCap +
                                  kPeerCrewCap + 4 + 4 + 1;

// Built by Game::peerHello and consumed by PeerLedger::record.
struct PeerHello {
    char tag[kPeerTagCap] = {0};     // the sender's HackerTag
    char petName[kPeerPetCap] = {0};  // species displayName; empty = no pet yet
    char crewName[kPeerCrewCap] = {0};  // empty = not enlisted
    uint8_t stage = 0;               // Stage as its underlying value
    uint8_t rank = 0;                // Hacker Rank, clamped into a byte at encode
    CrewTeam team = CrewTeam::Blue;  // the crew's team; meaningless when crewName is empty
    // flagNonce 0 is no flag, and the encoder never sends it for a real one.
    uint32_t flagNonce = 0;
    uint32_t flagDigest = 0;
    uint8_t flagSecs = 0;            // seconds left on the holder's window, clamped to 255

    bool hasFlag() const { return flagNonce != 0; }
};

// kPeerHelloSize, or 0 when `out` is null or `cap` too small.
size_t encodePeerHello(const PeerHello& in, uint8_t* out, size_t cap);

// False, with `out` untouched, unless the frame is exactly kPeerHelloSize with the magic and a
// version this build knows. Every string comes out terminated and printable ASCII: any other byte
// is dropped, so a garbage field decodes short and the frame still counts.
bool decodePeerHello(const uint8_t* in, size_t len, PeerHello* out);

// In the low 48 bits, as Game::registerNetwork keys a BSSID. A peer's stable identity.
uint64_t packPeerKey(const uint8_t* mac);

// Turns "the operator I selected" back into an address to send to (link_play.h).
void unpackPeerKey(uint64_t key, uint8_t* mac);

}  // namespace mal
