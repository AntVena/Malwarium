// dump_atlas.cpp: prints every compiled sheet as the engine reads it back, for
// tools/check_atlas.py to hold against the PNG it came from. One line of geometry a sheet,
// then its pixels in hex, three bytes each: the RGB565 high byte, the low byte and
// the coverage.
#include <cstdio>

#include "core/render/sprite.h"
#include "generated/assets.h"

using namespace mal;

int main() {
    for (const AssetEntry& e : kAssetTable) {
        const SpriteData& s = *e.data;
        std::printf("%s %d %d %d %d %d %d %d %d\n", e.name, s.sheetW, s.h, s.frameW, s.frames,
                    s.rows, s.contentX0, s.contentX1, static_cast<int>(s.facing));
        for (int y = 0; y < s.h * s.rows; ++y)
            for (int x = 0; x < s.sheetW; ++x) {
                const unsigned c = spriteColorAt(s, x, y);
                std::printf("%02x%02x%02x", c >> 8, c & 0xff, spriteAlphaAt(s, x, y));
            }
        std::putchar('\n');
    }
    return 0;
}
