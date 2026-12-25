#include "core/ui/items_screen.h"

#include <algorithm>
#include <cstdio>

#include "core/content/effect_text.h"
#include "core/render/canvas.h"
#include "core/render/font.h"
#include "core/render/framebuffer.h"
#include "core/render/palette.h"
#include "core/render/sprite.h"
#include "core/ui/layout.h"
#include "core/ui/spec_sheet.h"
#include "core/ui/theme.h"
#include "core/ui/widgets.h"

namespace mal {

namespace {

// Rarity ladder: four cells, one lit per tier up to the item's own (Common 1 .. Epic
// 4). Lit cells are full-height blocks in the rarity's colour, unlit ones a baseline
// tick, so the tier is COUNTABLE before it is coloured, which is what lets the row
// icon take the tint at all (the rule in core/ui/theme.h).
constexpr int kPipW = 3, kPipGap = 2, kPipCells = 4;
constexpr int kPipStripW = kPipCells * (kPipW + kPipGap) - kPipGap;

// The once-per-life pip: a filled block for a grant this pet can still take, a hollow
// one for a grant already spent. SOLID vs OUTLINE is the channel: the colour is emphasis
// on top of it, exactly as the rarity ladder beside it works, so the row survives a
// grayscale screenshot. kPipW-square, so the two marks share a column width.
constexpr int kLifeMarkW = kPipW + 2;

void drawLifetimeMark(Framebuffer& fb, int x, int y, LifetimeMark m) {
    if (m == LifetimeMark::None) return;
    const int w = kLifeMarkW, h = kLifeMarkW;
    const int top = y + (kFontH - h) / 2;
    if (m == LifetimeMark::Unspent) {
        fb.fillRect(x, top, w, h, palColor(Pal::ACCENT));
        return;
    }
    strokeRect(fb, {x, top, w, h}, 1, palColor(Pal::INK_DIM));
}

void drawRarityPips(Framebuffer& fb, int x, int y, ItemDef::Rarity r) {
    const int lit = static_cast<int>(r) + 1;
    for (int i = 0; i < kPipCells; ++i) {
        const int cx = x + i * (kPipW + kPipGap);
        if (i < lit)
            fb.fillRect(cx, y, kPipW, kFontH, rarityColor(r));
        else
            fb.fillRect(cx, y + kFontH - 1, kPipW, 1, palColor(Pal::INK_DIM));
    }
}

// Detail-page description block: the readout starts at kDetailPanelTop and the prose
// flows under it, down to kDetailPanelBottom. The HAVE row and the action line sit
// below that. kDetailPanelBottom is as low as it goes: a full panel with the
// once-per-life note puts the action line at y 200, which ends one pixel above the hint
// band, and the panel still holds seven prose lines.
//
// HAVE and the action line are a PAIR and are spaced to say so: their pitch is tighter
// than the prose pitch above them (kFontH + 4 against kLineH), while the gap ABOVE them
// is wider than either. That is the whole grouping channel on this page: neither footer
// line reads as a stray row of the block. It is the same footer pitch drawModDetail
// stacks its gate rows on, so the two pages agree.
//
// The gap is MEASURED: drawSpecSheet reports where it stopped, and the pair follows that
// by kDetailFooterGap, clamped at the reserve that bounds the readout and prose. So the
// action line's y varies by item, as drawModDetail's does for its ONE-SHOT caveat, and a
// short description does not leave the pair stranded at the bottom of an empty page.
constexpr int kDetailPanelTop = 56;
constexpr int kDetailPanelBottom = 154;
constexpr int kDetailFooterPitch = kFontH + 4;
constexpr int kDetailFooterGap = 14;
constexpr int kDetailHaveMaxY = kDetailPanelBottom + kDetailFooterGap;
static_assert(kDetailHaveMaxY + 2 * kDetailFooterPitch + kFontH <= kActiveH - kHintBandH,
              "the lowest footer line must end above the hint band");

// The band with ITEMS' own right label: the n/total position counter, shown only
// once the list is long enough to scroll out from under the cursor.
void listHeader(Framebuffer& fb, const char* title, int sel, int total) {
    char nt[12];
    nt[0] = '\0';
    if (total > kVisibleRows) std::snprintf(nt, sizeof(nt), "%d/%d", sel, total);
    drawHeaderBand(fb, title, nt);
}

}  // namespace

void drawItemTypePicker(Framebuffer& fb, int cursor) {
    drawHeaderBand(fb, "ITEMS - PICK TYPE");

    // Pitch is set by the tile COUNT against the footer, not chosen for looks: the
    // picker never scrolls (kItemPickerTiles is a fixed set), so every tile
    // has to fit between kRowTop and the footer rule. 26 + 6*30 = 206 clears the rule at
    // kActiveH-16.
    constexpr int kPickRowH = 30;
    for (int i = 0; i < kItemPickerTileCount; ++i) {
        const int y = kRowTop + i * kPickRowH;
        if (i == cursor) drawRowSelection(fb, y, kPickRowH);
        drawText(fb, 24, y + (kPickRowH - kFontH) / 2,
                 itemFilterLabel(kItemPickerTiles[i]), palColor(Pal::INK));
    }

    drawHintBand(fb, "A NEXT  B OPEN  C BACK");
}

namespace {

// The header with its position and filter chip, and the hint band with whatever gestures the
// owned filter upgrades add to it.
void drawItemsChrome(Framebuffer& fb, const std::vector<InvRow>& rows, const ItemsListView& v) {
    const bool filterHintVisible = v.tabsOwned || v.pickerOwned;
    // Position indicator counts selectable rows.
    int total = 0, sel = 0;
    for (int i = 0; i < static_cast<int>(rows.size()); ++i) {
        if (isHeading(rows[i].kind)) continue;
        ++total;
        if (i == v.cursor) sel = total;
    }
    // With either filter upgrade owned the header carries the active-tab chip
    // (ALL/FOOD/BUFFS/QUEST/KEYS/TOOLS), so the narrowing is never invisible.
    const char* base = v.lockout ? "ITEMS LOCKOUT" : "ITEMS";
    if (filterHintVisible) {
        char title[32];
        std::snprintf(title, sizeof(title), "%s - %s", base, itemFilterLabel(v.filter));
        listHeader(fb, title, sel, total);
    } else {
        listHeader(fb, base, sel, total);
    }

    // An owned upgrade's gesture joins the list's own (exception rule, VISUAL_LANGUAGE §4.2).
    // HOLD FILTER beside B OPEN takes the room of A NEXT, the word its owner knows best. The
    // Lockout context never routes through the picker, so C is always BACK there.
    const bool toTypes = v.pickerOwned && !v.lockout;
    if (rows.empty()) {
        if (v.tabsOwned)
            drawHintBand(fb, toTypes ? "HOLD B FILTER  C TYPES" : "HOLD B FILTER  C BACK");
        else
            drawHintBand(fb, toTypes ? "C TYPES" : "C BACK");
    } else if (v.tabsOwned) {
        drawHintBand(fb, toTypes ? "B OPEN  HOLD FILTER  C TYPES" : "B OPEN  HOLD FILTER  C BACK");
    } else {
        drawHintBand(fb, toTypes ? "A NEXT  B OPEN  C TYPES" : "A NEXT  B OPEN  C BACK");
    }
}

const char* rowTasteTag(TasteMark m) {
    switch (m) {
        case TasteMark::Untasted: return "?";
        case TasteMark::Favourite: return "FAV";
        default: return nullptr;
    }
}

// The detail page's HAVE-line word: every food state spelled, since that page is where a
// player asks before feeding.
const char* detailTasteText(TasteMark m) {
    switch (m) {
        case TasteMark::Untasted: return "NEVER FED";
        case TasteMark::Tasted: return "TASTED";
        case TasteMark::Favourite: return "FAVOURITE";
        default: return nullptr;
    }
}

void drawItemRow(Framebuffer& fb, const InvRow& r, int y, RowFocus focus,
                 const ItemsListView& v) {
    const int textY = y + (kRowH - kFontH) / 2;
    // Icon takes the rarity colour, exactly as the detail page does; the ladder
    // opposite it is the same fact without colour, so the row survives grayscale.
    if (r.icon)
        drawSpriteTinted(fb, *r.icon, 0, 16, y + (kRowH - kRowIcon) / 2,
                         rarityColor(r.def->rarity));
    char qty[8];
    std::snprintf(qty, sizeof(qty), "x%d", r.qty);
    const int pipsX = drawTextRight(fb, textY, qty, palColor(Pal::INK)) - 8 - kPipStripW;
    drawRarityPips(fb, pipsX, textY, r.def->rarity);
    // The once-per-life pip, left of the ladder and only on the handful of rows that
    // carry a grant at all. It takes its column out of the NAME rather than moving
    // the ladder or the count, so the right end of every row still lines up.
    const LifetimeMark mark =
        v.gates ? lifetimeMark(*r.def, *v.gates) : LifetimeMark::None;
    int nameEnd = pipsX - 8;
    if (mark != LifetimeMark::None) {
        nameEnd -= kLifeMarkW + 6;
        drawLifetimeMark(fb, nameEnd + 6, textY, mark);
    }
    // The palate tag takes its column out of the name the same way. A tasted dish has
    // none: the tag marks the two rows worth acting on (an untried dish, which is
    // where an unfound favourite hides, and the favourite itself).
    if (const char* tag = v.palate ? rowTasteTag(tasteMark(*r.def, *v.palate)) : nullptr) {
        nameEnd -= textWidth(tag) + 6;
        drawText(fb, nameEnd + 6, textY, tag, palColor(Pal::ACCENT));
    }
    // The ladder and the count own the right end of the row, so the name yields:
    // it scrolls within what is left rather than drawing through them (widgets.h).
    // Only the focused row travels: a list of names all sliding at once is
    // unreadable, and the cursor already says which one the player is asking about.
    drawTextMarquee(fb, {40, textY, std::max(0, nameEnd - 40)}, {r.label, palColor(Pal::INK)},
                    v.beat, scrollWhen(focus));
}

}  // namespace

void drawItemsList(Framebuffer& fb, const std::vector<InvRow>& rows, const ItemsListView& v) {
    fb.clear(palColor(Pal::PAPER));
    drawItemsChrome(fb, rows, v);

    if (rows.empty()) {
        // Only a narrowed list can be empty: ALL holds a meal or the notice about having none.
        drawTextCentered(fb, kActiveH / 2, "- NO MATCHING ITEMS -", palColor(Pal::INK_DIM));
        return;
    }

    const int n = static_cast<int>(rows.size());
    const int scrollTop = listScrollTop(v.cursor, n, kVisibleRows);

    for (int slot = 0; slot < kVisibleRows && scrollTop + slot < n; ++slot) {
        const int i = scrollTop + slot;
        const InvRow& r = rows[i];
        const int y = kRowTop + slot * kRowH;
        if (isHeading(r.kind)) {
            drawText(fb, kMargin, y + 8, r.label,
                     r.kind == RowKind::Notice ? palColor(Pal::INK) : palColor(Pal::INK_DIM));
            drawHeadingRule(fb, y + 8);
            continue;
        }
        if (i == v.cursor) drawRowSelection(fb, y, kRowH);
        drawItemRow(fb, r, y, rowFocus(i, v.cursor), v);
    }

    drawScrollbar(fb, kRowTop, kVisibleRows * kRowH, n, scrollTop, kVisibleRows);
}

int itemDetailPanelLines() {
    return (kDetailPanelBottom - kDetailPanelTop) / kLineH;
}

void drawItemDetail(Framebuffer& fb, const ItemDef& def, const ItemDetailView& v) {
    const SpriteData* icon = v.icon;
    const LifetimeMark lifetime = v.lifetime;
    drawHeaderBand(fb, "ITEMS");

    // Icon + name + rarity tag. The icon takes the rarity's colour, which is pure
    // decoration on top of the word printed opposite it: see core/ui/theme.h.
    if (icon) drawSpriteTinted(fb, *icon, 0, kMargin, 30, rarityColor(def.rarity));
    const int nameX = icon ? kMargin + kRowIcon + 6 : kMargin;
    // Rarity tag (the font has no brackets: colour + word carry it). It owns the
    // right end; the name yields and scrolls, since the tier is the shorter fact.
    drawLabelValue(fb, nameX, 36, {def.displayName, palColor(Pal::INK)},
                   {rarityName(def.rarity), rarityColor(def.rarity)}, v.beat,
                   Overflow::Scroll);

    // The readout as an aligned grid, then the prose under it (spec_sheet.h): the grid
    // reports every magnitude the row hands the engine whether or not the prose
    // mentions it, and gets reserved room so a long description can't displace it.
    const SpecRows spec = specRows(def);
    const EffectText prose = effectText(def);   // must outlive the draw
    SpecSheet sheet;
    sheet.rows = spec.rows;
    sheet.rowCount = spec.count;
    sheet.prose = prose.c_str();
    const int panelEnd = drawSpecSheet(fb, kMargin, kDetailPanelTop,
                                       kActiveW - 2 * kMargin, kDetailPanelBottom,
                                       sheet).endY;

    // The footer pair, flowed under what the panel actually drew (see the note on
    // kDetailFooterGap). The clamp holds a full panel inside its reserve.
    const int haveY = std::min(kDetailHaveMaxY, panelEnd + kDetailFooterGap);
    // The once-per-life note takes a line of its own between the two, and only on a row
    // that has one: every other item's footer is the bare pair.
    const int lifeY = haveY + kDetailFooterPitch;
    const int actionY =
        (lifetime == LifetimeMark::None ? haveY : lifeY) + kDetailFooterPitch;

    // Quantity.
    char have[16];
    std::snprintf(have, sizeof(have), "HAVE x%d", v.qty);
    drawText(fb, kMargin, haveY, have, palColor(Pal::INK_DIM));
    if (const char* taste = detailTasteText(v.taste))
        drawTextRight(fb, haveY, taste,
                      palColor(v.taste == TasteMark::Tasted ? Pal::INK_DIM : Pal::ACCENT));

    // Whether the pet currently in the rig has already taken this row's grant. Both
    // states are spelled out. A blank line where "already spent" belongs would read as
    // "not spent" to anyone who has not memorised which rows carry a grant, and the
    // scope is named, because a new egg gets every one of them back.
    if (lifetime != LifetimeMark::None) {
        const bool spent = lifetime == LifetimeMark::Spent;
        drawLifetimeMark(fb, kMargin, lifeY, lifetime);
        drawText(fb, kMargin + kLifeMarkW + 6, lifeY,
                 spent ? "THIS PET: ALREADY SPENT" : "THIS PET: NOT YET SPENT",
                 palColor(spent ? Pal::INK_DIM : Pal::ACCENT));
    }

    // Action / gate line, and the band naming the same verb on B.
    if (!v.gate) {
        drawRowCursor(fb, kMargin, actionY, palColor(Pal::ACCENT));
        // A re-roll reads ROLLBACK and a point move reads MOVE POINT; the egg
        // accelerator reads DECRYPT; food reads FEED, the word for what caring for a
        // pet asks of you; everything else USE. (Sealed caches decrypt from the Hacker
        // VAULT, so no OPEN verb appears here.)
        const char* verb = def.use == ItemDef::Use::DecryptEgg   ? "DECRYPT"
                         : def.use == ItemDef::Use::Rollback     ? "ROLLBACK"
                         : def.use == ItemDef::Use::Repartition  ? "MOVE POINT"
                         : def.type == ItemDef::Type::Food       ? "FEED"
                                                                 : "USE";
        drawText(fb, kMargin + 10, actionY, verb, palColor(Pal::ACCENT));
        char hint[32];
        std::snprintf(hint, sizeof(hint), "B %s  C BACK", verb);
        drawHintBand(fb, hint);
    } else {
        drawText(fb, kMargin, actionY, v.gate, palColor(Pal::INK_DIM));
        drawHintBand(fb, "C BACK");
    }
}

}  // namespace mal
