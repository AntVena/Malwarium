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
    // Header: the decoded container + its rarity word (colour is emphasis only).
    drawHeaderBand(fb, "CACHE DECODED", rarityName(cache.rarity),
                   rarityColor(cache.rarity));

    // Which container it was.
    drawText(fb, kMargin, 30, cache.displayName, palColor(Pal::INK_DIM));

    // "YIELD:" then the Bits line + one row per item (icon + name). Bits always
    // appear (every open pays Bits); items are 0–2.
    drawText(fb, kMargin, 52, "YIELD", palColor(Pal::INK_DIM));
    int y = 70;
    char bitsStr[20];
    std::snprintf(bitsStr, sizeof(bitsStr), "+%d BITS", bits);
    drawText(fb, kMargin + 4, y, bitsStr, palColor(Pal::ACCENT));
    y += 22;

    if (count <= 0) {
        drawText(fb, kMargin + 4, y, "- NO ITEMS -", palColor(Pal::INK_DIM));
    } else {
        for (int i = 0; i < count; ++i) {
            const ItemDef* def = items[i].def;
            const SpriteData* icon = items[i].icon;
            if (icon) drawSprite(fb, *icon, 0, kMargin + 4, y - 6);
            const int nx = icon ? kMargin + 4 + kRowIcon + 6 : kMargin + 4;
            // The rarity word owns the right end and the name yields to it. Nothing on
            // this page is focused (it is a reveal, not a list), so no row scrolls;
            // a name too long for the room is clipped rather than drawn through the
            // word that says what came out.
            drawLabelValue(fb, nx, y, {def ? def->displayName : "?", palColor(Pal::INK)},
                           {def ? rarityName(def->rarity) : nullptr,
                            def ? rarityColor(def->rarity) : palColor(Pal::INK_DIM)},
                           /*beat=*/0, Overflow::Clip);
            y += 24;
        }
    }

    drawHackerHint(fb, nullptr, "B CONTINUE");   // a VAULT reveal: the Hacker face's line
}

void drawBulkYield(Framebuffer& fb, const ItemDef& cache, const BulkYieldView& v) {
    // Header: how many of the rarity group were opened + the rarity word.
    char hdr[36];
    std::snprintf(hdr, sizeof(hdr), "OPENED %d %s", v.cachesOpened,
                  rarityName(cache.rarity));
    drawHeaderBand(fb, hdr, "CACHES", rarityColor(cache.rarity));

    char bitsStr[20];
    std::snprintf(bitsStr, sizeof(bitsStr), "+%d BITS", v.bits);
    drawText(fb, kMargin, 30, bitsStr, palColor(Pal::ACCENT));

    // Windowed tally list (mirrors drawItemsList/drawMovePicker): capped
    // + scrolled so an arbitrarily long tally never overruns the screen.
    constexpr int kBulkVisibleRows = 6;
    const int rowTop = 50, rowH = 22;
    if (v.count <= 0) {
        drawText(fb, kMargin, rowTop, "- NO ITEMS -", palColor(Pal::INK_DIM));
    } else {
        const int cur = (v.cursor >= 0 && v.cursor < v.count) ? v.cursor : 0;
        const int scrollTop = listScrollTop(cur, v.count, kBulkVisibleRows);
        for (int slot = 0; slot < kBulkVisibleRows && scrollTop + slot < v.count; ++slot) {
            const int i = scrollTop + slot;
            // The bar, with the icon and the line of text each centred down it.
            const int barY = rowTop - 2 + slot * rowH;
            const int barH = rowH - 2;
            const int y = barY + (barH - kFontH) / 2;
            const BulkYieldRow& r = v.rows[i];
            if (i == cur) drawFocusPlate(fb, barY, barH, y);
            if (r.icon) drawSprite(fb, *r.icon, 0, 20, barY + (barH - kRowIcon) / 2);
            // The count is what this tally exists to report, so it owns the right end
            // and the name measures against it (drawLabelValue) rather than running
            // under it: the same rule the ITEMS list rows follow.
            char cnt[8];
            std::snprintf(cnt, sizeof(cnt), "x%d", r.count);
            drawLabelValue(fb, 46, y,
                           {r.def ? r.def->displayName : "?", palColor(Pal::INK)},
                           {cnt, palColor(Pal::INK)}, v.beat, scrollWhen(i == cur));
        }
        drawScrollbar(fb, rowTop, kBulkVisibleRows * rowH, v.count, scrollTop, kBulkVisibleRows);
    }

    // Opened from the Hacker VAULT, so it speaks that face's hint line.
    drawHackerHint(fb, v.count > 1 ? "A NEXT  C BACK" : "C BACK", "B CONTINUE");
}

}  // namespace mal
