// font.h (FONT_UI text rendering). The face is Pixel Operator Mono at its own 8px cut
// (assets/fonts/, CC0), rasterised by tools/gen_font.py, which refuses a size it would be
// antialiased at (VISUAL_LANGUAGE.md §2.1). Mono, so a countdown never reflows as it changes.
//
// Every glyph is one 8x8 cell, inked a column in from the left with the last row for descenders.
// Copy renders in caps: the fold is fontGlyph's (font_glyphs.h). Every cut shares the cell.
#pragma once

#include "core/render/color.h"
#include "core/render/font_glyphs.h"

namespace mal {

class Framebuffer;

constexpr int kFontW = 8;
constexpr int kFontH = 8;
constexpr int kFontAdvance = 8;

// y is the cell top. An unknown glyph is blank. Returns the x just past the text.
int drawText(Framebuffer& fb, int x, int y, const char* s, Rgb565 color,
             int scale = 1, FontFace face = FontFace::Regular);

// Exact, and no face to ask about: every cut advances kFontAdvance.
int textWidth(const char* s, int scale = 1);

// A run of copy in its colour and cut.
struct InkedText {
    const char* text;
    Rgb565 color;
    FontFace face = FontFace::Regular;
};

// Word-wrapped into `maxW`, skipping `firstLine` lines and drawing at most `maxLines`. Returns the
// y just past the last. A content row's `effect` is prose and always goes through this: a one-line
// drawText runs it off the right edge.
struct TextBlock {
    int x, y, maxW, lineH, maxLines;
    int firstLine = 0;
};
int drawTextWrapped(Framebuffer& fb, const TextBlock& at, InkedText s);

// The same break rule as drawTextWrapped's.
int textWrapLines(const char* s, int maxW);

} // namespace mal
