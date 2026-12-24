#include "core/ui/carousel.h"

#include "core/render/canvas.h"
#include "core/render/font.h"
#include "core/render/framebuffer.h"
#include "core/render/palette.h"
#include "core/render/sprite.h"
#include "core/ui/widgets.h"
#include "generated/assets.h"

namespace mal {

namespace {

constexpr int kIcon = 28;                       // ASSET_ICON_* are 28x28
constexpr int kIconInset = (kSlotW - kIcon) / 2; // 14: centre in the 56px column
constexpr int kIconTop = (kTrackH - kIcon) / 2;  // 6:  centre in the 40px track
constexpr int kBoxPad = 3;                       // UI_CURSOR_BOX padding round icon
constexpr int kLabelBoxPad = 2;                  // ...and round a WORD, which needs the
                                                  // 2px back to fit the column (see
                                                  // kCarouselLabelMaxChars in carousel.h)
constexpr int kBoxThick = 2;
constexpr uint8_t kDimAlpha = 140;               // ~50% wash over unfocused icons
// The needs-attention "!" (drawCarousel): 3px wide, 12px tall, its left edge this far
// in from the column's right edge. Inside the 14px gutter beside the icon and past
// the focus box's outer stroke (kIconInset - kBoxPad - kBoxThick = 9px of clearance).
constexpr int kAttnMarkW = 3;
constexpr int kAttnMarkH = 12;
constexpr int kAttnMarkInset = 7;

// Top track holds cursor 0..3, bottom track 4..7.
int slotCol(int cursor) { return cursor % kSlotCols; }
bool slotIsTop(int cursor) { return cursor < kSlotCols; }
int slotTrackTop(int cursor) { return slotIsTop(cursor) ? 0 : kLivingBottom; }
int slotIconX(int cursor) { return slotCol(cursor) * kSlotW + kIconInset; }
int slotIconY(int cursor) { return slotTrackTop(cursor) + kIconTop; }

// Centre text in slot `cursor`'s column at y.
void drawSlotText(Framebuffer& fb, int cursor, int y, const char* s, Rgb565 c) {
    drawText(fb, slotCol(cursor) * kSlotW + (kSlotW - textWidth(s)) / 2, y, s, c);
}

// Fade the icon at (x, y) toward the paper, `washes` times over: 0 leaves it lit, 1 is an
// unfocused slot, 2 one the player cannot use.
void washIcon(Framebuffer& fb, int x, int y, int washes) {
    const Rgb565 paper = palColor(Pal::PAPER);
    for (int pass = 0; pass < washes; ++pass)
        for (int yy = y; yy < y + kIcon; ++yy)
            for (int xx = x; xx < x + kIcon; ++xx) fb.blendPixel(xx, yy, paper, kDimAlpha);
}

// A slot rendered as its WORD instead of its icon, centred in the slot's column.
// Both faces draw it through here so the two rosters cannot drift apart on where a
// label sits, which is how one of them came to be measured against a box the other
// had already outgrown.
void drawSlotLabel(Framebuffer& fb, int cursor, const char* label, Rgb565 c) {
    drawSlotText(fb, cursor, slotTrackTop(cursor) + (kTrackH - kFontH) / 2, label, c);
}

// The focus box, and the one thing it must always do: FIT WHAT IT MARKS. Around an
// icon that is the icon's own 28px cell; around a WORD it is the word, because a box
// sized to the icon is narrower than any label past four characters and its side
// strokes land on top of the glyphs (kCarouselLabelMaxChars, carousel.h, is the budget
// that keeps a label inside the column at all).
void drawWordFocusBox(Framebuffer& fb, int cursor, const char* label, Rgb565 c) {
    const int bw = textWidth(label) + 2 * kLabelBoxPad + 2 * kBoxThick;
    const int bh = kFontH + 2 * kLabelBoxPad + 2 * kBoxThick;
    strokeRect(fb,
               {slotCol(cursor) * kSlotW + (kSlotW - bw) / 2,
                slotTrackTop(cursor) + (kTrackH - bh) / 2, bw, bh},
               kBoxThick, c);
}
void drawIconFocusBox(Framebuffer& fb, int cursor, Rgb565 c) {
    strokeRect(fb,
               {slotIconX(cursor) - kBoxPad, slotIconY(cursor) - kBoxPad, kIcon + 2 * kBoxPad,
                kIcon + 2 * kBoxPad},
               kBoxThick, c);
}

// Each focused slot marked in the shape channel, so the cursor survives grayscale.
void drawFocusBox(Framebuffer& fb, int cursor, const char* word, Rgb565 c) {
    if (word) drawWordFocusBox(fb, cursor, word, c);
    else drawIconFocusBox(fb, cursor, c);
}

// The two chrome bands (native res). The dimmed living area shows between them.
void drawTracks(Framebuffer& fb) {
    fb.fillRect(0, 0, kActiveW, kTrackH, palColor(Pal::TRACK));
    fb.fillRect(0, kLivingBottom, kActiveW, kTrackH, palColor(Pal::TRACK));
}

// The word slot `i` shows in place of its icon, or null for the icon. IconsLabel swaps the
// focused slot's own icon for its text label instead of floating a caption over the living
// area (which collided with whatever draws there: pet sprite, event overlays, …). TextOnly
// does this for every slot, not just the focused one.
const char* slotWord(UiMode mode, int i, int cursor, const char* label) {
    const bool asText =
        mode == UiMode::TextOnly || (mode == UiMode::IconsLabel && i == cursor);
    return asText ? label : nullptr;
}

// What one slot of the pet's shelf is saying about itself.
struct SlotMood {
    bool locked;    // inert (egg-phase grey)
    bool focused;   // a locked slot can't read active
    bool needed;    // the pet wants it visited
    bool urgent;
    bool spinning;
};
SlotMood slotMood(const CarouselMarks& marks, int i, int cursor) {
    const auto bit = [i](unsigned mask) { return ((mask >> i) & 1u) != 0; };
    const bool locked = bit(marks.locked);
    return {locked, i == cursor && !locked, bit(marks.attention) && !locked, bit(marks.urgent),
            bit(marks.spin)};
}

// A spinning slot cycles its own frames off the shared beat; every other slot rests on frame
// 0. Sprite frames are the whole animation state, so a slot that hasn't been given more than
// one just ignores its bit.
void drawShelfIcon(Framebuffer& fb, int i, const SpriteData& s, const SlotMood& m, int beat) {
    drawSprite(fb, s, m.spinning && s.frames > 1 ? beat % s.frames : 0, slotIconX(i),
               slotIconY(i));
    // Wash the icon toward paper: unfocused = one pass (~50%); a locked slot gets two passes
    // so it reads distinctly greyed-out (disabled) even at rest, when the whole shelf is
    // already receded.
    washIcon(fb, slotIconX(i), slotIconY(i), m.locked ? 2 : (m.focused || m.needed) ? 0 : 1);
}

// Terse word in place of the icon: focused ACCENT, a slot the pet needs full INK (the
// text-mode twin of skipping the wash), the rest (and any locked slot) dimmed.
Pal shelfWordInk(const SlotMood& m) {
    return m.focused ? Pal::ACCENT : m.needed ? Pal::INK : Pal::INK_DIM;
}

// The needs-attention mark: an exclamation drawn as two blocks in the column's right gutter,
// clear of the icon and of the focus box around it (and of a label up to five characters,
// which every care slot's is). An urgent one blinks, so the slot asking loudest is the one
// that moves.
void drawAttentionMark(Framebuffer& fb, int i, const SlotMood& m, int beat) {
    if (!m.needed || (m.urgent && (beat & 1))) return;
    const Rgb565 c = palColor(m.urgent ? Pal::HOT : Pal::WARN);
    const int x = slotCol(i) * kSlotW + kSlotW - kAttnMarkInset;
    const int y = slotTrackTop(i) + (kTrackH - kAttnMarkH) / 2;
    fb.fillRect(x, y, kAttnMarkW, kAttnMarkH - kAttnMarkW - 2, c);
    fb.fillRect(x, y + kAttnMarkH - kAttnMarkW, kAttnMarkW, kAttnMarkW, c);
}

// The Hacker face's icon. An inaccessible slot's washes toward paper (like a locked pet slot)
// so it reads dim, with the inaccessible marker composited centred over it, or drawn alone for
// an undesigned slot with no base icon. Dual-coded: a distinct glyph, not just a dim, so the
// lock survives the grayscale test.
void drawConsoleIcon(Framebuffer& fb, int i, const SpriteData* icon, const SlotMood& m) {
    const int ix = slotIconX(i), iy = slotIconY(i);
    if (icon) {
        drawSprite(fb, *icon, 0, ix, iy);
        washIcon(fb, ix, iy, m.locked ? 2 : m.focused ? 0 : 1);
    }
    if (!m.locked) return;
    const SpriteData& mk = ASSET_ICON_SLOT_INACCESSIBLE;
    drawSprite(fb, mk, 0, ix + (kIcon - mk.frameW) / 2, iy + (kIcon - mk.h) / 2);
}

} // namespace

const CarouselSlot* carouselSlots() {
    // Cursor order == slot assignment 1..8.
    static const CarouselSlot kSlots[kCarouselSlots] = {
        {"STAT",  &ASSET_ICON_STAT, SubmenuId::Stat},
        {"ITEMS", &ASSET_ICON_ITEMS, SubmenuId::Items},
        {"GAMES", &ASSET_ICON_GAMES, SubmenuId::Games},
        {"EXPL",  &ASSET_ICON_EXPL, SubmenuId::Expl},
        {"MAINT", &ASSET_ICON_MAINT, SubmenuId::Maint},
        {"MODS",  &ASSET_ICON_MODS, SubmenuId::Mods},
        {"ARCH",  &ASSET_ICON_ARCH, SubmenuId::Arch},
        {"CFG",   &ASSET_ICON_CFG, SubmenuId::Cfg},
    };
    return kSlots;
}

const HackerCarouselSlot* hackerCarouselSlots() {
    // roster. PROFILE leads (slot 0) so it maps to the pet face's STAT slot at
    // the same position; CREW/SHOP/VAULT/MERGE follow. SCAN has no icon drawn yet
    // and renders its marker/label alone: a null icon is a legal slot, not a
    // broken one. PROFILE, CREW (enlist + home network), SHOP, and VAULT
    // (sealed-cache decrypt, off pet ITEMS), PEERS (met operators) and LINK (1v1
    // duels) are statically live; SCAN is statically
    // inaccessible (marker + inert B); MERGE (item-combining) starts statically
    // inaccessible too, but Game::hackerSlotAccessible flips it live in the
    // accessible mask once bought in SHOP, so the face reads as a real, partly-locked console
    // rather than an empty grid, and a purchase visibly unlocks a slot instead of a
    // new one appearing from nowhere.
    static const HackerCarouselSlot kSlots[kCarouselSlots] = {
        {"RANK",    &ASSET_ICON_PROFILE, true,  HackerSlotId::Profile},
        {"CREW",    &ASSET_ICON_CREW,    true,  HackerSlotId::Crew},
        {"SHOP",    &ASSET_ICON_SHOP,    true,  HackerSlotId::Shop},
        {"VAULT",   &ASSET_ICON_VAULT,   true,  HackerSlotId::Vault},
        {"MRG",     &ASSET_ICON_MRG,     false, HackerSlotId::Merge},
        {"SCAN",    nullptr,             false, HackerSlotId::Scan},
        {"LINK",    &ASSET_ICON_LINK,    true,  HackerSlotId::Link},
        {"PEERS",   &ASSET_ICON_PEERS,   true,  HackerSlotId::Peers},
    };
    return kSlots;
}

void drawHackerCarousel(Framebuffer& fb, int cursor, UiMode mode, unsigned accessibleMask) {
    const HackerCarouselSlot* slots = hackerCarouselSlots();
    CarouselMarks marks;
    marks.locked = static_cast<decltype(marks.locked)>(~accessibleMask);

    drawTracks(fb);
    for (int i = 0; i < kCarouselSlots; ++i) {
        const SlotMood m = slotMood(marks, i, cursor);
        const char* word = slotWord(mode, i, cursor, slots[i].label);
        if (word) drawSlotLabel(fb, i, word, palColor(shelfWordInk(m)));
        else drawConsoleIcon(fb, i, slots[i].icon, m);
        if (i == cursor)
            drawFocusBox(fb, i, word, palColor(m.locked ? Pal::INK_DIM : Pal::ACCENT));
    }
}

void drawCarousel(Framebuffer& fb, int cursor, UiMode mode, int beat,
                  const CarouselMarks& marks) {
    const CarouselSlot* slots = carouselSlots();

    drawTracks(fb);
    // The carousel recedes so the pet holds attention: every slot is dimmed *unless* it's the
    // focused one, or one the pet needs visited. cursor < 0 (resting) focuses nothing, so a
    // shelf with nothing to fix reads quiet.
    for (int i = 0; i < kCarouselSlots; ++i) {
        const SlotMood m = slotMood(marks, i, cursor);
        const char* word = slotWord(mode, i, cursor, slots[i].label);
        if (word) drawSlotLabel(fb, i, word, palColor(shelfWordInk(m)));
        else drawShelfIcon(fb, i, *slots[i].icon, m, beat);
        drawAttentionMark(fb, i, m, beat);
        // A cursor parked on a locked slot still draws a box so the cursor is visible, but
        // muted (INK_DIM, not ACCENT) so the slot reads unavailable.
        if (i == cursor)
            drawFocusBox(fb, i, word, palColor(m.locked ? Pal::INK_DIM : Pal::ACCENT));
    }
}

void drawPlaceholderSubmenu(Framebuffer& fb, const char* title) {
    drawHeaderBand(fb, title);
    // Centered status tag: this category's submenu isn't built yet.
    drawTextCentered(fb, kActiveH / 2 - 7, "SOON", palColor(Pal::INK_DIM), 2);
}

} // namespace mal
