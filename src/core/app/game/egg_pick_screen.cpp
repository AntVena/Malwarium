#include "core/app/game/egg_pick_screen.h"

#include <algorithm>
#include <cstdio>

#include "core/model/egg_pick.h"
#include "core/render/canvas.h"
#include "core/render/font.h"
#include "core/render/framebuffer.h"
#include "core/render/palette.h"
#include "core/ui/button_hints.h"
#include "core/ui/widgets.h"
#include "core/render/sprite.h"
#include "generated/assets.h"

// A Phishing or Metamorphic egg is laid into a raft of identical decoys (BG_EGG_CLUTCH),
// one of which is quietly swapped for the live egg (SPR_EGG_PHISH_MICRO). Every decoy is
// baked into the backdrop and dead still; only the live tile animates, so MOTION is the
// only tell and the puzzle reads with the colour stripped out.

namespace mal {

namespace {

// The clutch panel's own geometry, baked into BG_EGG_CLUTCH: a 112x56 field of 14px
// cells, 8 across and 4 down, with odd rows shifted half a cell so the raft doesn't
// read as a grid. That shift pushes the last odd-row cell off the right edge, where it
// wraps around to the left: see slotWraps below.
constexpr int kClutchW = 112;
constexpr int kClutchH = 56;
constexpr int kCell = 14;
constexpr int kOddRowShift = kCell / 2;
constexpr int kSlots = kEggPickCols * kEggPickRows;

int slotCol(int slot) { return slot % kEggPickCols; }
int slotRow(int slot) { return slot / kEggPickCols; }

// Top-left of a slot's cell in panel space. Odd rows are shifted, which can push a cell
// past the right edge; it wraps modulo the panel width and is ALSO drawn one panel to
// the left so the two halves line up (BG_EGG_CLUTCH bakes both halves in).
int slotX(int slot) {
    return (slotCol(slot) * kCell + (slotRow(slot) % 2) * kOddRowShift) % kClutchW;
}
int slotY(int slot) { return slotRow(slot) * kCell; }

// A wrapped cell straddles both edges of the panel, so it can't be honestly said to be
// in the left half or the right half. Decoys may sit there, but the live egg never does,
// so the target draw has one position and the egg is never on both sides.
bool slotWraps(int slot) { return slotX(slot) + kCell > kClutchW; }

}  // namespace

bool EggPickScreen::slotCanHideEgg(int slot) {
    return slot >= 0 && slot < kSlots && !slotWraps(slot);
}

void EggPickScreen::onButton(EggPickHost& host, const ButtonEvent& ev) {
    // A and C AIM at the first/second half of the clutch (left/top vs right/bottom,
    // whichever way this round cuts) and B commits that half. C is not back here, and
    // the modal cannot be cancelled. The RULES overlay is the one exception: while it's
    // up, B/C read as its scroll/close instead, same as every other engine.
    if (host.onGameBriefInput(ev)) return;
    if (ev.button == Button::A) host.eggPickAim(EggHalf::First);
    else if (ev.button == Button::C) host.eggPickAim(EggHalf::Second);
    else if (ev.button == Button::B) host.eggPickCommit();
}

// --- Render ----------------------------------------------------------------

namespace {

// A solid triangle on the 5x7 text grid, so an arrow can sit inline with a button
// letter. The built-in font has no arrow glyphs (the same gap drawRowCursor fills for
// the focused-row marker), and the direction is the information: it shows which half
// the button claims.
enum class Arrow { Left, Right, Up, Down };

void drawArrow(Framebuffer& fb, int x, int y, Arrow dir, Rgb565 c) {
    for (int r = 0; r < kFontH; ++r) {
        for (int col = 0; col < kFontW; ++col) {
            // Distance from the tip along the arrow's axis; the triangle widens by one
            // pixel per step away from it.
            int along, across, span;
            switch (dir) {
                case Arrow::Left:  along = col;             across = r;   span = kFontH; break;
                case Arrow::Right: along = kFontW - 1 - col; across = r;  span = kFontH; break;
                case Arrow::Up:    along = r;               across = col; span = kFontW; break;
                case Arrow::Down:  along = kFontH - 1 - r;  across = col; span = kFontW; break;
            }
            const int half = span / 2;
            if (across >= half - along && across <= half + along) fb.set(x + col, y + r, c);
        }
    }
}

// How big a crop of `colSpan` x `rowSpan` CELLS reads at, in whole-pixel zoom. Shrinks
// less than one pass in from the full raft (there's nowhere smaller to grow into yet)
// and grows as the span narrows, so the surviving batch keeps filling roughly the same
// stage instead of shrinking to a speck in the middle of an empty panel.
int cropZoom(int colSpan, int rowSpan) {
    constexpr int kAvailW = 200, kAvailH = 120;
    const int zw = kAvailW / (colSpan * kCell);
    const int zh = kAvailH / (rowSpan * kCell);
    const int z = zw < zh ? zw : zh;
    return z < 2 ? 2 : z;
}

// Blit a SHEET-space rectangle of the clutch backdrop, upscaled by `zoom`. The x axis
// samples modulo the sheet width, the same wrap slotX() itself uses: a crop that
// includes an odd row's half-cell shift needs it (see kOddRowShift), and it costs
// nothing when the crop never reaches the wrap.
void drawClutchCrop(Framebuffer& fb, const Rect& src, int destX, int destY, int zoom) {
    const SpriteData& s = ASSET_BG_EGG_CLUTCH;
    for (int oy = 0; oy < src.h * zoom; ++oy) {
        const int py = src.y + oy / zoom;
        for (int ox = 0; ox < src.w * zoom; ++ox) {
            const int px = (src.x + ox / zoom) % kClutchW;
            fb.blendPixel(destX + ox, destY + oy, spriteColorAt(s, px, py),
                          spriteAlphaAt(s, px, py));
        }
    }
}

}  // namespace

namespace {

// Which part of the raft is on screen, and where: SHEET-space `src`, drawn at `zoom` with
// its top left at (destX, destY).
struct ClutchCrop {
    Rect src;
    int destX, destY, zoom;
    int w() const { return src.w * zoom; }
    int h() const { return src.h * zoom; }
};

ClutchCrop centredCrop(const Rect& src, int zoom) {
    return {src, kActiveW / 2 - (src.w * zoom) / 2, kActiveH / 2 - (src.h * zoom) / 2, zoom};
}

// Crop to the batch the player can still actually pick: eliminated cells aren't
// drawn at all, so the buttons' effect is never hidden under a wash over the
// whole raft. Running, that's the surviving span (both row parities' half-shift
// included, because that is the real shape of those cells: see kOddRowShift).
// Resolved, it narrows to the live egg's own cell alone, blown up as large as
// the panel allows, so a miss shows the actual tile that got away rather than
// asking the player to spot it in the full raft.
ClutchCrop clutchCrop(const EggPick& p) {
    if (p.resolved)
        return centredCrop({slotX(p.target), slotY(p.target), kCell, kCell}, cropZoom(1, 1));
    // The shift only ever widens the box; a span already covering every column wraps back
    // onto itself rather than actually needing the extra width, so cap it at the sheet's own
    // size instead of overhanging both panel edges.
    const int w = std::min(p.colSpan * kCell + kOddRowShift, kClutchW);
    return centredCrop({p.col * kCell, p.row * kCell, w, p.rowSpan * kCell},
                       cropZoom(p.colSpan, p.rowSpan));
}

// The live egg, in that same cropped/zoomed space. It's always inside the crop.
// Running, because EggPick::commit resolves the pick the instant it isn't; resolved,
// because the crop IS its cell, so its offset from the crop's own origin is what
// places it, wrapping the same way slotX() does.
void drawLiveEgg(Framebuffer& fb, const EggPick& p, const ClutchCrop& crop, int beat) {
    const int tx = slotX(p.target), ty = slotY(p.target);
    int dx = tx - crop.src.x;
    if (dx < 0) dx += kClutchW;
    const int dy = ty - crop.src.y;
    drawSpriteUpscaled(fb, {ASSET_SPR_EGG_PHISH_MICRO, beat & 1,
                        crop.destX + dx * crop.zoom, crop.destY + dy * crop.zoom,
                            crop.zoom, 1});
}

void drawVerdict(Framebuffer& fb, const EggPickHost& host, const EggPick& p) {
    const char* verdict = p.won ? "LIVE EGG FOUND" : "DECOY - IT GOT AWAY";
    // The effect line is the one thing an arcade raft can't inherit: there is no
    // egg behind it, so it names the payout screen that comes next instead of a
    // clock it didn't touch.
    const char* effect = host.inArcadeRun() ? (p.won ? "CABINET CLEARED" : "NO PRIZE")
                         : p.won ? "HATCHES TWICE AS FAST"
                                       : "HATCHES ON ITS OWN CLOCK";
    drawTextCentered(fb, 30, verdict, palColor(Pal::INK));
    drawTextCentered(fb, 186, effect,
                     p.won ? palColor(Pal::ACCENT) : palColor(Pal::INK_DIM));
    const char* hint = "B CONTINUE";
    drawButtonHintCentered(fb, 204, hint, palColor(Pal::INK_DIM));
}

// A solid bar down the outer edge of the aimed half, against the crop, because
// eliminated cells are not drawn. The aim reads by shape and position alone.
void drawAimBar(Framebuffer& fb, const EggPick& p, const ClutchCrop& crop) {
    constexpr int kEdge = 4;
    const Rgb565 aim = palColor(Pal::ACCENT);
    if (p.splitsColumns())
        fb.fillRect(p.secondHalf ? crop.destX + crop.w() - kEdge : crop.destX, crop.destY, kEdge,
                    crop.h(), aim);
    else
        fb.fillRect(crop.destX, p.secondHalf ? crop.destY + crop.h() - kEdge : crop.destY,
                    crop.w(), kEdge, aim);
}

// UI_HINT_BAND. A and C aim here instead of stepping and cancelling, so the band
// spells that out, laid out like the buttons: A left, B middle, C right, each arrow
// pointing at the half that button claims. The aimed one is lit and the other dim,
// so the band shows the choice a second way.
void drawAimBand(Framebuffer& fb, const EggPick& p) {
    constexpr int kHintY = 204;
    constexpr int kPad = 10;
    const Rgb565 lit = palColor(Pal::ACCENT), dim = palColor(Pal::INK_DIM);
    const Rgb565 aCol = p.secondHalf ? dim : lit;
    const Rgb565 cCol = p.secondHalf ? lit : dim;
    const Arrow aDir = p.splitsColumns() ? Arrow::Left : Arrow::Up;
    const Arrow cDir = p.splitsColumns() ? Arrow::Right : Arrow::Down;

    drawArrow(fb, kPad, kHintY, aDir, aCol);
    drawText(fb, kPad + kFontW + 3, kHintY, "A", aCol);

    const char* mid = "B PICK";
    drawButtonHintCentered(fb, kHintY, mid, palColor(Pal::INK));

    const int cx = kActiveW - kPad - kFontW;
    drawText(fb, cx - kFontW - 3, kHintY, "C", cCol);
    drawArrow(fb, cx, kHintY, cDir, cCol);
}

}  // namespace

void EggPickScreen::draw(Framebuffer& fb, const EggPickHost& host) const {
    if (host.gameBriefOpen()) { host.drawGameBrief(fb); return; }
    fb.clear(palColor(Pal::PAPER));
    const EggPick* pick = host.eggPick();
    if (!pick) return;
    const EggPick& p = *pick;

    drawTextCentered(fb, 14, "SPOT THE PHISH", palColor(Pal::INK));
    const ClutchCrop crop = clutchCrop(p);
    drawClutchCrop(fb, crop.src, crop.destX, crop.destY, crop.zoom);
    drawLiveEgg(fb, p, crop, host.screenBeat());
    if (p.resolved) {
        drawVerdict(fb, host, p);
        return;
    }

    char round[24];
    std::snprintf(round, sizeof(round), "ROUND %d / %d", p.round + 1,
                  p.rounds);
    drawTextCentered(fb, 30, round, palColor(Pal::INK_DIM));

    drawAimBar(fb, p, crop);
    const char* aimed = p.splitsColumns() ? (p.secondHalf ? "RIGHT HALF" : "LEFT HALF")
                                          : (p.secondHalf ? "BOTTOM HALF" : "TOP HALF");
    drawTextCentered(fb, 186, aimed, palColor(Pal::INK));
    drawAimBand(fb, p);
}

}  // namespace mal
