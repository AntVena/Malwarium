#include "core/render/absorb.h"

#include <algorithm>
#include <cstdlib>

#include "core/render/canvas.h"
#include "core/render/dissolve.h"
#include "core/render/framebuffer.h"
#include "core/render/sprite.h"

namespace mal {

namespace {

// Of a block's departure time, how much is where it sits and how much is scatter: enough of the
// first that the glyph erodes from the pet's side, enough of the second that the edge is ragged.
constexpr int kGradientShare = 3;   // of 4

// The sweep's first part holds every departure, or the last blocks to go would teleport.
constexpr int kDepartSpan = 176;    // of 255

// How far the stream swells sideways, mid-flight.
constexpr int kFanPx = 16;

// Where in its flight a block drops to a single pixel and fades.
constexpr uint8_t kTailFrom = 200;
constexpr uint8_t kTailAlpha = 60;

// A block about to go shivers for this much of the sweep first.
constexpr uint8_t kShiverLead = 28;

// The pet's swallow, which builds as the stream closes on it and decays once it has landed.
constexpr uint8_t kFlashFrom = 150;
constexpr uint8_t kFlashPeak = 105;
constexpr int kGlowBeats = 2;

// The gap the waiting glyph keeps from the creature's drawn edge.
constexpr int kGlyphGap = 10;

int easeOut(int q) { return 255 - (255 - q) * (255 - q) / 255; }

// Which way the mouth is from the middle of a cell, to order its blocks by.
struct Pull {
    int cellW, cellH, x, y;
    // How far a block is from the mouth's side, 0 nearest..255.
    int distance(int px, int py) const {
        const int span = cellW / 2 * std::abs(x) + cellH / 2 * std::abs(y);
        if (span <= 0) return 128;
        const int along = (px - cellW / 2) * x + (py - cellH / 2) * y;
        return std::clamp((span - along) * 255 / (2 * span), 0, 255);
    }
};

// One block of the glyph where it rests, and the scatter its departure, shiver and fan are cut
// from.
struct Block {
    Rect rest;
    Rgb565 color;
    uint32_t scatter;
    // -1..1, off the two bits at `at`.
    int jitter(int at) const {
        const auto bit = [&](int i) { return static_cast<int>((scatter >> i) & 1u); };
        return bit(at) - bit(at + 1);
    }
    // -16..15, off the five bits at `at`.
    int spread(int at) const { return static_cast<int>((scatter >> at) & 31u) - 16; }
};

// A block `q` of 255 of the way from its rest to the mouth.
void drawFlight(Framebuffer& fb, const Block& b, const AbsorbStream& stream, int q) {
    const int e = easeOut(q);
    const int fan = (q * (255 - q)) / 255;     // 0 at both ends
    const int x = b.rest.x + (stream.toX - b.rest.x) * e / 255 +
                  b.spread(12) * fan * kFanPx / (64 * 16);
    const int y = b.rest.y + (stream.toY - b.rest.y) * e / 255 +
                  b.spread(17) * fan * kFanPx / (64 * 16);
    if (q <= kTailFrom) {
        fb.fillRect(x, y, b.rest.w, b.rest.h, b.color);
        return;
    }
    const int faded = (q - kTailFrom) * (255 - kTailAlpha) / (255 - kTailFrom);
    fb.blendRect(x, y, 1, 1, b.color, static_cast<uint8_t>(255 - faded));
}

}  // namespace

void drawAbsorb(Framebuffer& fb, const PlacedSprite& at, const AbsorbStream& stream) {
    if (!at.drawable()) return;
    const SpriteData& s = at.s;
    const Pull pull{s.frameW, s.h, stream.toX - (at.x + at.w() / 2),
                    stream.toY - (at.y + at.h() / 2)};
    for (int py = 0; py < s.h; ++py) {
        for (int px = 0; px < s.frameW; ++px) {
            const int sx = spriteSrcX(s, at.frame, px, at.mirror), sy = at.row * s.h + py;
            if (spriteAlphaAt(s, sx, sy) < kSpriteSolid) continue;
            const Block b{at.block(px, py), spriteTintedColorAt(s, sx, sy, stream.tint),
                          dissolveHash(px, py)};

            // Its place in the queue to leave. One past the bite is not in this mouthful, and
            // holds perfectly still, which is what makes a declined glyph read as declined.
            const int rank = (pull.distance(px, py) * kGradientShare +
                              static_cast<int>(b.scatter & 0xFFu)) / (kGradientShare + 1);
            const int depart = rank * kDepartSpan / 255;
            if (rank >= stream.bite || stream.progress < depart) {
                const bool shivers =
                    rank < stream.bite && stream.progress + kShiverLead > depart;
                fb.fillRect(b.rest.x + (shivers ? b.jitter(8) : 0),
                            b.rest.y + (shivers ? b.jitter(10) : 0), b.rest.w, b.rest.h, b.color);
                continue;
            }
            // By its own remaining sweep, so they leave raggedly and all land on one beat.
            const int q = (stream.progress - depart) * 255 / (255 - depart);
            if (q < 255) drawFlight(fb, b, stream, q);
        }
    }
}

void drawPetAbsorbing(Framebuffer& fb, const SeatedEater& eater, const AbsorbedGlyph& food,
                      AbsorbPhase phase, int beat) {
    const auto [pet, petCx, petCy] = eater;
    const auto [glyph, tint] = food;
    const int petW = pet ? pet->frameW * kScaleNum / kScaleDen : 0;
    const int petH = pet ? pet->h * kScaleNum / kScaleDen : 0;
    const int petX = petCx - petW / 2;
    const int petY = petCy - petH / 2;

    if (glyph) {
        // Fed in the middle of what is DRAWN: a small creature may sit to one side of its cell.
        const int bodyX0 =
            pet ? petX + spriteContentX0(*pet) * kScaleNum / kScaleDen : petX;
        const int bodyX1 =
            pet ? petX + spriteContentX1(*pet) * kScaleNum / kScaleDen : petX;
        const int mouthX = (bodyX0 + bodyX1) / 2;
        const int mouthY = petCy;

        const int glyphW = glyph->frameW * kScaleNum / kScaleDen;
        const int glyphH = glyph->h * kScaleNum / kScaleDen;
        const int glyphX = std::max(2, bodyX0 - kGlyphGap - glyphW);

        // Before the pet, so a block that reaches the body passes behind it.
        drawAbsorb(fb, {*glyph, 0, glyphX, mouthY - glyphH / 2, kScaleNum, kScaleDen},
                   {mouthX, mouthY, tint, phase.progress, phase.bite});
    }

    if (pet)
        drawSpriteFlash(fb, {*pet, idleFrame(*pet, beat), petX, petY, kScaleNum, kScaleDen},
                        {tint, phase.flash});
}

AbsorbPhase absorbPhase(int beat, int startBeat, int beats, uint8_t bite) {
    if (beats <= 0) return {255, bite, 0};
    const int b = beat - startBeat;
    if (b <= 0) return {0, bite, 0};

    // By the size of the mouthful, so a bite of 0 never lights the pet up at all.
    const int amp = kFlashPeak * bite / 255;

    if (b >= beats) {
        // Squared, or the creature is still the wrong colour a whole beat after the flash.
        const int after = b - beats;
        const int left = kGlowBeats - after;
        const uint8_t glow =
            left <= 0 ? 0
                      : static_cast<uint8_t>(amp * left * left / (kGlowBeats * kGlowBeats));
        return {255, bite, glow};
    }

    const int p = b * 255 / beats;
    const int f = p < kFlashFrom ? 0 : amp * (p - kFlashFrom) / (255 - kFlashFrom);
    return {static_cast<uint8_t>(p), bite, static_cast<uint8_t>(f)};
}

} // namespace mal
