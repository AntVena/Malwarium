// flag_wire.h: the hashes the handshake flag puts on the air. Pure.
//
// A held flag is advertised as a digest of its BSSID under a nonce. A device that gets the same
// digest from its OWN live scan is standing where the holder is, which is what a challenge needs.
// The challenge carries a proof bound to its duel session, so the holder can check it.
//
// THE BOUND. These are 32-bit mixes over a small space, so modified firmware can recover a BSSID
// from a digest. That buys what standing in range would, and the prize is one SHAKE. Anything worth
// more needs real signing.
#pragma once

#include <cstdint>

#include "core/net/wire_hash.h"

namespace mal {

// What a holder's HELLO advertises for a flag on `bssidKey` (packBssid form).
inline uint32_t flagDigest(uint64_t bssidKey, uint32_t nonce) {
    return wireHash(0x464C4147u, bssidKey, nonce, 0);
}

// What a flag challenge carries: the same network, bound to one duel session so a proof
// heard on the air cannot be replayed into another.
inline uint32_t flagProof(uint64_t bssidKey, uint32_t nonce, uint32_t session) {
    return wireHash(0x50524F46u, bssidKey, nonce, session);
}

}  // namespace mal
