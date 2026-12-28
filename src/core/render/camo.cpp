#include "core/render/camo.h"

#include <algorithm>
#include <utility>

#include "core/render/dissolve.h"
#include "core/render/framebuffer.h"
#include "core/render/sprite.h"

namespace mal {

namespace {

// How far ahead of the dissolve front the burn edge reaches, in hash units: wide enough to land on
// several frames of a sweep at ~4fps.
constexpr uint8_t kEdgeSpan = 26;

// How far the ENDS of a derived ramp are pulled off its colour, toward black and toward white.
// Pulled the whole way, every skin would end at the same two tones.
constexpr int kCamoToneEndPct = 75;

// Scaled off the colour's own channels, so a ramp cannot come out INVERTED whatever it is built
// from: anchored to PAPER and INK, a near-white pulled "up" would come out darker.
Rgb565 shadeDown(Rgb565 c, int pct) {
    return rgb565(static_cast<uint8_t>(r8(c) * (100 - pct) / 100),
                  static_cast<uint8_t>(g8(c) * (100 - pct) / 100),
                  static_cast<uint8_t>(b8(c) * (100 - pct) / 100));
}
Rgb565 liftUp(Rgb565 c, int pct) {
    return rgb565(static_cast<uint8_t>(r8(c) + (255 - r8(c)) * pct / 100),
                  static_cast<uint8_t>(g8(c) + (255 - g8(c)) * pct / 100),
                  static_cast<uint8_t>(b8(c) + (255 - b8(c)) * pct / 100));
}

// A colour's place in a ramp, by luminance: the worn palette is indexed by the value of the pixel
// it replaces, so a lit crown stays lit and a core shadow stays a shadow, whoever is being painted.
Rgb565 wornTone(Rgb565 src, const CamoRamp& ramp) {
    int i = static_cast<int>(luminance(src) * ramp.count);
    if (i < 0) i = 0;
    if (i >= ramp.count) i = ramp.count - 1;
    return ramp.tone[i];
}

// The colours one frame uses, and how often. Larger than kCamoRampMax, so the ranking picks from a
// real distribution; one that overflows it only misses its rarest.
struct ToneTally {
    static constexpr int kSeen = 32;
    Rgb565 tone[kSeen] = {};
    int count[kSeen] = {};
    int used = 0;

    void add(Rgb565 c) {
        for (int i = 0; i < used; ++i)
            if (tone[i] == c) { ++count[i]; return; }
        if (used < kSeen) { tone[used] = c; count[used] = 1; ++used; }
    }
    // The most-used tone still counted, the first of equals, or -1 when none is.
    int mostUsed() const {
        int pick = -1;
        for (int i = 0; i < used; ++i)
            if (count[i] > 0 && (pick < 0 || count[i] > count[pick])) pick = i;
        return pick;
    }
};

ToneTally tallyTones(const SpriteData& s, int frame, int row) {
    ToneTally t;
    const int fx0 = frame * s.frameW, fy0 = row * s.h;
    for (int y = 0; y < s.h; ++y)
        for (int x = 0; x < s.frameW; ++x)
            if (spriteAlphaAt(s, fx0 + x, fy0 + y) >= kSpriteSolid)
                t.add(spriteColorAt(s, fx0 + x, fy0 + y));
    return t;
}

// The nearest rung to `rung` with no real colour on it, or -1. Outward from its own rung,
// darker side first at equal distance so the same sprite always ranks the same way.
int nearestFreeRung(const bool (&claimed)[kCamoRampMax], int rung) {
    for (int d = 0; d < kCamoRampMax; ++d) {
        if (rung - d >= 0 && !claimed[rung - d]) return rung - d;
        if (rung + d < kCamoRampMax && !claimed[rung + d]) return rung + d;
    }
    return -1;
}

// The real colours, most-used first, each on the rung its own luminance belongs to, or the nearest
// free one: a real tone off its own rung carries more of the creature than an invented shade does.
// Two-tone creatures put both hues at the same lightness on purpose.
void placeRealTones(ToneTally& tones, CamoRamp& ramp) {
    bool claimed[kCamoRampMax] = {false};
    for (int pick = tones.mostUsed(); pick >= 0; pick = tones.mostUsed()) {
        tones.count[pick] = 0;
        const int own = std::clamp(
            static_cast<int>(luminance(tones.tone[pick]) * kCamoRampMax), 0, kCamoRampMax - 1);
        const int rung = nearestFreeRung(claimed, own);
        if (rung < 0) return;   // every rung wears a real colour already
        claimed[rung] = true;
        ramp.tone[rung] = tones.tone[pick];
    }
}

// A VALUE SCALE above all else, which a colour moved off its own rung can put out of order.
void sortByLuminance(CamoRamp& ramp) {
    for (int i = 0; i < ramp.count; ++i)
        for (int j = i + 1; j < ramp.count; ++j)
            if (luminance(ramp.tone[j]) < luminance(ramp.tone[i]))
                std::swap(ramp.tone[i], ramp.tone[j]);
}

}  // namespace

CamoRamp camoRampFrom(const SpriteData& s, int frame, int row) {
    if (!spriteHasCell(s, frame, row)) return {};
    // A 1-bit mask's ink is its whole palette: a pet camouflaged as a Worm goes GREYSCALE rather
    // than flat white.
    if (spriteIsMask(s)) return camoRampFromTone(s.ink, kCamoRampMax);

    ToneTally tones = tallyTones(s, frame, row);
    if (tones.used == 0) return {};

    // The most-used tone is what the creature reads AS. A ladder off it fills every rung before a
    // real colour is placed, so no pet is left half-painted.
    CamoRamp out = camoRampFromTone(tones.tone[tones.mostUsed()], kCamoRampMax);
    placeRealTones(tones, out);
    sortByLuminance(out);
    return out;
}

CamoRamp camoRampFromTone(Rgb565 base, int steps) {
    CamoRamp out;
    if (steps < 2) steps = 2;
    if (steps > kCamoRampMax) steps = kCamoRampMax;
    out.count = steps;
    // `base` sits in the MIDDLE of its own ramp, so the colour the caller named is the one the eye
    // reads as the skin.
    const Rgb565 floorTone = shadeDown(base, kCamoToneEndPct);
    const Rgb565 ceilTone = liftUp(base, kCamoToneEndPct);
    const int mid = (steps - 1) / 2;
    for (int i = 0; i < steps; ++i) {
        if (i == mid) { out.tone[i] = base; continue; }
        if (i < mid) {
            out.tone[i] = blend(floorTone, base, static_cast<uint8_t>(255 * i / mid));
        } else {
            const int span = steps - 1 - mid;
            out.tone[i] =
                blend(base, ceilTone, static_cast<uint8_t>(255 * (i - mid) / span));
        }
    }
    return out;
}

void drawSpriteCamo(Framebuffer& fb, const PlacedSprite& at, const CamoWear& wear,
                    SpriteFlash flash) {
    if (!at.drawable()) return;
    const CamoRamp& ramp = wear.ramp;
    const uint8_t level = wear.level;
    const CamoRamp* const from = wear.from && !wear.from->empty() ? wear.from : nullptr;
    // Not camouflaged is the ordinary draw, flash and all, or the palette it is dissolving from,
    // fully worn.
    if (ramp.empty() || level == 0) {
        if (from)
            drawSpriteCamo(fb, at, {*from, 255}, flash);
        else
            drawSpriteFlash(fb, at, flash);
        return;
    }
    const Rgb565 burn = ramp.tone[ramp.count - 1];
    const int dw = at.w(), dh = at.h();
    for (int oy = 0; oy < dh; ++oy) {
        const int py = at.srcY(oy);
        for (int ox = 0; ox < dw; ++ox) {
            const int px = at.srcX(ox);
            const Rgb565 own = spriteColorAt(at.s, px, py);
            // Hashed on the SOURCE pixel, so the grain belongs to the sprite: it does not crawl
            // with the scale, and it turns with a mirrored draw.
            const uint8_t h = dissolveHash(px, py) & 0xFF;
            Rgb565 c = from ? wornTone(own, *from) : own;
            // Inclusive, so a settled 255 leaves no speckle of burn edge behind.
            if (h <= level)
                c = wornTone(own, ramp);
            else if (h < static_cast<int>(level) + kEdgeSpan)
                c = burn;
            // On whatever colour the pixel ended up, so a hit does not undress the pet.
            if (flash.amt > 0) c = blend(c, flash.color, flash.amt);
            fb.blendPixel(at.x + ox, at.y + oy, c, spriteAlphaAt(at.s, px, py));
        }
    }
}

uint8_t camoAdvance(uint8_t level, bool worn) {
    const int target = worn ? 255 : 0;
    int v = level;
    if (v < target) v = v + kCamoFadeStep > target ? target : v + kCamoFadeStep;
    else if (v > target) v = v - kCamoFadeStep < target ? target : v - kCamoFadeStep;
    return static_cast<uint8_t>(v);
}

}  // namespace mal
