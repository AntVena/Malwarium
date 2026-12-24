#include "core/app/game/home_habitat.h"

#include <algorithm>

#include "core/render/framebuffer.h"
#include "core/render/canvas.h"
#include "core/render/font.h"
#include "core/render/palette.h"
#include "core/render/shred.h"
#include "core/render/sprite.h"
#include "generated/assets.h"

// habitat_lure.cpp: the bait a skimming line sets between skims (core/model/idle_lure.h).
// Prize tags on lines out of the pet's head, the cursor that comes in for one, and the
// reel back to the pet's mouth. Lines start at the origin the habitat passes, the top of
// the pet's body.

namespace mal {

namespace {

// Where each tag hangs off the origin, active px, and what it promises.
struct TagSeat {
    int dx, dy;
    const char* prize;
};
constexpr TagSeat kTagSeats[kIdleLureTags] = {
    {-74, -10, "WIN!"},
    {0, -40, "FREE"},
    {74, -10, "$$$"},
};
// The tag's body (past its point and eyelet) in logical px, where the prize is written;
// the eyelet the line ties to.
constexpr int kTagBodyX0 = 6, kTagBodyX1 = 26;
constexpr int kTagEyeX = 4, kTagEyeY = 5;
constexpr int kLineDash = 3;

void dottedLine(Framebuffer& fb, int x0, int y0, int x1, int y1, Rgb565 c) {
    const int dx = x1 - x0, dy = y1 - y0;
    const int steps = (dx < 0 ? -dx : dx) > (dy < 0 ? -dy : dy) ? (dx < 0 ? -dx : dx)
                                                                : (dy < 0 ? -dy : dy);
    for (int i = 0; i <= steps; ++i) {
        if ((i / kLineDash) & 1) continue;
        const int x = steps ? x0 + dx * i / steps : x0;
        const int y = steps ? y0 + dy * i / steps : y0;
        fb.blendPixel(x, y, c, 255);
    }
}

int tagWidth() { return ASSET_SPR_LURE_TAG.frameW * kScaleNum / kScaleDen; }
int tagHeight() { return ASSET_SPR_LURE_TAG.h * kScaleNum / kScaleDen; }

struct Spot {
    int x, y;
};

// What the lines hang from, and the highest row a tag may use.
struct LureSeat {
    Spot origin;
    int ceiling;
};

// Where a tag hangs off the origin, kept on screen and under `ceiling`.
Spot tagSeat(const TagSeat& seat, Spot origin, int ceiling) {
    return {std::clamp(origin.x + seat.dx - tagWidth() / 2, 2, kActiveW - tagWidth() - 2),
            std::clamp(origin.y + seat.dy - tagHeight() / 2, ceiling,
                       kLivingBottom - tagHeight())};
}

// Where tag `i` is this beat: flying out on the cast, bobbing on its line, then reeled home
// to the origin.
Spot tagSpot(const IdleLure& lure, int i, const LureSeat& from, int beat) {
    const Spot origin = from.origin;
    const Spot seat = tagSeat(kTagSeats[i], origin, from.ceiling);
    const Spot home = {origin.x - logicalToActive(kTagEyeX), origin.y - logicalToActive(kTagEyeY)};
    const int step = lure.beatInStage() + 1, len = IdleLure::stageBeats(lure.stage());
    if (lure.stage() == LureStage::Cast)
        return {lerp(home.x, seat.x, step, len), lerp(home.y, seat.y, step, len)};
    if (lure.stage() == LureStage::Reel)
        return {lerp(seat.x, home.x, step, len), lerp(seat.y, home.y, step, len)};
    return {seat.x, seat.y + (((beat + i) & 1) ? 1 : 0)};
}

// A tag, lit while it is the one being clicked. Its prize is written once it has settled.
void drawTag(Framebuffer& fb, const IdleLure& lure, int i, Spot at, int beat) {
    const LureStage stage = lure.stage();
    const bool hit = i == lure.target() && stage == LureStage::Click && (beat & 1) == 0;
    const int bx0 = at.x + logicalToActive(kTagBodyX0);
    const int bx1 = at.x + logicalToActive(kTagBodyX1);
    fb.fillRect(bx0, at.y + 2, bx1 - bx0, tagHeight() - 4, palColor(hit ? Pal::HOT : Pal::PAPER));
    drawSpriteUpscaled(fb, {ASSET_SPR_LURE_TAG, 0, at.x, at.y, kScaleNum, kScaleDen});
    if (stage == LureStage::Cast || stage == LureStage::Reel) return;
    const char* prize = kTagSeats[i].prize;
    drawText(fb, bx0 + (bx1 - bx0 - textWidth(prize)) / 2 + 1, at.y + (tagHeight() - kFontH) / 2,
             prize, palColor(hit ? Pal::PAPER : Pal::INK));
}

// The cursor: in from the edge to the middle of its tag, a click, then dragged home hooked to
// the tag, and eaten there.
void drawLureCursor(Framebuffer& fb, const IdleLure& lure, const LureSeat& from, int beat) {
    const Spot origin = from.origin;
    const LureStage stage = lure.stage();
    if (stage < LureStage::Approach) return;
    const SpriteData& cur = ASSET_SPR_LURE_CURSOR;
    // The arrow's tip sits a few px into its cell (tools/gen_worm_art.py's cursor).
    const int tipX = logicalToActive(3), tipY = logicalToActive(2);
    const int step = lure.beatInStage() + 1, len = IdleLure::stageBeats(stage);
    if (stage == LureStage::Eat) {
        drawShred(fb, {cur, 0, origin.x - tipX, origin.y - tipY, kScaleNum, kScaleDen},
                  palColor(Pal::INK), static_cast<uint8_t>(step * 255 / len));
        return;
    }
    const Spot tag = tagSpot(lure, lure.target(), from, beat);
    Spot at = {tag.x + (logicalToActive(kTagBodyX0) + logicalToActive(kTagBodyX1)) / 2,
               tag.y + tagHeight() / 2};
    if (stage == LureStage::Approach) {
        const int fromX = lure.edge() < 0 ? -(cur.frameW * kScaleNum / kScaleDen) : kActiveW;
        at.x = lerp(fromX, at.x, step, len);
    }
    drawSpriteUpscaled(fb, {cur, stage == LureStage::Click ? 1 : 0, at.x - tipX, at.y - tipY,
                            kScaleNum, kScaleDen});
}

}  // namespace

void HomeHabitat::drawLure(Framebuffer& fb, int originX, int originY, const HabitatView& v) const {
    if (lure_.stage() == LureStage::Rest) return;
    const int beat = v.beat;
    const LureSeat from = {{originX, originY}, v.markCeiling};
    if (lure_.stage() != LureStage::Eat) {
        Spot tags[kIdleLureTags];
        for (int i = 0; i < kIdleLureTags; ++i) {
            tags[i] = tagSpot(lure_, i, from, beat);
            dottedLine(fb, originX, originY, tags[i].x + logicalToActive(kTagEyeX),
                       tags[i].y + logicalToActive(kTagEyeY), palColor(Pal::INK_DIM));
        }
        for (int i = 0; i < kIdleLureTags; ++i) drawTag(fb, lure_, i, tags[i], beat);
    }
    drawLureCursor(fb, lure_, from, beat);
}

}  // namespace mal
