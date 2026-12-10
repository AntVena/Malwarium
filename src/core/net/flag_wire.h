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

namespace mal {

namespace flag_detail {
inline uint32_t mix(uint32_t h) {
    h ^= h >> 16;
    h *= 0x85EBCA6Bu;
    h ^= h >> 13;
    h *= 0xC2B2AE35u;
    h ^= h >> 16;
    return h;
}
inline uint32_t feed(uint32_t h, uint32_t v) {
    for (int i = 0; i < 4; ++i) {
        h ^= (v >> (8 * i)) & 0xFFu;
        h *= 16777619u;
    }
    return h;
}
inline uint32_t hash3(uint32_t tag, uint64_t key, uint32_t a, uint32_t b) {
    uint32_t h = 2166136261u;
    h = feed(h, tag);
    h = feed(h, static_cast<uint32_t>(key));
    h = feed(h, static_cast<uint32_t>(key >> 32));
    h = feed(h, a);
    h = feed(h, b);
    return mix(h);
}
}  // namespace flag_detail

// What a holder's HELLO advertises for a flag on `bssidKey` (packBssid form).
inline uint32_t flagDigest(uint64_t bssidKey, uint32_t nonce) {
    return flag_detail::hash3(0x464C4147u, bssidKey, nonce, 0);
}

// What a flag challenge carries: the same network, bound to one duel session so a proof
// heard on the air cannot be replayed into another.
inline uint32_t flagProof(uint64_t bssidKey, uint32_t nonce, uint32_t session) {
    return flag_detail::hash3(0x50524F46u, bssidKey, nonce, session);
}

// The duel's seed commitment (pvp_link.h): the challenger sends this over its coin
// before it sees the target's, and reveals the coin itself on START.
inline uint32_t pvpCoinCommit(uint32_t coin, uint32_t session) {
    return flag_detail::hash3(0x434F494Eu, 0, coin, session);
}

// The fight's seed, from both coins. Neither side picks it alone: the challenger is
// committed before it sees the target's coin, and the target never sees the
// challenger's until it has sent its own.
inline uint32_t pvpSeedFromCoins(uint32_t challengerCoin, uint32_t targetCoin) {
    const uint32_t s = flag_detail::hash3(0x53454544u, 0, challengerCoin, targetCoin);
    return s ? s : 1u;
}

}  // namespace mal
