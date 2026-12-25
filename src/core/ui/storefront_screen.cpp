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
// Ceiling on the storefront list, not its fixed height: see drawShop's adaptive
// window.
constexpr int kShopMaxRows = 3;

// The row's full price as one line. Bits plus every extra item cost it carries
// (an arbitrary-length list, CONTENT_STANDARD.md). It opens on
// PAY and counts items as "20x", because a "+20" read as something the shop gives.
void formatShopPrice(char* buf, size_t n, const ShopRowView& row) {
    // A Bits price of 0 on a row that costs items is left out: "PAY 0B" is not a cost.
    const bool bits = row.bitsPrice > 0 || row.costCount == 0;
    int off = bits ? std::snprintf(buf, n, "PAY %dB", row.bitsPrice) : std::snprintf(buf, n, "PAY");
    for (int i = 0; i < row.costCount && off > 0 && static_cast<size_t>(off) < n; ++i)
        off += std::snprintf(buf + off, n - off, "%s %dx %s", bits || i > 0 ? "," : "",
                             row.costQty[i], row.costName[i]);
}

// The buy reason's own line, pinned just above the hint band. It is the VERDICT on the
// focused listing, not a tail of the description, so it sits in one place whatever the
// prose ran to and lets the description's unfilled reserve be the gap between the two:
// the same footer grouping drawItemDetail uses for its HAVE/action pair. Set flowing at
// a few px under the prose it read as the description's last line instead.
constexpr int kShopStatusY = kActiveH - kHintBandH - (kFontH + 6);

// Lines the description gets for a list of `visibleRows`: the band between the last
// listing and kShopStatusY. At the row cap this is kShopDescLines (storefront_screen.h: the
// worst case a stocked row has to clear); a one-listing storefront gets several times
// that.
int shopDescLines(int visibleRows) {
    const int top = kShopRowTop + visibleRows * kShopRowPitch + 2;
    return std::max(1, (kShopStatusY - top) / (kFontH + 3));
}

// One storefront row: name, the full price (Bits + any item costs), and remaining
// stock as a count (so it reads in grayscale. Sold out shows STOCK 0, not just a
// greyed row).
//
// A CAPPED row (a mod, bounded by MOD STORAGE) also carries "HAVE n/cap" opposite the
// name, above STOCK: the two counts share a right-hand column, what is on the shelf
// under what is already in the pool. It is the same fraction the mod detail panel
// prints (mods_screen.h) and the number STORAGE FULL is read off, and it turns WARN at
// the ceiling. An UNCAPPED row (an item: an inventory stack has no ceiling) leaves the
// column empty and keeps the full row width for its name, which is the half a shopper
// cannot lose.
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

    // The price line carries the item costs too, so it is the half that grows; STOCK
    // is the fact a shopper cannot lose, so the price yields to it.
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
    // Storefront banner + wallet header (dual-coded: the numbers carry meaning,
    // colour is only emphasis). The banner scrolls when the wallet crowds it:
    // a store name is the screen's whole identity, so it is not the half that gives.
    char wallet[16];
    std::snprintf(wallet, sizeof(wallet), "%dB", v.walletBits);
    drawHeaderBand(fb, "", wallet, palColor(Pal::ACCENT));
    drawTextMarquee(fb, {kMargin, kTitleY, kActiveW - 2 * kMargin - textWidth(wallet) - kMargin},
                    {v.storeName, palColor(Pal::INK), FontFace::Bold}, v.beat, Overflow::Scroll);

    // Windowed list: an arbitrary listing count scrolls past kShopMaxRows instead of
    // growing the screen.
    // ADAPTIVE window: a storefront stocks one or two listings, so drawing only the
    // rows it has hands 40-80px back to the description below instead of reserving the
    // cap empty. Past the cap it scrolls as before.
    const int visibleRows = std::max(1, std::min(v.rowCount, kShopMaxRows));
    const int scrollTop = listScrollTop(v.cursor, v.rowCount, kShopMaxRows);
    for (int slot = 0; slot < visibleRows && scrollTop + slot < v.rowCount; ++slot) {
        const int row = scrollTop + slot;
        drawShopRow(fb, kShopRowTop + slot * kShopRowPitch, v.rows[row],
                    rowFocus(row, v.cursor), v.beat);
    }
    drawScrollbar(fb, kShopRowTop, kShopMaxRows * kShopRowPitch, v.rowCount, scrollTop,
                  kShopMaxRows);

    // Selected row's description + the buy-availability reason, spelled out so
    // both survive grayscale: "SOLD OUT" / "NOT ENOUGH BITS" / "NOT ENOUGH ITEMS" /
    // "CAN BUY".
    // The description is a content row's own prose (core/content/content_*.cpp), far
    // wider than the 208px here, so it wraps into the band above kShopStatusY; the buy
    // reason takes that line whatever the prose ran to.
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
