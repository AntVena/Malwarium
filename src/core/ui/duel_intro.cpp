#include "core/ui/duel_intro.h"

#include <algorithm>
#include <cstdio>

#include "core/render/canvas.h"
#include "core/render/font.h"
#include "core/render/framebuffer.h"
#include "core/render/palette.h"
#include "core/render/sprite.h"
#include "core/ui/layout.h"
#include "core/ui/theme.h"
#include "generated/assets.h"

namespace mal {

namespace {

// The rival's half over yours, the way the fight's gauges stack, with the stakes between.
constexpr int kStripTop = 99;
constexpr int kStripH = 26;
constexpr int kStripBottom = kStripTop + kStripH;
// Both halves slide in from their own side of the coming fight, then the strip lands.
constexpr int kSlideSteps = 5;

int slideOffset(int step) {
    const int left = std::max(0, kSlideSteps - step);
    return kActiveW * left * left / (kSlideSteps * kSlideSteps);   // easing out
}

// `right` seats the pet at that edge, looking across, with its captions on the other side.
void drawSide(Framebuffer& fb, const DuelIntroSide& s, int floorY, bool right, int slide,
              int beat) {
    const int dx = right ? slide : -slide;
    if (s.sprite) {
        const bool mirror = spriteMirrorToFace(*s.sprite, !right);
        const int x0 = spriteContentX0(*s.sprite, mirror) * kScaleNum / kScaleDen;
        const int x1 = spriteContentX1(*s.sprite, mirror) * kScaleNum / kScaleDen;
        const int x = right ? kActiveW - kMargin - x1 : kMargin - x0;
        drawSpriteUpscaled(fb, *s.sprite, idleFrame(*s.sprite, beat), x + dx,
                           floorY - s.sprite->h * kScaleNum / kScaleDen, kScaleNum, kScaleDen, 0,
                           mirror);
    }
    // Captions on the side away from the pet, hugging the outer edge of the card.
    int y = right ? kMargin : kActiveH - kMargin - kLineH * 3;
    const auto line = [&](const char* text, Rgb565 ink, FontFace face, int indent) {
        const int w = textWidth(text) + indent;
        const int x = (right ? kMargin : kActiveW - kMargin - w) + dx;
        fb.fillRect(x - 2, y - 2, w + 4, kLineH, palColor(Pal::PAPER));
        drawText(fb, x + indent, y, text, ink, 1, face);
        return x;
    };
    line(s.tag, palColor(Pal::INK), FontFace::Bold, 0);
    y += kLineH;
    line(s.petName, palColor(Pal::INK_DIM), FontFace::Regular, 0);
    if (!s.crewName[0]) return;
    y += kLineH;
    const Rgb565 side = teamColor(s.crewRed);
    const SpriteData& glyph = s.crewRed ? ASSET_ICON_TEAM_RED : ASSET_ICON_TEAM_BLUE;
    const int x = line(s.crewName, side, FontFace::Regular, glyph.frameW + 4);
    drawSpriteTinted(fb, glyph, 0, x, y + (kFontH - glyph.h) / 2, side);
}

}  // namespace

void drawDuelIntro(Framebuffer& fb, const DuelIntroView& v) {
    fb.clear(palColor(Pal::PAPER));
    const int slide = slideOffset(v.step);
    drawSide(fb, v.rival, kStripTop - 2, /*right=*/true, slide, v.beat);
    drawSide(fb, v.local, kActiveH - 4, /*right=*/false, slide, v.beat);

    if (slide > 0) return;
    const Rgb565 ink = palColor(Pal::PAPER);
    fb.fillRect(0, kStripTop, kActiveW, kStripH,
                palColor(v.caught ? Pal::HOT : v.flag ? Pal::WARN : Pal::ACCENT));
    const char* head = v.caught ? "CAUGHT!" : "VS";
    drawText(fb, (kActiveW - textWidth(head, 2)) / 2, kStripTop + (kStripH - 2 * kFontH) / 2, head,
             ink, 2);
    const int smallY = kStripTop + (kStripH - kFontH) / 2;
    char level[12];
    std::snprintf(level, sizeof(level), "LV %d", v.level);
    drawText(fb, kMargin, smallY, level, ink);
    if (v.flag) drawText(fb, kActiveW - kMargin - textWidth("FLAG"), smallY, "FLAG", ink);
}

}  // namespace mal
