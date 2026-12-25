// stat_vitals.cpp: STAT's VITALS page (stat_pages.h).
#include <cstdio>

#include "core/content/defs.h"
#include "core/model/pet.h"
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

constexpr int kGaugeX = 70;
constexpr int kGaugeW = 110;
constexpr int kGaugeH = 10;
constexpr int kNumX = 188;

void vitalsRow(Framebuffer& fb, int y, const char* label, const GaugeReading& r, int beat) {
    drawText(fb, kMargin, y + 2, label, palColor(Pal::INK));
    drawGauge(fb, {kGaugeX, y, kGaugeW, kGaugeH}, r, beat);
    char num[8];
    std::snprintf(num, sizeof(num), "%3d", r.value);
    // Critical numerics tint hot too (dual-coded with the gauge).
    Rgb565 nc = (r.zone == Zone::Critical) ? palColor(Pal::HOT) : palColor(Pal::INK);
    drawText(fb, kNumX, y + 2, num, nc);
}

// Care mistakes, labelled ERRORS, with the path the pet is on spelled out beside the pips
// (Pet::pathBranch, so a USB that overrules the errors shows). The pips say how many; the
// word says what their divider means. The word is the channel; its colour only grades it.
void drawCareRow(Framebuffer& fb, int y, const Pet& pet, PulsePhase pulse) {
    drawText(fb, kMargin, y, "ERRORS", palColor(Pal::INK));
    drawCarePips(fb, kGaugeX, y - 2, pet.model.careMistakes(), pulse);
    const CareBranch branch = pet.pathBranch();
    const char* path = branch == CareBranch::Dying ? "DYING"
                     : branch == CareBranch::Bad   ? "BAD"
                                                   : "GOOD";
    const Rgb565 pc = branch == CareBranch::Dying ? palColor(Pal::HOT)
                    : branch == CareBranch::Bad   ? palColor(Pal::WARN)
                                                  : palColor(Pal::CALM);
    drawTextRight(fb, y, path, pc);
}

// Time-to-next-evolution (all stages). An egg counts down to its HATCH; a mid-chain pet
// to its next EVOLVE; a Daemon terminus reads MAX (no successor). Ink text readout,
// grayscale-safe with no colour channel needed.
void drawEvolveRow(Framebuffer& fb, int y, const StatSources& s) {
    const char* evoLabel = (s.pet.creature->stage == Stage::BootSector) ? "HATCH" : "EVOLVE";
    drawText(fb, kMargin, y, evoLabel, palColor(Pal::INK));
    char evo[12];
    if (s.hasNextEvo) {
        const uint32_t secs = s.evoRemainMs / 1000u;
        std::snprintf(evo, sizeof(evo), "%u:%02u:%02u", secs / 3600u,
                      static_cast<unsigned>((secs / 60u) % 60u),
                      static_cast<unsigned>(secs % 60u));
    } else {
        std::snprintf(evo, sizeof(evo), "MAX");
    }
    drawTextRight(fb, y, evo, palColor(Pal::INK));
}

// The landing page: name, generation and stage, the level and its XP bar, the three gauges,
// the care pips and the time to the next form.
class VitalsPage final : public StatPage {
public:
    const char* title() const override { return "VITALS"; }
    void draw(Framebuffer& fb, const StatSources& s, StatPager pager, int scrollTop,
              int beat) const override;
    void indexRows(const StatSources& s, std::vector<StatIndexRow>& out) const override {
        out.push_back(pageIndexRow(*this, "LVL %d", s.pet.level));
    }
};

void VitalsPage::draw(Framebuffer& fb, const StatSources& s, StatPager pager, int /*scrollTop*/,
                      int beat) const {
    const Pet& pet = s.pet;
    const PetModel& m = pet.model;
    const PulsePhase pulse = pulseAt(beat);
    drawStatHeader(fb, "STAT", pager);

    // Name · generation. The stage is NOT here: it is spelled out under its own node on
    // the indicator below, which is where the reader is already looking to see how far
    // along the pet is. Naming it twice cost the header 94px, and a pet's name is
    // eleven or twelve characters often enough that the row would cut it (the first
    // Ransomware egg hatches as CryptoShell, into exactly that).
    char gen[12];
    std::snprintf(gen, sizeof(gen), "GEN %d", pet.generation);
    drawLabelValue(fb, kMargin, kRowTop, {pet.creature->displayName, palColor(Pal::INK)},
                   {gen, palColor(Pal::INK_DIM)}, beat, Overflow::Scroll);

    drawStageIndicator(fb, kMargin, 40, 130, pet.creature->stage);
    // Creature level: LVL n beside the stage bar, text-only, grayscale-safe.
    char lvl[12];
    std::snprintf(lvl, sizeof(lvl), "LVL %d", pet.level);
    drawTextRight(fb, 44, lvl, palColor(Pal::ACCENT));

    // XP toward the next level: a slim progress bar under the stage row,
    // banked-XP / next-level-cost. Fill level is the grayscale channel; the numeric
    // readout spells out the exact threshold.
    constexpr int kXpY = 66;   // clear of the stage named under its node
    const float xt = s.xpToNext > 0 ? static_cast<float>(pet.xp) / s.xpToNext : 0.f;
    drawText(fb, kMargin, kXpY, "XP", palColor(Pal::INK_DIM));
    drawProgressBar(fb, {30, kXpY - 1, 118, 7}, xt, palColor(Pal::ACCENT));
    char xp[16];
    std::snprintf(xp, sizeof(xp), "%d/%d", pet.xp, s.xpToNext);
    drawTextRight(fb, kXpY, xp, palColor(Pal::INK_DIM));

    // Three vitals gauges. The first is the Hunger stat, labelled FED because the
    // number counts how full the pet is: "HUNGER 80" reads as starving to anyone who
    // has not been told otherwise, and FED and HAPPY both read more-is-better.
    vitalsRow(fb, 82, "FED", {m.hunger(), m.hungerZone(), GaugeInk::Zone, pulse}, beat);
    vitalsRow(fb, 104, "FRAG", {m.fragmentation(), m.fragZone(), GaugeInk::FragRamp, pulse},
              beat);
    vitalsRow(fb, 126, "HAPPY", {m.happiness(), m.happyZone(), GaugeInk::Zone, pulse}, beat);

    drawCareRow(fb, 150, s.pet, pulse);
    drawEvolveRow(fb, 170, s);
    // The board has no real-time clock, so every timer and every drain on this page
    // runs only while the device is on. A player expecting a pet that lives through the
    // night needs telling that switched off, it waits, in both directions.
    drawText(fb, kMargin, 188, "TIME RUNS ONLY WHILE ON", palColor(Pal::INK_DIM));

    drawStatHintBand(fb);
}

const VitalsPage kVitals;

}  // namespace

const StatPage& kStatVitalsPage = kVitals;

}  // namespace mal
