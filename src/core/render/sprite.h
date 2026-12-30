// sprite.h: sprite descriptor + blit, used by generated assets and the engine.
#pragma once

#include <cstdint>

#include "core/is_index.h"
#include "core/render/canvas.h"
#include "core/render/color.h"

namespace mal {

class Framebuffer;

// Which way the DRAWING in a sheet is turned. On the sheet and not on a creature, because a wild
// malbeast has no creature row. Declared per asset in tools/gen_assets.py.
// `None` is a drawing with no side to it (the standing pose of assets/CREATURE_VISUAL_RULES.md §2,
// icons, panels), or one not looked at yet. It is never mirrored.
enum class Facing : uint8_t { None = 0, Right, Left };

// Whether a draw turns the sheet round inside its own cell.
enum class Mirror : uint8_t { None, Flipped };

// A sprite sheet: `rows` rows of `frames` cells, each `frameW` x `h`. Read a pixel through
// spriteAlphaAt / spriteColorAt, never by hand: tools/gen_assets.py stores each sheet in whichever
// lossless form is smallest.
//   FULL COLOUR (`rgb` + `a`): one entry each per pixel, for a sheet of more than 256 colours.
//   1-BIT MASK (`bits`, no `pal`): a shape, and the one colour `ink`. It has no colour of its OWN,
//     which is what lets a pass tint it (spriteIsMask).
//   INDEXED (`bits` + `pal`/`palA`): `bpp` bits a pixel into a palette of colour and coverage.
//   TILED (`tiles` + `tmap` + the palette): square tiles, each of its own bit width, with identical
//     ones stored once. An animation row redraws most of its body every frame. `tmap` holds each
//     position's byte offset, so a lookup stays O(1) for blitters that walk the DESTINATION.
// Bitmaps are row-major over the sheet, MSB first, each row padded to a whole byte. An index can
// straddle two bytes, so an array ends in a pad byte that keeps the second read in bounds.
// `contentX0`/`contentX1` are the band the DRAWING fills in a cell, over every frame and row, so no
// pose shifts it. Two sprites are seated by their drawings and not by their cells.
struct SpriteData {
    int sheetW;
    int h;
    int frameW;
    int frames;
    int rows = 1;
    int contentX0 = 0;
    int contentX1 = 0;
    Facing facing = Facing::None;    // which way the drawing is turned; see above
    const uint16_t* rgb = nullptr;
    const uint8_t* a = nullptr;
    const uint8_t* bits = nullptr;   // non-null = packed bitmap; rgb/a are then null
    uint16_t ink = 0;                // mask only: the colour a set bit takes
    const uint16_t* pal = nullptr;   // indexed and tiled: RGB565 per entry
    const uint8_t* palA = nullptr;   // indexed and tiled: coverage per entry, 0..255
    uint8_t bpp = 0;                 // indexed only: bits per pixel index, 1..8
    const uint8_t* tiles = nullptr;  // non-null = tiled; `bits` is then null
    const uint16_t* tmap = nullptr;  // tiled only: each grid position's offset into `tiles`
    uint8_t tileShift = 0;           // tiled only: log2 of the tile edge (2, 3 or 4)
};

// Every blitter and pass asks before it reads one.
inline bool spriteHasCell(const SpriteData& s, int frame, int row) {
    return isIndex(frame, s.frames) && isIndex(row, s.rows);
}

inline bool spriteIsMask(const SpriteData& s) { return s.bits && !s.pal; }

// Bytes per sheet row, in the 1-bit and the indexed form.
inline int spriteMaskStride(const SpriteData& s) { return (s.sheetW + 7) >> 3; }
inline int spriteIndexStride(const SpriteData& s) { return (s.sheetW * s.bpp + 7) >> 3; }

// At sheet coordinates.
inline uint8_t spriteIndexAt(const SpriteData& s, int px, int py) {
    const int bit = px * s.bpp;
    const uint8_t* row = s.bits + py * spriteIndexStride(s) + (bit >> 3);
    const uint16_t win = static_cast<uint16_t>((row[0] << 8) | row[1]);
    return static_cast<uint8_t>((win >> (16 - s.bpp - (bit & 7))) & ((1u << s.bpp) - 1));
}

// A tile stores its own bit width first. A width of zero is one palette entry all through, and has
// no body.
inline uint8_t spriteTileIndexAt(const SpriteData& s, int px, int py) {
    const int edge = 1 << s.tileShift;
    const int cols = (s.sheetW + edge - 1) >> s.tileShift;
    const uint8_t* t =
        s.tiles + s.tmap[(py >> s.tileShift) * cols + (px >> s.tileShift)];
    const int tb = *t++;
    if (!tb) return 0;
    const int bit = (((py & (edge - 1)) << s.tileShift) | (px & (edge - 1))) * tb;
    const uint16_t win = static_cast<uint16_t>((t[bit >> 3] << 8) | t[(bit >> 3) + 1]);
    return static_cast<uint8_t>((win >> (16 - tb - (bit & 7))) & ((1u << tb) - 1));
}

// The drawn band inside one cell, as [x0, x1), or the whole frame for a sheet never measured. Read
// both through these and never the fields. A `mirror`ed draw fills the band measured from the other
// edge.
inline bool spriteHasContentSpan(const SpriteData& s) { return s.contentX1 > s.contentX0; }
inline int spriteContentX0(const SpriteData& s, Mirror mirror = Mirror::None) {
    if (!spriteHasContentSpan(s)) return 0;
    return mirror == Mirror::Flipped ? s.frameW - s.contentX1 : s.contentX0;
}
inline int spriteContentX1(const SpriteData& s, Mirror mirror = Mirror::None) {
    if (!spriteHasContentSpan(s)) return s.frameW;
    return mirror == Mirror::Flipped ? s.frameW - s.contentX0 : s.contentX1;
}

// The mirror that draws `s` looking `toward`.
inline Mirror spriteMirrorToFace(const SpriteData& s, Facing toward) {
    return s.facing == Facing::None || s.facing == toward ? Mirror::None : Mirror::Flipped;
}

// The SHEET column behind column `col` of a frame. This is all a mirror is: a blitter walks its
// DESTINATION unchanged, so an effect keyed to the screen never knows.
inline int spriteSrcX(const SpriteData& s, int frame, int col, Mirror mirror) {
    return frame * s.frameW + (mirror == Mirror::Flipped ? s.frameW - 1 - col : col);
}

// At sheet coordinates, and the same two values whatever the form.
inline uint8_t spriteAlphaAt(const SpriteData& s, int px, int py) {
    if (s.tiles) return s.palA[spriteTileIndexAt(s, px, py)];
    if (s.pal) return s.palA[spriteIndexAt(s, px, py)];
    if (!s.bits) return s.a[py * s.sheetW + px];
    const uint8_t byte = s.bits[py * spriteMaskStride(s) + (px >> 3)];
    return (byte >> (7 - (px & 7))) & 1 ? 255 : 0;
}
inline Rgb565 spriteColorAt(const SpriteData& s, int px, int py) {
    if (s.tiles) return s.pal[spriteTileIndexAt(s, px, py)];
    if (s.pal) return s.pal[spriteIndexAt(s, px, py)];
    return s.bits ? s.ink : s.rgb[py * s.sheetW + px];
}

// Coverage at or past this is body, and under it open space, for the block effects.
constexpr uint8_t kSpriteSolid = 128;
inline bool spriteSolidAt(const SpriteData& s, int px, int py) {
    return spriteAlphaAt(s, px, py) >= kSpriteSolid;
}

// One cell of a sheet, placed: its top-left at (x, y) in active space, scaled num/den, and turned
// inside its own cell by `mirror`.
struct PlacedSprite {
    const SpriteData& s;
    int frame;
    int x, y;
    int num, den;
    int row = 0;
    Mirror mirror = Mirror::None;

    int w() const { return s.frameW * num / den; }
    int h() const { return s.h * num / den; }
    // The destination pixels that read the cell's pixel (px, py) in the plain draw: srcX and
    // srcY turned round, so an effect that starts from these starts from the sprite. They
    // tile, and at a fractional scale are not all one size.
    Rect block(int px, int py) const {
        const int x0 = scaledUp(px), y0 = scaledUp(py);
        return {x + x0, y + y0, scaledUp(px + 1) - x0, scaledUp(py + 1) - y0};
    }
    bool drawable() const { return num > 0 && den > 0 && spriteHasCell(s, frame, row); }
    // The sheet pixel behind the cell's pixel (px, py)...
    int cellX(int px) const { return spriteSrcX(s, frame, px, mirror); }
    int cellY(int py) const { return row * s.h + py; }
    // ...and behind the destination pixel (ox, oy) in from the top-left.
    int srcX(int ox) const { return cellX(ox * den / num); }
    int srcY(int oy) const { return cellY(oy * den / num); }
    // Whether the destination pixel (ox, oy) is on the body, and whether it is on its edge: body
    // with open space on any of its four sides.
    bool inside(int ox, int oy) const {
        return isIndex(ox, w()) && isIndex(oy, h()) && spriteSolidAt(s, srcX(ox), srcY(oy));
    }
    bool rim(int ox, int oy) const {
        return inside(ox, oy) && !(inside(ox - 1, oy) && inside(ox + 1, oy) &&
                                   inside(ox, oy - 1) && inside(ox, oy + 1));
    }

private:
    int scaledUp(int v) const { return (v * num + den - 1) / den; }
};

// A cell at the creatures' scale, seated by its middle: standing on the line `floorY`, or centred
// on (cx, cy). An odd width has its spare pixel on the left.
inline PlacedSprite standingAt(const SpriteData& s, int frame, int cx, int floorY, int row = 0,
                               Mirror mirror = Mirror::None) {
    return {s, frame, cx - (logicalToActive(s.frameW) + 1) / 2, floorY - logicalToActive(s.h),
            kScaleNum, kScaleDen, row, mirror};
}
inline PlacedSprite centredAt(const SpriteData& s, int frame, int cx, int cy) {
    return standingAt(s, frame, cx, cy + (logicalToActive(s.h) + 1) / 2);
}

// For an effect that breaks a sprite up: a mask takes `tint`, and a creature comes apart in its own
// colours.
inline Rgb565 spriteTintedColorAt(const SpriteData& s, int px, int py, Rgb565 tint) {
    return spriteIsMask(s) ? tint : spriteColorAt(s, px, py);
}

// `h` for an empty cell. Measured, because a head's height changes from frame to frame.
inline int spriteContentTop(const SpriteData& s, int frame, int row) {
    if (!spriteHasCell(s, frame, row)) return s.h;
    const int x0 = frame * s.frameW + spriteContentX0(s);
    const int x1 = frame * s.frameW + spriteContentX1(s);
    for (int y = 0; y < s.h; ++y)
        for (int x = x0; x < x1; ++x)
            if (spriteAlphaAt(s, x, row * s.h + y)) return y;
    return s.h;
}

// 1:1, for UI chrome and icons.
void drawSprite(Framebuffer& fb, const SpriteData& s, int frame, int x, int y,
                int row = 0);

// The sprite as a shape in `tint`: exact for the flat ICON_*/UI_* masters. A tint comes from
// core/ui/theme.h, and only where the screen already says the same thing another way.
// The placed form also turns and scales it, and `alpha` scales its coverage.
void drawSpriteTinted(Framebuffer& fb, const SpriteData& s, int frame, int x, int y,
                      Rgb565 tint);
void drawSpriteTinted(Framebuffer& fb, const PlacedSprite& at, Rgb565 tint, uint8_t alpha);

// Nearest-neighbour scaled: the pixel-art path.
void drawSpriteUpscaled(Framebuffer& fb, const PlacedSprite& at);

// A whole-body flash: how far each visible pixel is lerped toward `color`, 0 = unchanged,
// 255 = solid `color`.
struct SpriteFlash {
    Rgb565 color = 0;
    uint8_t amt = 0;
};

// drawSpriteUpscaled with a flash: the hit, on the shape of the creature itself.
void drawSpriteFlash(Framebuffer& fb, const PlacedSprite& at, SpriteFlash flash);

// The breathe frame and an occasional blink, as far as the sheet has them. A one-frame sheet stays
// on 0: a missing frame is skipped by the blitters, which would flicker the pet.
inline int idleFrame(const SpriteData& s, int beat) {
    int f = (s.frames > 1 && (beat & 1)) ? 1 : 0;
    if (s.frames > 2 && beat % 12 == 6) f = 2;   // occasional blink
    return f;
}

} // namespace mal
