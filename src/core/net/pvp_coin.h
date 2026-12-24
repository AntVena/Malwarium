// pvp_coin.h: how two devices agree on a duel's seed without either choosing it. The order
// the frames carry these in is the handshake's (pvp_link.h).
#pragma once

#include <cstdint>

#include "core/net/wire_hash.h"

namespace mal {

// The duel's seed commitment: the challenger sends this over its coin
// before it sees the target's, and reveals the coin itself on START.
inline uint32_t pvpCoinCommit(uint32_t coin, uint32_t session) {
    return wireHash(0x434F494Eu, 0, coin, session);
}

// The fight's seed, from both coins. Neither side picks it alone: the challenger is
// committed before it sees the target's coin, and the target never sees the
// challenger's until it has sent its own.
inline uint32_t pvpSeedFromCoins(uint32_t challengerCoin, uint32_t targetCoin) {
    const uint32_t s = wireHash(0x53454544u, 0, challengerCoin, targetCoin);
    return s ? s : 1u;
}

}  // namespace mal
