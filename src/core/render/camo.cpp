#include "core/render/camo.h"

#include <algorithm>
#include <utility>

#include "core/render/dissolve.h"
#include "core/render/framebuffer.h"
#include "core/render/sprite.h"

namespace mal {

namespace {

// How far ahead of the dissolve front the burn edge reaches, in hash units. Wide enough
// to be seen at ~4fps: a one-step edge on a 4-frame sweep would land on at most one
// drawn frame and might land on none.
constexpr uint8_t kEdgeSpan = 26;

// How far the ENDS of a derived ramp (camoRampFromTone) are pulled off the colour it was
// built from: three quarters of the way down toward black and up toward white. That is
// a ramp with real shading in it and still recognisably the colour that was asked for;
// pulled the whole way, every skin would end at the same two tones and the ramps would
// only differ in the middle.
constexpr int kCamoToneEndPct = 75;

// The ends themselves, derived from the colour rather than from two palette tokens. An
// anchored ladder (PAPER at the bottom, INK at the top) reads well for a UI colour, but
// it INVERTS for any tone outside that band: a near-white sprite ink pulled "up" toward
// INK comes out darker than it started, and the ramp stops being a value scale, which is
// the one property everything downstream depends on. Scaling the colour's own channels
// cannot do that whatever it is handed.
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

// A colour's place in a ramp, by luminance. This is the whole trick: the worn palette
// is indexed by the value of the pixel being replaced, so a lit crown stays lit and a
// core shadow stays a shadow. Nothing here knows which creature is being painted.
Rgb565 wornTone(Rgb565 src, const CamoRamp& ramp) {
    int i = static_cast<int>(luminance(src) * ramp.count);
    if (i < 0) i = 0;
    if (i >= ramp.count) i = ramp.count - 1;
    return ramp.tone[i];
}

// The colours one frame uses, and how often. A fixed table: no allocation, and a sprite that
// overflows it is one whose rarest tones we can afford to miss. Kept deliberately larger than
// kCamoRampMax so the ranking chooses from a real distribution rather than from whatever
// happened to appear first.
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

// The real colours, most-used first, each landing on the rung its own luminance belongs to.
// Where that rung is already taken the colour moves to the nearest free one rather than
// being dropped: a rung holding a derived tone is a rung wearing a colour the other creature
// does not have, so filling it with a real one (even a rung off its own value) carries more
// of that creature than inventing a shade does. A palette with several tones packed into one
// value band is exactly where this pays, and it is common: two-tone creatures put both hues
// at the same lightness on purpose. Every rung still unclaimed at the end keeps the derived
// tone underneath.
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
// Sorting is nearly a no-op, and it is what guarantees the one property the remap depends on:
// a lit crown can never be repainted with a core shadow.
void sortByLuminance(CamoRamp& ramp) {
    for (int i = 0; i < ramp.count; ++i)
        for (int j = i + 1; j < ramp.count; ++j)
            if (luminance(ramp.tone[j]) < luminance(ramp.tone[i]))
                std::swap(ramp.tone[i], ramp.tone[j]);
}

}  // namespace

CamoRamp camoRampFrom(const SpriteData& s, int frame, int row) {
    if (frame < 0 || frame >= s.frames || row < 0 || row >= s.rows) return {};
    // A 1-bit mask has exactly one colour by construction, so there is nothing to rank:
    // its ink is both the main colour and the whole palette, and the ladder derived from
    // it is what turns a pet camouflaged as a Worm GREYSCALE rather than flat white.
    if (spriteIsMask(s)) return camoRampFromTone(s.ink, kCamoRampMax);

    ToneTally tones = tallyTones(s, frame, row);
    if (tones.used == 0) return {};

    // THE BASELINE. The most-used tone is what the creature reads AS, and a ladder
    // derived from it fills every rung before a single real colour is placed, so the
    // ramp is complete whatever the sprite turns out to have, and the pet is never left
    // half-painted or flattened.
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
    // `base` sits in the MIDDLE of its own ramp rather than at one end, so the colour
    // the caller named is the one the eye reads as the skin: a ladder that only ever
    // darkened it would wear as a different, muddier colour than the swatch beside it.
    // Below it the tones sink into shadow and above they lift toward the light, both
    // derived from the colour itself (shadeDown / liftUp) so the scale can never invert.
    const Rgb565 floorTone = shadeDown(base, kCamoToneEndPct);
    const Rgb565 ceilTone = liftUp(base, kCamoToneEndPct);
    const int mid = (steps - 1) / 2;
    for (int i = 0; i < steps; ++i) {
        if (i == mid) { out.tone[i] = base; continue; }
        if (i < mid) {
            // 0 is the deepest shadow; the step just under `base` barely moves it.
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
    // Not camouflaged at all is the ordinary draw: still carrying the caller's flash,
    // which is its own cue and nothing to do with this one. With a palette to fall back
    // TO, the same case is that palette fully worn, which is where a dissolve between
    // two skins starts and finishes.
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
            // Hashed on the SOURCE pixel, not the destination one, so the grain is a
            // property of the sprite and does not crawl when the scale changes, and,
            // for the same reason, turns with the creature rather than staying put
            // underneath it when the draw is mirrored.
            const uint8_t h = dissolveHash(px, py) & 0xFF;
            Rgb565 c = from ? wornTone(own, *from) : own;
            // Inclusive, so a settled 255 leaves nothing behind: the front has to be
            // able to pass the last hash value, or full camouflage keeps a speckle of
            // burn edge forever and the creature never actually settles.
            if (h <= level)
                c = wornTone(own, ramp);
            else if (h < static_cast<int>(level) + kEdgeSpan)
                c = burn;
            // The flash lands on whatever colour the pixel ended up, so a hit taken in
            // borrowed colours flashes the camouflaged creature instead of undressing it.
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
