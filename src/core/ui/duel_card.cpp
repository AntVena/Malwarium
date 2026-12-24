#include "core/ui/duel_card.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>

#include "core/render/canvas.h"
#include "core/render/font.h"
#include "core/render/framebuffer.h"
#include "core/render/palette.h"
#include "core/render/sprite.h"
#include "core/ui/layout.h"
#include "core/ui/theme.h"
#include "core/ui/widgets.h"

namespace mal {

namespace {

// The rival's half over yours, the way the fight's gauges stack, with the stakes between.
constexpr int kStripTop = 99;
constexpr int kStripH = 26;
// Both halves slide in from their own side of the coming fight, then the strip lands.
constexpr int kSlideSteps = 5;

int slideOffset(int step) {
    const int left = std::max(0, kSlideSteps - step);
    return kActiveW * left * left / (kSlideSteps * kSlideSteps);   // easing out
}

// Which edge of the card a pet stands at, looking across, with its captions on the other
// side: the rival's half is over yours.
enum class CardSeat : uint8_t { Local, Rival };

// The pet stands `petSlide` out past its edge and the captions `slide`.
void drawSide(Framebuffer& fb, const DuelCardSide& s, CardSeat seat, int slide, int petSlide,
              int beat) {
    const bool right = seat == CardSeat::Rival;
    const int floorY = right ? kStripTop - 2 : kActiveH - 4;
    const int dx = right ? slide : -slide;
    if (s.sprite) {
        const Mirror mirror =
            spriteMirrorToFace(*s.sprite, right ? Facing::Left : Facing::Right);
        const int x0 = spriteContentX0(*s.sprite, mirror) * kScaleNum / kScaleDen;
        const int x1 = spriteContentX1(*s.sprite, mirror) * kScaleNum / kScaleDen;
        const int x = right ? kActiveW - kMargin - x1 : kMargin - x0;
        drawSpriteUpscaled(fb, {*s.sprite, idleFrame(*s.sprite, beat),
                            x + (right ? petSlide : -petSlide),
                            floorY - s.sprite->h * kScaleNum / kScaleDen, kScaleNum,
                            kScaleDen, 0, mirror});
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
    const Rgb565 side = teamColor(s.team);
    const SpriteData& glyph = teamGlyph(s.team);
    const int x = line(s.crewName, side, FontFace::Regular, glyph.frameW + 4);
    drawSpriteTinted(fb, glyph, 0, x, y + (kFontH - glyph.h) / 2, side);
}

void drawStrip(Framebuffer& fb, const char* head, Rgb565 fill) {
    fb.fillRect(0, kStripTop, kActiveW, kStripH, fill);
    drawTextCentered(fb, kStripTop + (kStripH - 2 * kFontH) / 2, head,
                     palColor(Pal::PAPER), 2);
}

constexpr int kFlagW = 30;
constexpr int kFlagH = 36;
void drawFlag(Framebuffer& fb, int x, int y, Rgb565 cloth) {
    fb.fillRect(x, y, 3, kFlagH, palColor(Pal::INK));
    for (int i = 0; i < 9; ++i)   // a pennant: widest at the hoist line, stepping to the tip
        fb.fillRect(x + 3, y + 2 + i * 2, (kFlagW - 3) * (9 - std::abs(i - 4) * 2) / 9, 2, cloth);
}

struct VerdictRow {
    const char* head;
    Pal fill;
    int winner;        // the side that stays: +1 local, -1 rival, 0 both
    bool flag;         // a flag was at stake, and ends beside the winner
    bool moves;        // ...having crossed from the other side
    bool locked;       // the local operator is locked out of that network
};
// By DuelVerdict.
constexpr VerdictRow kVerdicts[] = {
    {"YOU WON", Pal::CALM, +1, false, false, false},
    {"YOU LOST", Pal::HOT, -1, false, false, false},
    {"DRAW", Pal::INK_DIM, 0, false, false, false},
    {"FLAG TAKEN", Pal::CALM, +1, true, true, false},
    {"FLAG MISSED", Pal::HOT, -1, true, false, true},
    {"FLAG DEFENDED", Pal::CALM, +1, true, false, false},
    {"FLAG LOST", Pal::HOT, -1, true, true, true},
};

// The verdict's beats: both pets stand, the loser leaves and the flag crosses, the word lands.
constexpr int kVerdictStand = 3;
constexpr int kVerdictCross = 5;

}  // namespace

void drawDuelVerdict(Framebuffer& fb, const DuelVerdictView& v) {
    const VerdictRow& row = kVerdicts[static_cast<int>(v.verdict)];
    fb.clear(palColor(Pal::PAPER));
    const int crossed = std::clamp(v.step - kVerdictStand, 0, kVerdictCross);
    const int leave = kActiveW * crossed * crossed / (kVerdictCross * kVerdictCross);
    drawSide(fb, v.rival, CardSeat::Rival, 0, row.winner > 0 ? leave : 0, v.beat);
    drawSide(fb, v.local, CardSeat::Local, 0, row.winner < 0 ? leave : 0, v.beat);

    const bool landed = v.step >= kVerdictStand + kVerdictCross;
    if (landed) drawStrip(fb, row.head, palColor(row.fill));
    if (landed && row.locked)
        drawText(fb, kMargin, kStripTop + kStripH + 12, "LOCKED OUT", palColor(Pal::WARN));
    if (!row.flag) return;
    // Beside each pet, clear of its captions.
    const int rivalX = kMargin + 8, rivalY = kStripTop - kFlagH - 8;
    const int localX = kActiveW - kMargin - kFlagW - 8, localY = kStripTop + kStripH + 8;
    const int toLocal = row.winner > 0 ? (row.moves ? crossed : kVerdictCross)
                                       : (row.moves ? kVerdictCross - crossed : 0);
    drawFlag(fb, rivalX + (localX - rivalX) * toLocal / kVerdictCross,
             rivalY + (localY - rivalY) * toLocal / kVerdictCross, palColor(Pal::WARN));
}

void drawDuelIntro(Framebuffer& fb, const DuelIntroView& v) {
    fb.clear(palColor(Pal::PAPER));
    const int slide = slideOffset(v.step);
    drawSide(fb, v.rival, CardSeat::Rival, slide, slide, v.beat);
    drawSide(fb, v.local, CardSeat::Local, slide, slide, v.beat);

    if (slide > 0) return;
    const Rgb565 ink = palColor(Pal::PAPER);
    drawStrip(fb, v.caught ? "CAUGHT!" : "VS",
              palColor(v.caught ? Pal::HOT : v.flag ? Pal::WARN : Pal::ACCENT));
    const int smallY = kStripTop + (kStripH - kFontH) / 2;
    char level[12];
    std::snprintf(level, sizeof(level), "LV %d", v.level);
    drawText(fb, kMargin, smallY, level, ink);
    if (v.flag) drawText(fb, kActiveW - kMargin - textWidth("FLAG"), smallY, "FLAG", ink);
}

}  // namespace mal
