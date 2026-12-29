// test_effects.cpp: native gates for the effects that stand in for a creature's own draw
// (core/render/shred.h, cloak.h, rain.h, glitch.h). Each is held to what it is at the two
// ends of its sweep and to the shape it was handed.
#include "test_gates.h"

#include "core/render/camo.h"
#include "core/render/cloak.h"
#include "core/render/glitch.h"
#include "core/render/rain.h"
#include "core/render/shred.h"

namespace {

const Rgb565 kBack = rgb565(0, 0, 255);
const Rgb565 kLit = rgb565(0, 255, 0);
const Rgb565 kHotInk = rgb565(255, 0, 0);

// A creature well inside the canvas, at the scale the habitat draws it, turned, and off a
// frame and row that are not the first.
PlacedSprite creature() {
    return {ASSET_SPR_PET_TADPOLL, 2, 60, 60, kScaleNum, kScaleDen, 1, Mirror::Flipped};
}

Framebuffer cleared() {
    Framebuffer fb(kActiveW, kActiveH);
    fb.clear(kBack);
    return fb;
}

// How many canvas pixels satisfy `want(offset x, offset y, colour)`, from `at`'s corner.
template <typename Want>
int countWhere(const Framebuffer& fb, const PlacedSprite& at, Want want) {
    int n = 0;
    for (int y = 0; y < fb.height(); ++y)
        for (int x = 0; x < fb.width(); ++x) n += want(x - at.x, y - at.y, fb.get(x, y));
    return n;
}

}  // namespace

// --- Gate: a glyph the pet has not started on is the glyph as it was drawn ---
//
// At the creature scale a source pixel covers one or two canvas pixels, so an effect that
// seats its blocks by a rule of its own makes the picture jump on the beat it begins.
void test_absorb_starts_from_the_plain_draw() {
    const PlacedSprite at = creature();
    Framebuffer plain = cleared(), waiting = cleared();
    drawSpriteUpscaled(plain, at);
    drawAbsorb(waiting, at, {10, 10, kLit, /*progress=*/0, /*bite=*/0});
    CHECK(countWhere(plain, at, [&](int ox, int oy, Rgb565 c) {
              return c != waiting.get(at.x + ox, at.y + oy);
          }) == 0);
}

// --- Gate: a body starts at half coverage, and its rim is what has open space on any side ---
void test_a_body_knows_its_rim() {
    // A 5x4 cell: a solid 4x3 block at its top-left with one corner under half covered.
    const uint16_t ink[20] = {0};
    const uint8_t cover[20] = {255, 255, 255, 127, 0,   //
                               128, 255, 255, 255, 0,   //
                               255, 255, 255, 255, 0,   //
                               0,   0,   0,   0,   0};
    SpriteData s{5, 4, 5, 1};
    s.rgb = ink;
    s.a = cover;
    const PlacedSprite at{s, 0, 60, 60, 1, 1};
    CHECK(at.inside(0, 0) && at.inside(0, 1) && !at.inside(3, 0));
    CHECK(!at.inside(-1, 1) && !at.inside(5, 1) && !at.inside(1, -1) && !at.inside(1, 4));
    // Its two pixels closed in on all four sides; a gap at a corner alone opens nothing.
    for (int y = 0; y < 4; ++y)
        for (int x = 0; x < 5; ++x) {
            const bool closedIn = y == 1 && (x == 1 || x == 2);
            CHECK(at.rim(x, y) == (at.inside(x, y) && !closedIn));
        }
}

// --- Gate: a shred starts as the sprite, falls apart both ways, and leaves nothing ---
void test_shred_sweep_endpoints() {
    const PlacedSprite at = creature();
    Framebuffer whole = cleared();
    drawShred(whole, at, kLit, 0);
    CHECK(countWhere(whole, at, [&](int ox, int oy, Rgb565 c) {
              return c != (at.inside(ox, oy)
                               ? spriteColorAt(at.s, at.srcX(ox), at.srcY(oy))
                               : kBack);
          }) == 0);

    Framebuffer mid = cleared();
    drawShred(mid, at, kLit, 200);
    CHECK(countWhere(mid, at, [](int ox, int, Rgb565 c) { return ox < 0 && c != kBack; }) > 0);
    CHECK(countWhere(mid, at, [&](int ox, int, Rgb565 c) {
              return ox >= at.w() && c != kBack;
          }) > 0);

    // The body thins and dims away: less than half its light is left well before the end.
    const auto light = [&](uint8_t progress) {
        Framebuffer fb = cleared();
        drawShred(fb, at, kLit, progress);
        long sum = 0;
        for (int y = 0; y < kActiveH; ++y)
            for (int x = 0; x < kActiveW; ++x) sum += r8(fb.get(x, y)) + g8(fb.get(x, y));
        return sum;
    };
    CHECK(light(230) * 2 < light(150));

    Framebuffer gone = cleared();
    drawShred(gone, at, kLit, 255);
    CHECK(countWhere(gone, at, [](int, int, Rgb565 c) { return c != kBack; }) == 0);
}

// --- Gate: a cloak is the sprite at 0, and at 255 the scene but for its glints ---
void test_cloak_ends_on_the_scene() {
    const PlacedSprite at = creature();
    Framebuffer plain = cleared();
    drawSpriteCloak(plain, at, 0, kLit, 0);
    CHECK(countWhere(plain, at, [&](int ox, int oy, Rgb565 c) {
              return c != (at.inside(ox, oy)
                               ? spriteColorAt(at.s, at.srcX(ox), at.srcY(oy))
                               : kBack);
          }) == 0);

    Framebuffer gone = cleared();
    drawSpriteCloak(gone, at, 255, kLit, 0);
    CHECK(countWhere(gone, at, [&](int ox, int oy, Rgb565 c) {
              return c != kBack && !at.rim(ox, oy);
          }) == 0);
    // One rim pixel in three, more or less, catches the light.
    const int glints = countWhere(gone, at, [](int, int, Rgb565 c) { return c != kBack; });
    const int rim = countWhere(gone, at, [&](int ox, int oy, Rgb565) {
        return at.rim(ox, oy);
    });
    CHECK(glints > rim / 5 && glints < rim / 2);

    // Over stripes one pixel wide, what shows through is the scene bent by a whole step:
    // every read is of a stripe, never of a pixel the pass has already written.
    Framebuffer striped(kActiveW, kActiveH);
    const auto stripe = [](int x) { return static_cast<Rgb565>(x); };
    for (int y = 0; y < kActiveH; ++y)
        for (int x = 0; x < kActiveW; ++x) striped.set(x, y, stripe(x));
    drawSpriteCloak(striped, at, 255, kLit, 0);
    CHECK(countWhere(striped, at, [&](int ox, int oy, Rgb565 c) {
              if (!at.inside(ox, oy) || at.rim(ox, oy)) return false;
              const int x = at.x + ox;
              return c != stripe(x - 2) && c != stripe(x + 2);
          }) == 0);
}

// --- Gate: the rain stays in the creature's shape, rims it, and falls ---
void test_rain_fills_the_shape_and_falls() {
    const PlacedSprite at = creature();
    const Rgb565 body = rgb565(40, 40, 40);
    Framebuffer fb = cleared();
    drawSpriteRain(fb, at, body, kLit, 0);
    CHECK(countWhere(fb, at, [&](int ox, int oy, Rgb565 c) {
              if (!at.inside(ox, oy)) return c != kBack;
              return at.rim(ox, oy) ? c != kLit : c == kBack;
          }) == 0);

    // A column's leading digit is the only thing inside the rim at full `lit`, so the row
    // it stands in has to go down by one glyph a beat until it runs off the foot.
    const auto headRow = [&](int phase, int col) {
        Framebuffer f = cleared();
        drawSpriteRain(f, at, body, kLit, phase);
        for (int oy = 0; oy < at.h(); ++oy)
            for (int ox = col * kFontW; ox < (col + 1) * kFontW; ++ox)
                if (at.inside(ox, oy) && !at.rim(ox, oy) &&
                    f.get(at.x + ox, at.y + oy) == kLit)
                    return oy / kFontH;
        return -1;
    };
    int fell = 0;
    for (int phase = 0; phase < 12; ++phase) {
        const int col = at.w() / kFontW / 2;
        const int now = headRow(phase, col), next = headRow(phase + 1, col);
        if (now < 0 || next < 0) continue;
        CHECK(next == now + 1 || next < now);
        fell += next == now + 1;
    }
    CHECK(fell > 0);
}

// --- Gate: a torn band's fringe is on its leading edge, whichever way it tore ---
void test_glitch_fringes_open_space_only() {
    // One opaque ink across the middle of its cell, so there is no inner edge to fringe.
    uint8_t bits[16 * 4] = {};
    for (int row = 0; row < 16; ++row) bits[row * 4 + 1] = bits[row * 4 + 2] = 0xFF;
    SpriteData s{};
    s.sheetW = s.frameW = 32; s.h = 16; s.frames = 1;
    s.bits = bits; s.ink = 0xFFFF;
    const int left = 100;

    int leftFringes = 0, rightFringes = 0;
    for (int phase = 0; phase < 256; phase += 32) {
        Framebuffer fb = cleared();
        drawSpriteGlitch(fb, {s, 0, left, 60, 1, 1}, kLit, kHotInk,
                         static_cast<uint8_t>(phase));
        const Rgb565 fringe = blend(kBack, kHotInk, 90);
        for (int y = 60; y < 60 + s.h; ++y) {
            int x0 = 0, x1 = kActiveW - 1;
            while (x0 < kActiveW && (fb.get(x0, y) == kBack || fb.get(x0, y) == fringe)) ++x0;
            while (x1 >= 0 && (fb.get(x1, y) == kBack || fb.get(x1, y) == fringe)) --x1;
            for (int x = x0; x <= x1; ++x) {
                const Rgb565 c = fb.get(x, y);
                CHECK(c == kLit || c == kHotInk || c == kBack);   // body, corrupt, dropout
            }
            leftFringes += fb.get(x0 - 1, y) == fringe && x0 < left + 8;
            rightFringes += fb.get(x1 + 1, y) == fringe && x1 > left + 23;
        }
    }
    CHECK(leftFringes > 0);
    CHECK(rightFringes > 0);
}

// --- Gate: a cell the sheet does not have, or a scale of nothing, draws nothing ---
void test_effects_refuse_a_cell_that_is_not_there() {
    const SpriteData& s = ASSET_SPR_PET_TADPOLL;
    const PlacedSprite bad[] = {{s, s.frames, 60, 60, 1, 1},
                                {s, -1, 60, 60, 1, 1},
                                {s, 0, 60, 60, 1, 1, s.rows},
                                {s, 0, 60, 60, 0, 1}};
    const CamoRamp ramp = camoRampFromTone(kLit, kCamoRampMax);
    for (const PlacedSprite& at : bad) {
        Framebuffer fb = cleared();
        drawSpriteUpscaled(fb, at);
        drawSpriteTinted(fb, at, kLit, 255);
        drawSpriteFlash(fb, at, {kLit, 128});
        drawSpriteCamo(fb, at, {ramp, 255}, {kLit, 0});
        drawSpriteCloak(fb, at, 128, kLit, 0);
        drawSpriteRain(fb, at, kHotInk, kLit, 0);
        drawSpriteGlitch(fb, at, kLit, kHotInk, 0);
        drawShred(fb, at, kLit, 128);
        drawAbsorb(fb, at, {10, 10, kLit, 128, 255});
        if (at.num) drawSprite(fb, s, at.frame, at.x, at.y, at.row);
        CHECK(sameFrame(fb, cleared()));
    }
}
