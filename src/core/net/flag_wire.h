// flag_wire.h: the hashes the handshake CTF puts on the air.
//
// PURE + HOST-TESTABLE. A held flag is advertised on the HELLO beacon as a digest of
// its BSSID under a nonce, never the BSSID itself. A device that can hash a network
// from its OWN live scan to the same digest is standing where the holder is: that match
// is the co-visibility test a flag challenge needs (ORIENTATION, "Radio, sensing and
// pet-to-pet"). The challenge then carries a proof bound to its duel session, so the
// holder can check the challenger named the same network.
//
// THE BOUND. These are 32-bit mixes and the BSSID space is small enough to search, so a
// device running modified firmware can recover a BSSID from a digest. That only buys it
// what standing in range would have, and the prize is one SHAKE. Anything worth more
// needs real signing first.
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
