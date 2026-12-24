// wire_hash.h: the 32-bit mix the pet-to-pet frames are hashed with (flag_wire.h,
// pvp_coin.h). Both devices must compute the same value, so a change here is a wire change.
// Not cryptographic: each user says what it can and cannot promise with it.
#pragma once

#include <cstdint>

namespace mal {

namespace wire_hash_detail {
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
}  // namespace wire_hash_detail

// `tag` separates one use from another, so a value made for one never answers for the next.
inline uint32_t wireHash(uint32_t tag, uint64_t key, uint32_t a, uint32_t b) {
    uint32_t h = 2166136261u;
    h = wire_hash_detail::feed(h, tag);
    h = wire_hash_detail::feed(h, static_cast<uint32_t>(key));
    h = wire_hash_detail::feed(h, static_cast<uint32_t>(key >> 32));
    h = wire_hash_detail::feed(h, a);
    h = wire_hash_detail::feed(h, b);
    return wire_hash_detail::mix(h);
}

}  // namespace mal
