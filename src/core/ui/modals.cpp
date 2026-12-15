#include "core/ui/modals.h"

#include <cstdio>

#include "tunables.h"
#include "core/render/absorb.h"
#include "core/render/canvas.h"
#include "core/render/font.h"
#include "core/render/framebuffer.h"
#include "core/render/palette.h"
#include "core/render/sprite.h"
#include "core/ui/layout.h"
#include "core/ui/theme.h"
#include "core/ui/widgets.h"

namespace mal {

namespace {

// The heartbeat the bite's dissolve, paced on the faster FX clock, has landed by.
constexpr int kSwallowBeat = kAbsorbTotalBeats * kFxAnimMs / kHeartbeatMs;


void drawPetCentered(Framebuffer& fb, const SpriteData* pet, int beat, int cy) {
    if (!pet) return;
    const int frame = idleFrame(*pet, beat);   // breathe, single-frame-safe
    const int petW = pet->frameW * kScaleNum / kScaleDen;
    const int petH = pet->h * kScaleNum / kScaleDen;
    drawSpriteUpscaled(fb, *pet, frame, (kActiveW - petW) / 2, cy - petH / 2,
                       kScaleNum, kScaleDen);
}

void drawCenteredText(Framebuffer& fb, int y, const char* s, Rgb565 c) {
    drawText(fb, (kActiveW - textWidth(s)) / 2, y, s, c);
}

// One vitals gauge on the feeding modal: the same label/ramp language the STAT
// vitals page uses (stat_screen.cpp), so a stat reads identically wherever it is
// drawn. `dir` is which way the food just moved it and `good` whether that was
// in the pet's favour (down is the favour for Fragmentation, up for the rest).
struct FeedGaugeRow {
    const char* label;
    int value;
    Zone zone;
    GaugeInk ink;
    int dir;
    bool good;
};

// Does this row pull the given stat at all? Which stats a food TARGETS comes off
// its effects; how far each one actually moved comes off the before/after pair,
// since a magnitude can't know it was clamped at a cap.
bool feedTargets(const ItemDef& d, ItemEffect::Kind k) {
    for (const ItemEffect& e : d.effects)
        if (e.kind == k && e.magnitude != 0) return true;
    return false;
}

// Fill `out` (capacity 3) with a row per stat this food touched, and return how
// many. A food that pulls no vitals at all yields none, which is the honest
// report: whatever it did (arming a buff, say) isn't a gauge.
int buildFeedGaugeRows(const ItemDef& d, const PetModel& m, const FeedVitals& b,
                       FeedGaugeRow* out) {
    auto dir = [](int before, int now) { return now > before ? 1 : (now < before ? -1 : 0); };
    int n = 0;
    if (feedTargets(d, ItemEffect::Kind::Hunger)) {
        const int dv = dir(b.hunger, m.hunger());
        out[n++] = {"FED", m.hunger(), m.hungerZone(), GaugeInk::Zone, dv, dv > 0};   // STAT's label
    }
    if (feedTargets(d, ItemEffect::Kind::Frag)) {
        const int dv = dir(b.frag, m.fragmentation());
        out[n++] = {"FRAG", m.fragmentation(), m.fragZone(), GaugeInk::FragRamp, dv, dv < 0};
    }
    // Happiness has two movers: a flat add, and Null Noodles' pull TOWARD 50%,
    // which numbs or lifts depending purely on the mood it found.
    if (feedTargets(d, ItemEffect::Kind::Happy) ||
        feedTargets(d, ItemEffect::Kind::HappyToward50)) {
        const int dv = dir(b.happy, m.happiness());
        out[n++] = {"HAPPY", m.happiness(), m.happyZone(), GaugeInk::Zone, dv, dv > 0};
    }
    return n;
}

}  // namespace

void drawEvolveModal(Framebuffer& fb, const EvolveView& v) {
    fb.clear(palColor(Pal::PAPER));

    if (v.phase != EvolvePhase::Reveal) {  // title over the current (old) sprite
        drawCenteredText(fb, 16, "EVOLVING", palColor(Pal::INK));
        if (v.phase == EvolvePhase::Flash) {
            // FX_EVO_FLASH white-out: a solid accent block masks the morph. Bright
            // against the paper field, so the moment still reads in grayscale.
            fb.fillRect(kMargin, 40, kActiveW - 2 * kMargin, 110, palColor(Pal::ACCENT));
        } else {
            drawPetCentered(fb, v.from, v.beat, 96);
        }
        return;
    }

    // Reveal: the new sprite, its name, and the stage indicator advanced.
    drawPetCentered(fb, v.to, v.beat, 78);
    drawCenteredText(fb, 126, v.toName, palColor(Pal::INK));
    drawStageIndicator(fb, (kActiveW - 130) / 2, 146, 130, v.toStage);
    if (v.pathLine) drawCenteredText(fb, 166, v.pathLine, palColor(Pal::INK_DIM));
    if (v.slotLine) drawCenteredText(fb, 180, v.slotLine, palColor(Pal::ACCENT));

    // UI_HINT_BAND: C is disabled here, so the deviation is surfaced.
    drawCenteredText(fb, 200, "B CONTINUE", palColor(Pal::INK_DIM));
}

void drawCSFModal(Framebuffer& fb, const SpriteData* pet, CsfPhase phase, int beat) {
    fb.clear(palColor(Pal::PAPER));

    // Heaviest visual in the game: dark title ink over a HOT rule.
    drawCenteredText(fb, 14, "CRITICAL SYSTEM FAILURE", palColor(Pal::INK));
    fb.fillRect(kMargin, 30, kActiveW - 2 * kMargin, 1, palColor(Pal::HOT));

    // The pet corrupting out: draw it, then lay FX_CRITICAL_FAIL glitch bands over
    // it (maxed FX_CORRUPTION). The band count/position is the grayscale-safe
    // channel: the crash reads without colour. Jittered per heartbeat.
    drawPetCentered(fb, pet, beat, 96);
    for (int i = 0; i < 6; ++i) {
        const int gy = 58 + i * 13;
        const int gx = kMargin + ((beat * 5 + i * 11) % 48);
        const int gw = 70 + ((beat * 3 + i * 17) % 70);
        fb.fillRect(gx, gy, gw, 3, palColor(Pal::HOT));
    }

    drawCenteredText(fb, 150, "SPECIMEN LOST.", palColor(Pal::INK));
    drawCenteredText(fb, 164, "ARCHIVED AS CORRUPTED.", palColor(Pal::INK_DIM));

    // UI_HINT_BAND: B acknowledges (once the crash has held); C is disabled.
    drawCenteredText(fb, 200, phase == CsfPhase::Held ? "B ACKNOWLEDGE" : "SYSTEM HALTING",
                     palColor(Pal::INK_DIM));
}

int feedingHoldBeats() { return kSwallowBeat + emoteBeats(kFeedReaction); }

void drawFeedingModal(Framebuffer& fb, const PetModel& m, const FeedingView& v) {
    const ItemDef* food = v.food;
    fb.clear(palColor(Pal::PAPER));

    // The bite itself: the food comes apart into the pet over the first kAbsorbBeats,
    // and the beats after are its afterglow, so the whole thing lands inside the
    // modal's hold before the pet's reaction. What the food DID is still the gauge rows
    // below: the picture is the second channel, never the only one.
    //
    // The blocks take the food's RARITY colour (theme.h), so a rare meal goes in
    // looking like one. That is decoration and nothing more: this screen makes no
    // claim about rarity in the first place, so desaturating it loses a flourish
    // rather than a fact, and the bite still reads.
    // The lead-in leaves the food standing whole long enough to be identified before it
    // stops being a thing; the swallow then lands near the modal's last beat.
    const AbsorbPhase phase = absorbPhase(v.fxBeat, kAbsorbLeadBeats, kAbsorbBeats);
    if (v.foodIcon)
        drawPetAbsorbing(fb, v.pet, kActiveW / 2, 80, v.foodIcon,
                         rarityColor(food ? food->rarity : ItemDef::Rarity::Common),
                         phase, v.beat);
    else
        drawPetCentered(fb, v.pet, v.beat, 80);
    if (v.pet) {
        const int petW = logicalToActive(v.pet->frameW);
        const int petH = logicalToActive(v.pet->h);
        const PetBox box = petBox(*v.pet, idleFrame(*v.pet, v.beat), 0, (kActiveW - petW) / 2,
                                  80 - petH / 2, false);
        drawEmote(fb, kFeedReaction, v.beat - kSwallowBeat, box);
    }
    drawCenteredText(fb, 132, food ? food->displayName : "", palColor(Pal::INK));

    FeedGaugeRow rows[3];
    const int n = food ? buildFeedGaugeRows(*food, m, v.before, rows) : 0;

    // Centred on the y=168 line whatever the row count, so a one-stat morsel sits on
    // that line and a three-stat feast grows symmetrically around it, rather than the
    // block hanging from a fixed top and pushing longer meals down the screen.
    constexpr int kVitalsRowH = 22;   // tighter than the grid: gauges, not text rows
    const int top = 168 - (n - 1) * kVitalsRowH / 2;
    for (int i = 0; i < n; ++i) {
        const FeedGaugeRow& r = rows[i];
        const int y = top + i * kVitalsRowH;
        drawText(fb, kMargin, y, r.label, palColor(Pal::INK));
        drawGauge(fb, 70, y - 2, 110, 10, r.value, r.zone, r.ink, PulsePhase::Bright);
        char num[8];
        std::snprintf(num, sizeof(num), "%3d", r.value);
        drawText(fb, 188, y, num, palColor(Pal::INK));
        // Direction is its own glyph channel, so which way the bar just moved
        // survives grayscale: the colour underneath it is a second coding, not
        // the carrier. A stat the food leaves where it found it says nothing.
        if (r.dir != 0)
            drawText(fb, 210, y, r.dir > 0 ? "+" : "-",
                     palColor(r.good ? Pal::CALM : Pal::WARN));
    }
}

void drawLockoutModal(Framebuffer& fb, const LockoutView& v) {
    fb.clear(palColor(Pal::PAPER));

    // FX_LOCKOUT_BAND: a flashing red banner (shape + text survive grayscale).
    const bool on = ((v.beat / 2) & 1) == 0;
    const Rgb565 band = on ? palColor(Pal::HOT) : palColor(Pal::INK_DIM);
    fb.fillRect(0, 0, kActiveW, 22, band);
    drawText(fb, kMargin, 8, "SYSTEM LOCKOUT", palColor(Pal::PAPER));
    char cd[16];
    std::snprintf(cd, sizeof(cd), "00:%02d", v.secondsLeft < 0 ? 0 : v.secondsLeft);
    drawText(fb, kActiveW - kMargin - textWidth(cd), 8, cd, palColor(Pal::PAPER));

    // Draining countdown bar.
    drawProgressBar(fb, kMargin, 28, kActiveW - 2 * kMargin, 8, v.remainFrac,
                    palColor(Pal::HOT));

    drawPetCentered(fb, v.pet, v.beat, 90);

    // Lockout only ever fires on an empty stomach (Game::tickLifecycle), so the screen
    // says that, and names the fix, rather than leaving a crisis to be decoded.
    // A pet already failing is the one case where "feed it" is not the answer: the
    // Lockout clears, the pet does not. Say so, with the clock that matters.
    const bool failing = v.failingLeftMs >= 0;
    if (failing) {
        char head[28];
        std::snprintf(head, sizeof head, "FAILING - %d:%02d LEFT",
                      static_cast<int>(v.failingLeftMs / 60000),
                      static_cast<int>((v.failingLeftMs / 1000) % 60));
        drawText(fb, kMargin, 132, head, palColor(Pal::HOT));
    } else {
        drawText(fb, kMargin, 132,
                 v.hasFood ? "STARVING! FEED IT NOW:" : "STARVING AND NO FOOD:",
                 palColor(Pal::INK));
    }

    // Two-path choice: the focused one carries the row cursor.
    const int yItems = 150, yPay = 166;
    char payLine[20];
    std::snprintf(payLine, sizeof(payLine), "PAY %d BITS", v.bitsCost);
    Rgb565 payCol = v.canPay ? palColor(Pal::INK) : palColor(Pal::INK_DIM);
    // With nothing to feed, the row still opens ITEMS (whose notice says the same), but
    // it reads as shut and names where food comes from: this is the moment a player
    // learns that the walk, not a menu, is where the next meal is.
    const char* feedLine = !v.hasFood    ? "NO FOOD - FIND IN EXPL"
                         : !failing     ? "FEED IT"
                         : v.yubiReady  ? "FEED THE YUBI-COOKIE"
                                        : "FEED - WON'T SAVE IT";
    const Rgb565 feedCol = v.hasFood ? palColor(Pal::INK) : palColor(Pal::INK_DIM);
    if (v.focus == LockoutPath::Feed) {
        drawRowCursor(fb, kMargin, yItems, palColor(Pal::ACCENT));
        drawText(fb, kMargin + 10, yItems, feedLine,
                 v.hasFood ? palColor(Pal::ACCENT) : feedCol);
        drawText(fb, kMargin + 10, yPay, payLine, payCol);
    } else {
        drawText(fb, kMargin + 10, yItems, feedLine, feedCol);
        drawRowCursor(fb, kMargin, yPay, palColor(Pal::ACCENT));
        drawText(fb, kMargin + 10, yPay, payLine,
                 v.canPay ? palColor(Pal::ACCENT) : palColor(Pal::INK_DIM));
    }

    // UI_HINT_BAND: C is disabled, so the deviation must be surfaced; and A is the
    // only way to the second row, so it is named too.
    drawCenteredText(fb, 200, "A SWITCH  B DO", palColor(Pal::INK_DIM));
}

}  // namespace mal
