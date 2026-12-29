// dissolve.h: the scatter every "a sprite comes apart" effect uses (absorb.h, shred.h): a stable
// pseudo-random value per pixel or row.
//
// THE PROPERTY TO PROTECT: such an effect is a pure function of the pixel and the sweep position.
// It stores nothing and draws the same frame twice for the same progress, which is what lets a
// ~4fps repaint run it and the frame gates dump it.
#pragma once

#include <cstdint>

namespace mal {

inline uint32_t dissolveHash(int a, int b) {
    uint32_t h = static_cast<uint32_t>(a) * 374761393u +
                 static_cast<uint32_t>(b) * 668265263u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return h ^ (h >> 16);
}

} // namespace mal
