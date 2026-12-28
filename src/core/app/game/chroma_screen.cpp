#include "core/app/game/chroma_screen.h"

#include <cstdio>

#include "core/content/registry.h"
#include "core/model/pet.h"
#include "tunables.h"
#include "core/model/chromatophore.h"
#include "core/render/camo.h"
#include "core/render/canvas.h"
#include "core/render/font.h"
#include "core/render/framebuffer.h"
#include "core/render/palette.h"
#include "core/ui/button_hints.h"
#include "core/ui/widgets.h"
#include "core/render/sprite.h"

namespace mal {

namespace {

// Indexed as the model is.
struct Skin {
    Pal tone;
    const char* name;
};

constexpr Skin kSkins[kChromaSkins] = {
    {Pal::CAMO_KELP, "KELP"},
    {Pal::CAMO_SILT, "SILT"},
    {Pal::CAMO_BLOOM, "BLOOM"},
};
static_assert(sizeof(kSkins) / sizeof(kSkins[0]) == kChromaSkins,
              "one Skin row per skin the board plays with");

// The water, and the three chips under it, at native active res.
constexpr int kWaterX = 16;
constexpr int kWaterY = 46;
constexpr int kWaterW = kActiveW - 2 * kWaterX;   // 192
constexpr int kWaterH = 96;
constexpr int kChipY = kWaterY + kWaterH + 8;
constexpr int kChipH = 22;
constexpr int kChipGap = 6;
constexpr int kChipW = (kWaterW - (kChromaSkins - 1) * kChipGap) / kChromaSkins;

// Shared with the Clutch Pick and the Isolation buffer, so the hatch minigames sit their text in
// the same places.
constexpr int kTitleY = 14;
constexpr int kVerdictY = 30;
constexpr int kEffectY = 186;
constexpr int kHintY = 204;

// In the water's own pixels.
constexpr int kSweepW = 3;
constexpr int kSweepLeadW = 10;

// Enough for a creature to keep its shading, few enough that each step of a repaint shows.
constexpr int kSkinRampSteps = 5;

CamoRamp skinRamp(int skin) {
    return camoRampFromTone(palColor(kSkins[skin].tone), kSkinRampSteps);
}

// All out of one ramp, and each skin has a pattern of its own, so it reads without hue.
void drawPlate(Framebuffer& fb, int skin, const CamoRamp& ramp) {
    fb.fillRect(kWaterX, kWaterY, kWaterW, kWaterH, ramp.tone[ramp.count / 2]);
    const Rgb565 dark = ramp.tone[0];
    const Rgb565 lit = ramp.tone[ramp.count - 1];
    switch (skin) {
        case 0:   // KELP: standing weed
            for (int x = 0; x < kWaterW; x += 12) {
                fb.fillRect(kWaterX + x, kWaterY, 3, kWaterH, dark);
                fb.fillRect(kWaterX + x + 6, kWaterY + 6, 1, kWaterH - 12, lit);
            }
            break;
        case 1:   // SILT: grains on the bed
            for (int y = 0; y < kWaterH; y += 8)
                for (int x = (y / 8 % 2) * 4; x < kWaterW; x += 8) {
                    fb.fillRect(kWaterX + x, kWaterY + y, 2, 2, dark);
                    fb.fillRect(kWaterX + x + 4, kWaterY + y + 4, 1, 1, lit);
                }
            break;
        default:  // BLOOM: drifting bands
            for (int y = 0; y < kWaterH; y += 14) {
                fb.fillRect(kWaterX, kWaterY + y, kWaterW, 4, dark);
                fb.fillRect(kWaterX, kWaterY + y + 6, kWaterW, 1, lit);
            }
            break;
    }
}

}  // namespace

void ChromaScreen::onButton(ChromaHost& host, const ButtonEvent& ev) {
    if (host.onGameBriefInput(ev)) return;
    Chromatophore& run = host.liveChroma();
    if (!run.running()) {
        // Parked on the result. C is dead, as on every hatch screen: there is no pet to go back to.
        if (ev.button == Button::B) host.finishChroma();
        return;
    }
    // ALL THREE BUTTONS ARE SKINS, in the order the chips are drawn: a change has to be one press,
    // or it costs more time than the window gives. The hint band spells out the break from A/B/C.
    if (ev.button == Button::A) run.wear(0);
    else if (ev.button == Button::B) run.wear(1);
    else if (ev.button == Button::C) run.wear(2);
}

// --- Render ----------------------------------------------------------------

namespace {

// In whatever it is wearing. Clipped to the water and not scaled into it: a cropped creature is
// still pixel art.
void drawCreature(Framebuffer& fb, const ChromaHost& host) {
    const Chromatophore& run = host.chroma();
    const CreatureDef* subject = host.chromaSubject();
    const SpriteData* sprite = subject ? host.content().creatureSprite(*subject) : nullptr;
    if (!sprite) return;
    const int w = sprite->frameW * kScaleNum / kScaleDen;
    const int h = sprite->h * kScaleNum / kScaleDen;
    // Mid-change, what the front has not reached still wears the skin being LEFT (camo.h's `from`):
    // here the pet is never bare.
    const CamoRamp worn = skinRamp(run.worn());
    const CamoRamp leaving = skinRamp(run.leaving());
    const uint8_t level = static_cast<uint8_t>(run.wearPct() * 255 / 100);
    fb.setClip(kWaterX, kWaterY, kWaterW, kWaterH);
    const PlacedSprite at{*sprite, idleFrame(*sprite, host.screenBeat()),
                          kWaterX + (kWaterW - w) / 2, kWaterY + (kWaterH - h) / 2,
                          kScaleNum, kScaleDen};
    drawSpriteCamo(fb, at, {worn, level, &leaving});
    fb.clearClip();
}

// Over everything in the water, since it cannot pass behind the creature it looks at.
void drawSweep(Framebuffer& fb, const Chromatophore& run, const CamoRamp& plate) {
    const int sweepX = kWaterX + (kWaterW - kSweepW) * run.sweepPct() / 100;
    fb.setClip(kWaterX, kWaterY, kWaterW, kWaterH);
    // The soft edge runs AHEAD of the bar, so it reads as approaching.
    for (int i = 0; i < kSweepLeadW; ++i)
        fb.fillRect(sweepX + kSweepW + i, kWaterY, 1, kWaterH,
                    blend(plate.tone[plate.count / 2], palColor(Pal::INK),
                          static_cast<uint8_t>(24 * (kSweepLeadW - 1 - i))));
    fb.fillRect(sweepX, kWaterY, kSweepW, kWaterH, palColor(Pal::INK));
    fb.clearClip();
}

// In button order. The worn one gets a frame, a shape cue that holds in grayscale.
void drawChips(Framebuffer& fb, const Chromatophore& run) {
    for (int i = 0; i < kChromaSkins; ++i) {
        const int x = kWaterX + i * (kChipW + kChipGap);
        const CamoRamp r = skinRamp(i);
        fb.fillRect(x, kChipY, kChipW, kChipH, r.tone[r.count / 2]);
        if (i == run.worn())
            strokeRect(fb, {x, kChipY, kChipW, kChipH}, 2, palColor(Pal::INK));
        // Not INK: the chip under it changes colour.
        const Rgb565 label = luminance(r.tone[r.count / 2]) > 0.5f ? r.tone[0]
                                                                   : r.tone[r.count - 1];
        const char* name = kSkins[i].name;
        drawText(fb, x + (kChipW - textWidth(name)) / 2, kChipY + (kChipH - kFontH) / 2,
                 name, label);
    }
}

void drawVerdict(Framebuffer& fb, const ChromaHost& host) {
    const Chromatophore& run = host.chroma();
    const bool clean = run.clean();
    const char* verdict = clean ? "NEVER SEEN" : "SPOTTED - RUN ENDED";
    drawTextCentered(fb, kVerdictY, verdict, palColor(Pal::INK));

    // Priced in incubation, which an arcade run has none of: the payout screen shows its money.
    char effect[32];
    if (host.inArcadeRun())
        std::snprintf(effect, sizeof(effect), "%d PASS%s   GOAL %d", run.passes(),
                      run.passes() == 1 ? "" : "ES", kArcadeChromaWinPasses);
    else if (host.petRecord().bootHatchRemainMs <=
             static_cast<uint32_t>(run.passes()) * kChromaPassMs)
        std::snprintf(effect, sizeof(effect), "HATCHING NOW");
    else if (run.passes() == 0)
        std::snprintf(effect, sizeof(effect), "HATCHES ON ITS OWN CLOCK");
    else
        std::snprintf(effect, sizeof(effect), "HATCHES %u MIN SOONER",
                      static_cast<unsigned>(static_cast<uint32_t>(run.passes()) *
                                            kChromaPassMs / (60u * 1000u)));
    drawTextCentered(fb, kEffectY, effect,
                     run.passes() > 0 ? palColor(Pal::ACCENT) : palColor(Pal::INK_DIM));

    const char* hint = "B CONTINUE";
    drawButtonHintCentered(fb, kHintY, hint, palColor(Pal::INK_DIM));
}

void drawRound(Framebuffer& fb, const Chromatophore& run) {
    // HIDDEN is said in words too: "it blends in" is the one thing a player could disagree with the
    // board about.
    char status[32];
    if (run.endless())
        std::snprintf(status, sizeof(status), "PASS %d   GOAL %d", run.round() + 1,
                      kArcadeChromaWinPasses);
    else
        std::snprintf(status, sizeof(status), "PASS %d / %d", run.round() + 1, run.goal());
    drawTextCentered(fb, kVerdictY, status, palColor(Pal::INK));
    const char* state = run.hidden() ? "HIDDEN" : "SHOWING";
    drawTextCentered(fb, kEffectY, state,
                     run.hidden() ? palColor(Pal::ACCENT) : palColor(Pal::INK));

    char hint[36];
    std::snprintf(hint, sizeof(hint), "A %s  B %s  C %s", kSkins[0].name, kSkins[1].name,
                  kSkins[2].name);
    drawButtonHintCentered(fb, kHintY, hint, palColor(Pal::INK_DIM));
}

}  // namespace

void ChromaScreen::draw(Framebuffer& fb, const ChromaHost& host) const {
    if (host.gameBriefOpen()) { host.drawGameBrief(fb); return; }
    const Chromatophore& run = host.chroma();
    fb.clear(palColor(Pal::PAPER));
    drawTextCentered(fb, kTitleY, "CHROMATOPHORE", palColor(Pal::INK));

    const CamoRamp plate = skinRamp(run.plate());
    drawPlate(fb, run.plate(), plate);
    drawCreature(fb, host);
    drawSweep(fb, run, plate);
    drawChips(fb, run);
    if (run.running()) drawRound(fb, run);
    else drawVerdict(fb, host);
}

}  // namespace mal
