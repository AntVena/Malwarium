// buff_row.h: the row at the top of the habitat that says something is armed on the pet. STAT's
// BUFFS page is the full description; this shows only so many and says that there is more.
#pragma once

#include <cstdio>
#include <vector>

namespace mal {

class Framebuffer;
struct SpriteData;

// One armed thing: an item's icon, a word where it has none, or both for a buff that is a number.
struct BuffMark {
    const SpriteData* icon;
    char text[8];
    int x = 0, y = 0;

    BuffMark(const SpriteData* i, const char* t) : icon(i) {
        std::snprintf(text, sizeof text, "%s", t);
    }
};

// The most the row holds, the count that stands for the rest included.
inline constexpr int kBuffMarksMax = 4;

// Everything armed, most pressing first, cut to the row and placed from (x, y).
std::vector<BuffMark> buffRow(std::vector<BuffMark> armed, int x, int y);
void drawBuffRow(Framebuffer& fb, const std::vector<BuffMark>& row);

} // namespace mal
