// tourney_screen.h: the picture ROCK THE DOCK is drawn as: where each entrant's row sits, where the
// tree's ties attach, and who stands on the dock. The rules are core/model/tournament.h's.
// THE FIELD IS THE TREE: eight rows in bracket order, with the ties in a gutter to their left,
// round 0 nearest the names.
// IT EMPTIES. A knocked-out entrant collapses to a stub, unless the cursor is on it, and that is
// where the room comes from to stand a fighter up later in the run.
// THE FOOT IS PINNED, so fighters always stand on the same plank and the field grows down toward
// it. The gap between is the harbour.
#pragma once

#include <cstdint>

#include "core/render/sprite.h"   // Mirror
#include "core/content/content_tournament.h"
#include "core/render/canvas.h"   // kActiveW / kActiveH: the foot is pinned to them
#include "core/render/font.h"
#include "core/render/scene.h"   // SceneGround: the arena hands its backdrop a floor
#include "core/ui/layout.h"
#include "core/ui/button_hints.h"   // kHintBandH: the foot the layout stops at

namespace mal {

class Framebuffer;
struct SpriteData;

// --- The field ---------------------------------------------------------------

// Straight under the header band. How many are left is countable in the FIELD, so nothing says it
// again.
constexpr int kDockSlotTop = kRowTop;
// Tighter than any other list (layout.h's kRowH): the bracket only reads if none of it is scrolled
// away.
constexpr int kDockLiveRowH = 12;
constexpr int kDockOutRowH = 6;

// One column per round, the FIRST nearest the names. Inboard of the margin, which is the row
// cursor's own lane.
constexpr int kDockTieColW = 5;
constexpr int kDockGutterW = kTourneyRounds * kDockTieColW;
constexpr int kDockTieX0 = kMargin + 2;
constexpr int kDockTextX = kDockTieX0 + kDockGutterW + 3;
constexpr int dockTieX(int round) {
    return kDockTieX0 + (kTourneyRounds - 1 - round) * kDockTieColW;
}

// `cursor` is the focused slot, which stands at full height even when it is out: it is a name being
// read.
inline int dockRowH(uint8_t alive, int slot, int cursor) {
    const bool alive_ = (alive & (1u << slot)) != 0;
    return (alive_ || slot == cursor) ? kDockLiveRowH : kDockOutRowH;
}

// kTourneySlots gives the foot of the whole field.
inline int dockRowY(uint8_t alive, int slot, int cursor) {
    int y = kDockSlotTop;
    for (int i = 0; i < slot; ++i) y += dockRowH(alive, i, cursor);
    return y;
}
inline int dockFieldBottom(uint8_t alive, int cursor) {
    return dockRowY(alive, kTourneySlots, cursor);
}

// Where its tie attaches: a live row centres on its TEXT, so an arm meets the middle of the name.
inline int dockRowMidY(uint8_t alive, int slot, int cursor) {
    const int h = dockRowH(alive, slot, cursor);
    return dockRowY(alive, slot, cursor) + (h == kDockOutRowH ? h / 2 : kFontH / 2);
}

// The midpoint of its two halves, down to a single slot's own row: a semi-final's arm lands between
// the two ties that feed it, wherever those have drifted to.
inline int dockBlockAnchorY(uint8_t alive, int start, int size, int cursor) {
    if (size <= 1) return dockRowMidY(alive, start, cursor);
    const int half = size / 2;
    return (dockBlockAnchorY(alive, start, half, cursor) +
            dockBlockAnchorY(alive, start + half, half, cursor)) / 2;
}

// --- The foot ----------------------------------------------------------------

// A fighter is drawn at the fight's own scale and SEATED: its feet on the plank and its drawing
// against the right margin. The copy beside it takes what width is left.
constexpr int kDockCellH = 64;   // the tallest cell a creature may ship at
// The plank they stand on, and the deck just behind their feet.
constexpr int kDockFeetY = 188;
constexpr int kDockDeckY = 184;
// What the field has to clear.
constexpr int kDockFighterY = kDockFeetY - kDockCellH;
// The two extra gestures (a hold, a chord), as a dim line ABOVE the hint band.
constexpr int kDockGestureY = 192;

// The copy beside the fighter: four lines from the top of its band, tighter than kLineH. What it
// does not reach down to is the only harbour this screen gets, about twenty rows.
constexpr int kDockCardLines = 4;
constexpr int kDockCardLineH = kFontH + 3;
constexpr int kDockCardTop = kDockFighterY;
constexpr int kDockCardBottom = kDockCardTop + (kDockCardLines - 1) * kDockCardLineH +
                                kFontH;
// The same block with NOBODY beside it: the verdicts, and a field too full to seat a fighter.
constexpr int kDockTextCardTop =
    kDockGestureY - 4 - kDockCardLines * kDockCardLineH;

static_assert(kDockTextCardTop + (kDockCardLines - 1) * kDockCardLineH + kFontH <=
                  kDockGestureY,
              "the fallback card must clear the gesture hint line");
static_assert(kDockGestureY + kFontH <= kActiveH - kHintBandH,
              "the gesture hint line must clear the hint band");
static_assert(kDockSlotTop + kTourneySlots * kDockLiveRowH + 6 <= kDockTextCardTop,
              "a field with nobody out yet must still clear the card it falls back to");
static_assert(kDockCardBottom < kDockDeckY,
              "the fighter's copy must clear the deck it is standing on");

// With the cursor on whichever row makes it TALLEST, so stepping the list never changes the card
// below.
int dockFieldBottomMax(uint8_t alive);

// Asked of the TALLEST cell, so who the bracket deals never decides the screen's shape. False falls
// back to the text card.
bool dockFaceoffFits(uint8_t alive);

// By its CONTENT band, so a creature padded to one side of its sheet still stands on its mark.
int dockSeatX(const SpriteData& s, Mirror mirror);
int dockSeatY(const SpriteData& s);

// The full width when there is no drawing.
int dockCardW(const SpriteData* s, Mirror mirror);

// --- The tree ------------------------------------------------------------------

// One bracket per live pairing per round. `round`'s are in `ink`, being settled now, and the rest
// in `ink-dim`. `playerSlot`'s road to the final is a pixel thicker: a shape, not a second use of
// the focus colour.
void drawDockTies(Framebuffer& fb, uint8_t alive, int cursor, int round,
                  int playerSlot);

// --- The two readers -----------------------------------------------------------

// SCOUT seats a portrait under the band; BRIEF has none. The page drawn and the page B steps past
// both read these.
constexpr int kDockSubY = 30;
constexpr int kDockBriefTop = 46;
// Seated by its foot, since a cell's height is the creature's business.
constexpr int kDockPortraitFootY = kDockSubY + kDockCellH;
constexpr int kDockScoutTop = kDockPortraitFootY + 12;

// --- The harbour --------------------------------------------------------------

// The Bayou (SceneId::PirateBayou), with its floor on the plank.
constexpr SceneGround kDockGround = sceneGround(kDockDeckY);
static_assert(kDockGround.horizonY > kDockCardBottom,
              "the waterline has to start below the copy that sits on the sky");

}  // namespace mal
