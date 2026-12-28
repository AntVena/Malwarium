#include "core/ui/cache_yield_screen.h"

#include <cstdio>

#include "core/render/canvas.h"
#include "core/render/font.h"
#include "core/render/framebuffer.h"
#include "core/render/palette.h"
#include "core/render/sprite.h"
#include "core/ui/layout.h"
#include "core/ui/theme.h"
#include "core/ui/button_hints.h"
#include "core/ui/widgets.h"

namespace mal {

void drawCacheYield(Framebuffer& fb, const ItemDef& cache, int bits, const YieldItem* items,
                    int count) {
    drawHeaderBand(fb, "CACHE DECODED", rarityName(cache.rarity),
                   rarityColor(cache.rarity));

    drawText(fb, kMargin, 30, cache.displayName, palColor(Pal::INK_DIM));

    // Every open pays Bits, so their line is always there.
    drawText(fb, kMargin, 52, "YIELD", palColor(Pal::INK_DIM));
    int y = 70;
    char bitsStr[20];
    std::snprintf(bitsStr, sizeof(bitsStr), "+%d BITS", bits);
    drawText(fb, kMargin + 4, y, bitsStr, palColor(Pal::ACCENT));
    y += 22;

    if (count <= 0) drawText(fb, kMargin + 4, y, "- NO ITEMS -", palColor(Pal::INK_DIM));
    for (int i = 0; i < count; ++i, y += 24) {
        const ItemDef& def = *items[i].def;
        const SpriteData* icon = items[i].icon;
        if (icon) drawSprite(fb, *icon, 0, kMargin + 4, y - 6);
        const int nx = icon ? kMargin + 4 + kRowIcon + 6 : kMargin + 4;
        // A reveal has no focused row, so a name too long for its room is clipped, not scrolled.
        drawLabelValue(fb, nx, y, {def.displayName, palColor(Pal::INK)},
                       {rarityName(def.rarity), rarityColor(def.rarity)}, /*beat=*/0,
                       Overflow::Clip);
    }

    drawHackerHint(fb, nullptr, "B CONTINUE");
}

namespace {

constexpr int kBulkVisibleRows = 6;
constexpr int kBulkTop = 50;
constexpr int kBulkRowH = 22;

// The bar, with the icon and the line of text each centred down it.
void drawTallyRow(Framebuffer& fb, const BulkYieldRow& r, int slot, RowFocus focus, int beat) {
    const int barY = kBulkTop - 2 + slot * kBulkRowH;
    const int barH = kBulkRowH - 2;
    const int y = barY + (barH - kFontH) / 2;
    if (focus == RowFocus::Focused) drawFocusPlate(fb, barY, barH, y);
    if (r.icon) drawSprite(fb, *r.icon, 0, 20, barY + (barH - kRowIcon) / 2);
    char count[8];
    std::snprintf(count, sizeof(count), "x%d", r.count);
    drawLabelValue(fb, 46, y, {r.def->displayName, palColor(Pal::INK)},
                   {count, palColor(Pal::INK)}, beat, scrollWhen(focus));
}

}  // namespace

void drawBulkYield(Framebuffer& fb, const ItemDef& cache, const BulkYieldView& v) {
    char hdr[36];
    std::snprintf(hdr, sizeof(hdr), "OPENED %d %s", v.cachesOpened,
                  rarityName(cache.rarity));
    drawHeaderBand(fb, hdr, "CACHES", rarityColor(cache.rarity));

    char bitsStr[20];
    std::snprintf(bitsStr, sizeof(bitsStr), "+%d BITS", v.bits);
    drawText(fb, kMargin, 30, bitsStr, palColor(Pal::ACCENT));

    if (v.count <= 0) drawText(fb, kMargin, kBulkTop, "- NO ITEMS -", palColor(Pal::INK_DIM));
    const int scrollTop = listScrollTop(v.cursor, v.count, kBulkVisibleRows);
    for (int i = scrollTop; i < v.count && i < scrollTop + kBulkVisibleRows; ++i)
        drawTallyRow(fb, v.rows[i], i - scrollTop, rowFocus(i, v.cursor), v.beat);
    drawScrollbar(fb, kBulkTop, kBulkVisibleRows * kBulkRowH, v.count, scrollTop, kBulkVisibleRows);

    drawHackerHint(fb, v.count > 1 ? "A NEXT  C BACK" : "C BACK", "B CONTINUE");
}

}  // namespace mal
