// camo.h (FX_CAMO): the pet repainted in somebody else's colours, by dissolve.h's scatter like
// FX_ABSORB and FX_SHRED.
// The Metamorphic line rolls moves out of other lines' pools, and this is that borrowing made
// visible: while its live cast is another's, the pet IS their colours. A STATE and not a moment,
// held until it casts something else.
// Each pixel is re-coloured by WHERE ITS OWN LUMINANCE SITS in the worn palette, so the creature
// keeps its shading, where a flat tint (drawSpriteTinted) would lose the form.
#pragma once

#include <cstdint>
#include <cstring>

#include "core/render/color.h"
#include "core/render/sprite.h"

namespace mal {

class Framebuffer;
struct SpriteData;

constexpr int kCamoRampMax = 8;

// Darkest first, and ALWAYS complete: borrowed over part of a creature and its own over the rest
// reads as damage, not a disguise.
struct CamoRamp {
    Rgb565 tone[kCamoRampMax] = {};
    int count = 0;                       // 0 = nothing to wear; the effect no-ops
    bool empty() const { return count <= 0; }
};

// WHOSE colours are worn, as a source to be compared and carried about, and made into tones where
// the sprites are (FightScreen::draw). A fight's is picked by camoTarget (core/ui/combat_cues.h).
struct CamoTarget {
    // As camoTarget ranks them.
    enum class Source : uint8_t {
        Own,     // the creature's own: nothing is worn and the effect no-ops
        Rival,   // the fighter opposite, sampled off its sprite
        Line,    // a creature line, sampled off that line's own creature
    };
    Source source = Source::Own;
    // When `source` is Line.
    const char* line = nullptr;
};

inline bool operator==(const CamoTarget& a, const CamoTarget& b) {
    if (a.source != b.source) return false;
    if (!a.line || !b.line) return a.line == b.line;
    return std::strcmp(a.line, b.line) == 0;
}
inline bool operator!=(const CamoTarget& a, const CamoTarget& b) { return !(a == b); }

// The palette a sprite is drawn in. The ladder starts whole from its MAIN colour
// (camoRampFromTone), and its real colours are laid over that, commonest first, each on the rung
// its luminance belongs to. So a rich drawing is worn in its own colours, and a 1-bit Worm turns
// the pet greyscale with its shading intact.
// Sampling needs no table by line, and works on what has no line: a malbeast, a boss, the dummy.
CamoRamp camoRampFrom(const SpriteData& s, int frame = 0, int row = 0);

// From one named colour: a shadow of `base`, `base`, and a highlight. Built from a PAL_CORE token
// it follows a theme swap. `steps` is clamped to [2, kCamoRampMax].
CamoRamp camoRampFromTone(Rgb565 base, int steps = 5);

// `level` is how much is worn, 0 to 255. A pixel flips as its dissolve hash falls under it, so a
// CHANGE spreads as a scatter, and those just ahead of the front take the brightest tone.
// `from` is what the rest still wears: null for the creature's own colours, or the palette being
// left when it changes straight from one to another (the CHROMATOPHORE).
// `flash` goes OVER the recolour, or every hit would read as cancelling the disguise.
struct CamoWear {
    const CamoRamp& ramp;
    uint8_t level;
    const CamoRamp* from = nullptr;
};
void drawSpriteCamo(Framebuffer& fb, const PlacedSprite& at, const CamoWear& wear,
                    SpriteFlash flash = {});

// 255 in four ticks: done by the end of the swing it belongs to, and still visibly a scatter.
constexpr uint8_t kCamoFadeStep = 64;

// `worn` is asked fresh each tick (wearingBorrowedColours, ui/combat_cues.h), so there is nothing
// to reset. Settled at either end it stays there.
uint8_t camoAdvance(uint8_t level, bool worn);

} // namespace mal
