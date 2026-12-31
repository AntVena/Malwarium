// stat_bond.cpp: STAT's BOND page (stat_pages.h).
#include <cstdio>

#include "core/content/defs.h"
#include "core/model/pet.h"
#include "core/model/pet_upgrades.h"
#include "core/render/canvas.h"
#include "core/render/font.h"
#include "core/render/framebuffer.h"
#include "core/render/palette.h"
#include "core/ui/layout.h"
#include "core/ui/stat_frame.h"
#include "core/ui/stat_pages.h"
#include "core/ui/gauges.h"
#include "core/ui/widgets.h"

namespace mal {

namespace {

// The BOND page's grid. Three source rows under the total, each a name line, a bar
// and the action that fills it.
constexpr int kBondTotalY = 28;
constexpr int kBondHandY = kBondTotalY + 32;
constexpr int kBondRowTop = 78;
constexpr int kBondRowPitch = 42;
constexpr int kBondBarDy = 12;
constexpr int kBondBarH = 10;
constexpr int kBondHowDy = 27;
constexpr int kBondNotches = 10;   // one notch per +10%, the vitals gauges' cell count

void formatBondPct(char* out, size_t n, int bp) {
    std::snprintf(out, n, "+%d.%02d%%", bp / 100, bp % 100);
}

// A continuous fill notched every tenth: fine enough to show one meal's +1% move it,
// and segmented like the vitals gauges so a glance reads it as so many cells.
void drawBondBar(Framebuffer& fb, int y, int bp) {
    const int x = kMargin;
    const int w = kActiveW - 2 * kMargin;
    drawProgressBar(fb, {x, y, w, kBondBarH}, static_cast<float>(bp) / kBondSourceCapBp,
                    palColor(Pal::ACCENT));
    const int innerW = w - 2;
    for (int i = 1; i < kBondNotches; ++i) {
        const int nx = x + 1 + innerW * i / kBondNotches;
        const bool filled = bp * kBondNotches >= kBondSourceCapBp * i;
        fb.fillRect(nx, y + 1, 1, kBondBarH - 2,
                    palColor(filled ? Pal::PAPER : Pal::TRACK));
    }
}

void drawBondRow(Framebuffer& fb, int y, const char* name, const char* how, int bp) {
    drawText(fb, kMargin, y, name, palColor(Pal::INK));
    char val[16];
    if (bp >= kBondSourceCapBp) std::snprintf(val, sizeof(val), "MAX");
    else formatBondPct(val, sizeof(val), bp);
    drawTextRight(fb, y, val, palColor(bp > 0 ? Pal::ACCENT : Pal::INK_DIM));
    drawBondBar(fb, y + kBondBarDy, bp);
    drawText(fb, kMargin, y + kBondHowDy, how, palColor(Pal::INK_DIM));
}

// STAT BOND: the XP bonus Bond adds, then one bar per source filling toward its cap,
// each with the action that fills it.
void drawBondScreen(Framebuffer& fb, const PetUpgrades& upgrades, StatPager pager) {
    drawStatHeader(fb, "BOND", pager);

    char total[16];
    formatBondPct(total, sizeof(total), bondTotalBp(upgrades));
    drawText(fb, kMargin, kBondTotalY + 4, "XP BONUS", palColor(Pal::INK_DIM));
    drawTextRight(fb, kBondTotalY, total, palColor(Pal::ACCENT), 2);
    drawText(fb, kMargin, kBondTotalY + 20, "ON EVERY XP AWARD", palColor(Pal::INK_DIM));
    const bool tricks = bondEarnsTricks(upgrades);
    char hand[32];
    if (tricks) std::snprintf(hand, sizeof(hand), "B AT HOME: DOES ITS TRICK");
    else std::snprintf(hand, sizeof(hand), "B AT HOME: TRICK AT +%d%%", kBondTrickBp / 100);
    drawText(fb, kMargin, kBondHandY, hand, palColor(tricks ? Pal::ACCENT : Pal::INK_DIM));

    struct Source { BondSource src; const char* name; const char* how; };
    static const Source kRows[kBondSources] = {
        {BondSource::Food, "MEALS", "+1% A MEAL, IF NOT FULL"},
        {BondSource::Games, "GAMES", "+0.5% AN ARCADE GAME"},
        {BondSource::Adventure, "FIGHTS", "+0.01% PER XP WON"},
    };
    for (int i = 0; i < kBondSources; ++i)
        drawBondRow(fb, kBondRowTop + i * kBondRowPitch, kRows[i].name, kRows[i].how,
                    upgrades.bondBp[static_cast<int>(kRows[i].src)]);

    drawStatHintBand(fb);
}

class BondPage final : public StatPage {
public:
    const char* title() const override { return "BOND"; }
    void draw(Framebuffer& fb, const StatSources& s, StatPager pager, int /*scrollTop*/,
              int /*beat*/) const override {
        drawBondScreen(fb, s.pet.upgrades, pager);
    }
    void indexRows(const StatSources& s, std::vector<StatIndexRow>& out) const override {
        out.push_back(pageIndexRow(*this, "+%d%%", bondTotalBp(s.pet.upgrades) / 100));
    }
};

const BondPage kBond;

}  // namespace

const StatPage& kStatBondPage = kBond;

}  // namespace mal
