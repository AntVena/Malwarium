// stat_species.cpp: STAT's SPECIES page (stat_pages.h).
#include "core/content/defs.h"
#include "core/model/pet.h"
#include "core/render/ascii.h"
#include "core/render/canvas.h"
#include "core/render/font.h"
#include "core/render/framebuffer.h"
#include "core/render/palette.h"
#include "core/ui/layout.h"
#include "core/ui/prose_page.h"
#include "core/ui/stat_frame.h"
#include "core/ui/stat_pages.h"
#include "core/ui/widgets.h"

namespace mal {

namespace {

// The pet's own lore off its row: `hint`, the snarky read, and under it dimmer `context`, the real
// infosec behind the pun. Lore too long for the screen is caught where it is authored
// (test_stat_species_shows_all_its_lore).
void drawSpeciesScreen(Framebuffer& fb, const CreatureDef& c, StatPager pager, int beat) {
    drawStatHeader(fb, "SPECIES", pager);

    // The line's name alone: with LINE after it, a twelve-letter creature runs out of row.
    char tag[24] = "";
    if (c.line) asciiUpperCopy(tag, sizeof(tag), c.line);
    drawLabelValue(fb, kMargin, 30, {c.displayName, palColor(Pal::INK)},
                   {tag, palColor(Pal::INK_DIM)}, beat, Overflow::Scroll);

    // Tighter than the grid's kLineH, for two wrapped blocks on one screen.
    constexpr int kSpeciesLineH = kFontH + 3;
    constexpr int kSpeciesTop = 50;
    constexpr int kPageLines = (kProseBottom - kSpeciesTop) / kSpeciesLineH;
    constexpr int kBlockGap = 14;
    int y = kSpeciesTop;
    if (c.hint) {
        y = drawTextWrapped(fb, {kMargin, y, kProseW, kSpeciesLineH, kPageLines},
                            {c.hint, palColor(Pal::INK)});
    } else {
        drawText(fb, kMargin, y, "- NO DATA -", palColor(Pal::INK_DIM));
        y += kSpeciesLineH;
    }
    y += kBlockGap;

    if (c.context)
        drawTextWrapped(fb, {kMargin, y, kProseW, kSpeciesLineH, kPageLines},
                        {c.context, palColor(Pal::INK_DIM)});

    drawStatHintBand(fb);
}

class SpeciesPage final : public StatPage {
public:
    const char* title() const override { return "SPECIES"; }
    void draw(Framebuffer& fb, const StatSources& s, StatPager pager, int /*scrollTop*/,
              int beat) const override {
        drawSpeciesScreen(fb, *s.pet.creature, pager, beat);
    }
    void indexRows(const StatSources& s, std::vector<StatIndexRow>& out) const override {
        char tag[14];
        const char* line = s.pet.creature ? s.pet.creature->line : nullptr;
        asciiUpperCopy(tag, sizeof(tag), line);
        out.push_back(pageIndexRow(*this, "%s", tag));
    }
};

const SpeciesPage kSpecies;

}  // namespace

const StatPage& kStatSpeciesPage = kSpecies;

}  // namespace mal
