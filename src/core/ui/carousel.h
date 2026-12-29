// carousel.h (the 8-slot L1 carousel): the slot table and its drawing. A category is a data row.
// Cursor order is slot order, the top track 0..3 and the bottom 4..7, so it wraps mod 8.
#pragma once

#include "core/ui/ui_state.h"  // SubmenuId, HackerSlotId, UiMode

namespace mal {

class Framebuffer;
struct SpriteData;

struct CarouselSlot {
    const char* label;       // full word: CAP_SLOT_LABEL + Text-only slot text
    const SpriteData* icon;  // 28x28 native icon (ASSET_ICON_*)
    SubmenuId id;            // B destination (dispatch seam)
};

constexpr int kCarouselSlots = 8;

// The longest slot LABEL, on either face: what fits inside the focus box in one 56px column.
// Overrun it and the word draws through the box into its neighbour
// (test_carousel_labels_fit_their_box).
constexpr int kCarouselLabelMaxChars = 6;

const CarouselSlot* carouselSlots();

struct HackerCarouselSlot {
    const char* label;
    const SpriteData* icon;   // 28x28 native icon, or null (marker-only)
    bool accessible;          // false → inaccessible marker + inert B
    HackerSlotId id;          // B destination on the hacker face
};

const HackerCarouselSlot* hackerCarouselSlots();

// The per-slot marks, each a mask by slot index.
struct CarouselMarks {
    // Inert, and dimmed even when focused: what an egg has nothing to do with (Game::slotLocked).
    unsigned locked = 0;
    // Animated off `beat`, so a mode running in the background shows on the shelf: EXPL's globe
    // turns while auto-progress is armed.
    unsigned spin = 0;
    // Where a vital that has left its OK zone gets fixed (Game::careAttention): undimmed at rest,
    // with a "!" beside it.
    unsigned attention = 0;
    // Those in the Critical band, whose "!" is HOT and blinks.
    unsigned urgent = 0;
};
// `cursor` < 0 is at rest: every slot equal and no focus box. In IconsLabel the focused slot's word
// takes its icon's place.
void drawCarousel(Framebuffer& fb, int cursor, UiMode mode, int beat,
                  const CarouselMarks& marks = {});

// The same track with the hacker roster and the inaccessible marker over any slot outside
// `accessibleMask`, which is Game::hackerSlotAccessible's, as the dispatch is.
void drawHackerCarousel(Framebuffer& fb, int cursor, UiMode mode, unsigned accessibleMask);

} // namespace mal
