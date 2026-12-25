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

// STAT SPECIES: the pet's own lore, straight off its CreatureDef row (`hint`/`context`,
// defs.h). `hint` is the snarky read, `context` the real infosec reference behind the
// pun, set dim a paragraph below it as an unlabelled footnote. Either may be null (no
// lore authored). Both are wrapped to as many lines as they need, and lore too long for the
// screen is caught where it is authored (test_stat_species_shows_all_its_lore).
void drawSpeciesScreen(Framebuffer& fb, const CreatureDef& c, StatPager pager, int beat) {
    const char* name = c.displayName;
    const char* line = c.line;
    const char* hint = c.hint;
    const char* context = c.context;
    drawStatHeader(fb, "SPECIES", pager);

    // Name and line tag are both content, and the widest pair of them wants more than
    // the line has: a twelve-letter creature beside METAMORPHIC LINE fills it exactly.
    // The tag owns the right end (it is the fact this header adds that the rest of the
    // page doesn't), and the name yields to it and scrolls.
    char tag[24];
    tag[0] = '\0';
    if (line && line[0]) {
        // The line, not "<line> LINE": on a page headed SPECIES the word adds nothing
        // and cost 40px that several creatures need. A twelve-letter name beside
        // "METAMORPHIC LINE" overran the row, and the name is what the page is about.
        asciiUpperCopy(tag, sizeof(tag), line);
    }
    drawLabelValue(fb, kMargin, 30, {name ? name : "", palColor(Pal::INK)},
                   {tag, palColor(Pal::INK_DIM)}, beat, Overflow::Scroll);

    // Tighter than the grid's kLineH: SPECIES stacks two wrapped prose blocks in one
    // screen, and the leading is what has to give.
    constexpr int kSpeciesLineH = kFontH + 3;
    constexpr int kSpeciesTop = 50;
    constexpr int kPageLines = (kProseBottom - kSpeciesTop) / kSpeciesLineH;
    // A paragraph break, not a section: the second block carries no heading of its
    // own, so the gap and the dimmer ink are the whole of what separates them,
    // which is enough, because it reads as a footnote to the block above rather than
    // as a different KIND of thing. It also leaves the foot of the page free for
    // whatever the page grows next.
    constexpr int kBlockGap = 14;
    int y = kSpeciesTop;
    if (hint && hint[0]) {
        y = drawTextWrapped(fb, {kMargin, y, kProseW, kSpeciesLineH, kPageLines},
                            {hint, palColor(Pal::INK)});
    } else {
        drawText(fb, kMargin, y, "- NO DATA -", palColor(Pal::INK_DIM));
        y += kSpeciesLineH;
    }
    y += kBlockGap;

    if (context && context[0])
        drawTextWrapped(fb, {kMargin, y, kProseW, kSpeciesLineH, kPageLines},
                        {context, palColor(Pal::INK_DIM)});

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
        // The line, upper-cased: the same tag the SPECIES page heads itself with.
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
