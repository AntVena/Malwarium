#include "core/app/game/merge_screen.h"

#include <cstdio>

#include "core/app/game_internal.h"   // kMergeRecipes, kMergeVisibleRows
#include "core/app/operator.h"
#include "core/content/registry.h"
#include "core/model/inventory.h"
#include "core/model/recipe_stock.h"
#include "core/render/font.h"
#include "core/render/framebuffer.h"
#include "core/render/palette.h"
#include "core/ui/layout.h"
#include "core/ui/button_hints.h"
#include "core/ui/widgets.h"

namespace mal {

void MergeScreen::onButton(MergeHost& host, const ButtonEvent& ev) {
    if (ev.button == Button::C) { host.leaveToCarousel(); return; }
    if (!host.mergeHubUnlocked()) return;   // defensive; the carousel already gates entry
    if (ev.button == Button::A) stepList(host, +1);
    else if (ev.button == Button::B) host.craftRecipe(row_);
}

void MergeScreen::stepList(const MergeHost&, int dir) {
    row_ = stepRow(row_, kMergeRecipeCount, dir);
}

void MergeScreen::draw(Framebuffer& fb, const MergeHost& host) const {
    // The count, once the list scrolls.
    char pos[12];
    pos[0] = '\0';
    if (kMergeRecipeCount > kMergeVisibleRows)
        std::snprintf(pos, sizeof(pos), "%d/%d", row_ + 1, kMergeRecipeCount);
    drawHeaderBand(fb, "MERGE HUB", pos);

    constexpr int kIndent = kMargin + 6;         // ingredient lines nest under the title
    constexpr int kRowGap = 6;                   // breathing room between recipes

    if (!host.mergeHubUnlocked()) {   // defensive; the carousel already gates entry
        drawText(fb, kMargin, 40, "LOCKED - BUY IN SHOP", palColor(Pal::INK_DIM));
        return;
    }

    // Only the focused recipe unfolds: between one and kMaxRecipeInputs lines of it.
    const int scrollTop = listScrollTop(row_, kMergeRecipeCount, kMergeVisibleRows);

    int rowY = 28;
    for (int v = 0; v < kMergeVisibleRows && scrollTop + v < kMergeRecipeCount; ++v) {
        const int i = scrollTop + v;
        const MergeRecipe& r = kMergeRecipes[i];
        const bool sel = row_ == i;
        if (sel) drawRowCursor(fb, 2, rowY + 1, palColor(Pal::ACCENT));

        const bool owned = host.operatorRecord().rig.recipeOwned(i);

        // LOCKED is not having won the recipe, which is not the same as lacking ingredients.
        drawLabelValue(fb, kMargin, rowY,
                       {r.displayName, sel ? palColor(Pal::INK) : palColor(Pal::INK_DIM)},
                       {owned ? "" : "LOCKED", palColor(Pal::INK_DIM)}, host.screenBeat(),
                       scrollWhen(sel));
        rowY += kLineH;

        if (sel) {
            // Both numbers named: a bare "4/1" was read the wrong way round.
            for (const RecipeInput& in : r.inputs) {
                if (!in.id) continue;
                const ItemDef* def = host.content().item(in.id);
                const int have = host.inventory().count(in.id);
                char qty[24];
                std::snprintf(qty, sizeof(qty), "NEED %d HAVE %d", in.qty, have);
                drawLabelValue(fb, kIndent, rowY,
                               {def ? def->displayName : in.id, palColor(Pal::INK_DIM)},
                               {qty,
                                palColor(bagCovers(host.inventory(), in) ? Pal::INK : Pal::WARN)},
                               host.screenBeat(), Overflow::Scroll);
                rowY += kLineH;
            }
        } else if (owned) {
            const RecipeStock have = recipeStock(host.inventory(), r);
            char stock[32];
            std::snprintf(stock, sizeof(stock), "HAVE %d OF %d INGREDIENTS", have.covered,
                          have.needed);
            drawText(fb, kIndent, rowY, stock,
                     have.complete() ? palColor(Pal::INK_DIM) : palColor(Pal::WARN));
            rowY += kFontH + 3;
        }
        rowY += kRowGap;
    }

    drawHackerHint(fb, "A NEXT  C BACK", "B MERGE",
                   host.recipeCraftable(row_) ? VerbState::Ready : VerbState::Unavailable);
}

}  // namespace mal
