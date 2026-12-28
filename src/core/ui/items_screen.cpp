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
#include "core/ui/button_hints.h"
#include "core/ui/widgets.h"

namespace mal {

namespace {

// Rarity as four cells, one lit per tier, so it is counted before it is coloured (core/ui/theme.h).
constexpr int kPipW = 3, kPipGap = 2, kPipCells = 4;
constexpr int kPipStripW = kPipCells * (kPipW + kPipGap) - kPipGap;

// The once-per-life pip: solid while this pet can take the grant, hollow once it has.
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

// The detail page: the readout and prose in a panel, then a footer of HAVE and the gate line, which
// follows the prose wherever it stopped. The two are spaced closer to each other than to anything
// else (as drawModDetail's gate rows are), or they read as stray rows of the block.
constexpr int kDetailPanelTop = 56;
constexpr int kDetailPanelBottom = 154;
constexpr int kDetailFooterPitch = kFontH + 4;
constexpr int kDetailFooterGap = 14;
constexpr int kDetailHaveMaxY = kDetailPanelBottom + kDetailFooterGap;
static_assert(kDetailHaveMaxY + 2 * kDetailFooterPitch + kFontH <= kActiveH - kHintBandH,
              "the lowest footer line must end above the hint band");

// With an n/total counter once the list is long enough to scroll.
void listHeader(Framebuffer& fb, const char* title, int sel, int total) {
    char nt[12] = "";
    if (total > kVisibleRows) std::snprintf(nt, sizeof(nt), "%d/%d", sel, total);
    drawHeaderBand(fb, title, nt);
}

}  // namespace

void drawItemTypePicker(Framebuffer& fb, int cursor) {
    drawHeaderBand(fb, "ITEMS - PICK TYPE");

    // The picker never scrolls, so this is as tall as its tiles can be.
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
    int total = 0, sel = 0;
    for (int i = 0; i < static_cast<int>(rows.size()); ++i) {
        if (isHeading(rows[i].kind)) continue;
        ++total;
        if (i == v.cursor) sel = total;
    }
    const char* base = v.lockout ? "ITEMS LOCKOUT" : "ITEMS";
    if (filterHintVisible) {
        char title[32];
        std::snprintf(title, sizeof(title), "%s - %s", base, itemFilterLabel(v.filter));
        listHeader(fb, title, sel, total);
    } else {
        listHeader(fb, base, sel, total);
    }

    // The hold takes A NEXT's place (VISUAL_LANGUAGE §4.2). A Lockout never came by the picker, so
    // C is BACK there.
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
    if (r.icon)
        drawSpriteTinted(fb, *r.icon, 0, 16, y + (kRowH - kRowIcon) / 2,
                         rarityColor(r.def->rarity));
    char qty[8];
    std::snprintf(qty, sizeof(qty), "x%d", r.qty);
    const int pipsX = drawTextRight(fb, textY, qty, palColor(Pal::INK)) - 8 - kPipStripW;
    drawRarityPips(fb, pipsX, textY, r.def->rarity);
    // The pip and the palate tag take their columns out of the NAME, so the right end lines up.
    const LifetimeMark mark =
        v.gates ? lifetimeMark(*r.def, *v.gates) : LifetimeMark::None;
    int nameEnd = pipsX - 8;
    if (mark != LifetimeMark::None) {
        nameEnd -= kLifeMarkW + 6;
        drawLifetimeMark(fb, nameEnd + 6, textY, mark);
    }
    if (const char* tag = v.palate ? rowTasteTag(tasteMark(*r.def, *v.palate)) : nullptr) {
        nameEnd -= textWidth(tag) + 6;
        drawText(fb, nameEnd + 6, textY, tag, palColor(Pal::ACCENT));
    }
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

    if (icon) drawSpriteTinted(fb, *icon, 0, kMargin, 30, rarityColor(def.rarity));
    const int nameX = icon ? kMargin + kRowIcon + 6 : kMargin;
    drawLabelValue(fb, nameX, 36, {def.displayName, palColor(Pal::INK)},
                   {rarityName(def.rarity), rarityColor(def.rarity)}, v.beat,
                   Overflow::Scroll);

    const SpecRows spec = specRows(def);
    const EffectText prose = effectText(def);   // must outlive the draw
    SpecSheet sheet;
    sheet.rows = spec.rows;
    sheet.rowCount = spec.count;
    sheet.prose = prose.c_str();
    const int panelEnd = drawSpecSheet(fb, kMargin, kDetailPanelTop,
                                       kActiveW - 2 * kMargin, kDetailPanelBottom,
                                       sheet);

    const int haveY = std::min(kDetailHaveMaxY, panelEnd + kDetailFooterGap);
    // The once-per-life note has a line between the two, on the rows that carry a grant.
    const int lifeY = haveY + kDetailFooterPitch;
    const int gateY =
        (lifetime == LifetimeMark::None ? haveY : lifeY) + kDetailFooterPitch;

    char have[16];
    std::snprintf(have, sizeof(have), "HAVE x%d", v.qty);
    drawText(fb, kMargin, haveY, have, palColor(Pal::INK_DIM));
    if (const char* taste = detailTasteText(v.taste))
        drawTextRight(fb, haveY, taste,
                      palColor(v.taste == TasteMark::Tasted ? Pal::INK_DIM : Pal::ACCENT));

    // Both states are said, since a blank would read as "not spent".
    if (lifetime != LifetimeMark::None) {
        const bool spent = lifetime == LifetimeMark::Spent;
        drawLifetimeMark(fb, kMargin, lifeY, lifetime);
        drawText(fb, kMargin + kLifeMarkW + 6, lifeY,
                 spent ? "THIS PET: ALREADY SPENT" : "THIS PET: NOT YET SPENT",
                 palColor(spent ? Pal::INK_DIM : Pal::ACCENT));
    }

    // The band names the verb on B; with none to offer, the page says why.
    if (!v.gate) {
        const char* verb = def.use == ItemDef::Use::DecryptEgg   ? "DECRYPT"
                         : def.use == ItemDef::Use::Rollback     ? "ROLLBACK"
                         : def.use == ItemDef::Use::Repartition  ? "MOVE POINT"
                         : def.type == ItemDef::Type::Food       ? "FEED"
                                                                 : "USE";
        char hint[32];
        std::snprintf(hint, sizeof(hint), "B %s  C BACK", verb);
        drawHintBand(fb, hint);
    } else {
        drawText(fb, kMargin, gateY, v.gate, palColor(Pal::INK_DIM));
        drawHintBand(fb, "C BACK");
    }
}

}  // namespace mal
