#include "core/ui/storefront_screen.h"

#include <algorithm>
#include <cstddef>
#include <cstdio>

#include "core/render/canvas.h"
#include "core/render/font.h"
#include "core/render/framebuffer.h"
#include "core/render/palette.h"
#include "core/ui/layout.h"
#include "core/ui/button_hints.h"
#include "core/ui/widgets.h"

namespace mal {

namespace {
constexpr int kShopRowTop = 34;
constexpr int kShopRowPitch = 40;
constexpr int kShopMaxRows = 3;

// The row's full price as one line: Bits, then every item it costs. It opens on PAY and counts
// "20x", because a "+20" read as something the shop gives.
void formatShopPrice(char* buf, size_t n, const ShopRowView& row) {
    const bool bits = row.bitsPrice > 0 || row.costCount == 0;
    int off = bits ? std::snprintf(buf, n, "PAY %dB", row.bitsPrice) : std::snprintf(buf, n, "PAY");
    for (int i = 0; i < row.costCount && off > 0 && static_cast<size_t>(off) < n; ++i)
        off += std::snprintf(buf + off, n - off, "%s %dx %s", bits || i > 0 ? "," : "",
                             row.costQty[i], row.costName[i]);
}

// The buy reason's line, the verdict on the focused listing: pinned over the hint band, since right
// under the description it read as the last line of it.
constexpr int kShopStatusY = kActiveH - kHintBandH - (kFontH + 6);

// Lines the description gets between the last listing and kShopStatusY; at the row cap,
// kShopDescLines (storefront_screen.h).
int shopDescLines(int visibleRows) {
    const int top = kShopRowTop + visibleRows * kShopRowPitch + 2;
    return std::max(1, (kShopStatusY - top) / (kFontH + 3));
}

// One listing: its name, price and stock. A CAPPED one (a mod, bounded by MOD STORAGE) also has
// "HAVE n/cap", the fraction STORAGE FULL is read off.
void drawShopRow(Framebuffer& fb, int rowY, const ShopRowView& row, RowFocus focus,
                 int beat) {
    fb.fillRect(4, rowY - 2, kActiveW - 8, kShopRowPitch - 6, palColor(Pal::TRACK));
    if (focus == RowFocus::Focused) drawRowCursor(fb, 10, rowY + 4, palColor(Pal::ACCENT));
    char haveStr[16] = {0};
    const bool full = row.heldCap > 0 && row.held >= row.heldCap;
    if (row.heldCap > 0)
        std::snprintf(haveStr, sizeof(haveStr), "HAVE %d/%d", row.held, row.heldCap);
    drawLabelValue(fb, 24, rowY + 2, {row.name, palColor(Pal::INK)},
                   {haveStr, full ? palColor(Pal::WARN) : palColor(Pal::INK_DIM)}, beat,
                   scrollWhen(focus));

    // The price is the half that grows, so it yields to the STOCK.
    char priceStr[48];
    formatShopPrice(priceStr, sizeof(priceStr), row);
    char stockStr[16];
    std::snprintf(stockStr, sizeof(stockStr), "STOCK %d", row.stock);
    drawLabelValue(fb, 24, rowY + 16, {priceStr, palColor(Pal::INK_DIM)},
                   {stockStr, row.stock > 0 ? palColor(Pal::CALM) : palColor(Pal::WARN)},
                   beat, scrollWhen(focus));
}
} // namespace

void drawShop(Framebuffer& fb, const StorefrontView& v) {
    char wallet[16];
    std::snprintf(wallet, sizeof(wallet), "%dB", v.walletBits);
    drawHeaderBand(fb, "", wallet, palColor(Pal::ACCENT));
    drawTextMarquee(fb, {kMargin, kTitleY, kActiveW - 2 * kMargin - textWidth(wallet) - kMargin},
                    {v.storeName, palColor(Pal::INK), FontFace::Bold}, v.beat, Overflow::Scroll);

    // Only the rows there are, which leaves the room under a short list to the description.
    const int visibleRows = std::max(1, std::min(v.rowCount, kShopMaxRows));
    const int scrollTop = listScrollTop(v.cursor, v.rowCount, kShopMaxRows);
    for (int slot = 0; slot < visibleRows && scrollTop + slot < v.rowCount; ++slot) {
        const int row = scrollTop + slot;
        drawShopRow(fb, kShopRowTop + slot * kShopRowPitch, v.rows[row],
                    rowFocus(row, v.cursor), v.beat);
    }
    drawScrollbar(fb, kShopRowTop, kShopMaxRows * kShopRowPitch, v.rowCount, scrollTop,
                  kShopMaxRows);

    const int descY = kShopRowTop + visibleRows * kShopRowPitch + 2;
    if (v.selectedDescription && v.selectedDescription[0])
        drawTextWrapped(fb,
                        {kMargin, descY, kActiveW - 2 * kMargin, kFontH + 3,
                         shopDescLines(visibleRows)},
                        {v.selectedDescription, palColor(Pal::INK_DIM)});
    if (v.statusLine && v.statusLine[0])
        drawTextCentered(fb, kShopStatusY, v.statusLine, palColor(Pal::INK_DIM));

    const bool steps = v.rowCount > 1;
    drawHintBand(fb, v.canBuy ? (steps ? "A NEXT  B BUY  C LEAVE" : "B BUY  C LEAVE")
                              : (steps ? "A NEXT  C LEAVE" : "C LEAVE"));
}

}  // namespace mal
