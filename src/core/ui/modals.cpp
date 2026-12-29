#include "core/ui/modals.h"

#include <algorithm>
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
#include "core/ui/button_hints.h"
#include "core/ui/gauges.h"
#include "core/ui/widgets.h"

namespace mal {

namespace {

// The heartbeat the bite's dissolve, paced on the faster FX clock, has landed by.
constexpr int kSwallowBeat = kAbsorbTotalBeats * kFxAnimMs / kHeartbeatMs;

PlacedSprite petCentred(const SpriteData& pet, int beat, int cy) {
    const int w = pet.frameW * kScaleNum / kScaleDen, h = pet.h * kScaleNum / kScaleDen;
    return {pet, idleFrame(pet, beat), (kActiveW - w) / 2, cy - h / 2, kScaleNum, kScaleDen};
}

void drawPetCentered(Framebuffer& fb, const SpriteData* pet, int beat, int cy) {
    if (pet) drawSpriteUpscaled(fb, petCentred(*pet, beat, cy));
}

// One vitals gauge on the feeding modal. `dir` is which way the food moved it, and `good` whether
// that was in the pet's favour: down for Fragmentation, up for the rest.
struct FeedGaugeRow {
    const char* label;
    int value;
    Zone zone;
    GaugeInk ink;
    int dir;
    bool good;
};

// Whether the food is about this stat. How far it moved comes off the before and after, since it
// may have met a cap.
bool feedTargets(const ItemDef& d, ItemEffect::Kind k) {
    for (const ItemEffect& e : d.effects)
        if (e.kind == k && e.magnitude != 0) return true;
    return false;
}

// Fill `out` (capacity 3) with a row per stat this food touched, and return how many.
int buildFeedGaugeRows(const ItemDef& d, const PetModel& m, const FeedVitals& b,
                       FeedGaugeRow* out) {
    auto dir = [](int before, int now) { return now > before ? 1 : (now < before ? -1 : 0); };
    int n = 0;
    if (feedTargets(d, ItemEffect::Kind::Hunger)) {
        const int dv = dir(b.hunger, m.hunger());
        out[n++] = {"FED", m.hunger(), m.hungerZone(), GaugeInk::Zone, dv, dv > 0};
    }
    if (feedTargets(d, ItemEffect::Kind::Frag)) {
        const int dv = dir(b.frag, m.fragmentation());
        out[n++] = {"FRAG", m.fragmentation(), m.fragZone(), GaugeInk::FragRamp, dv, dv < 0};
    }
    // Null Noodles pull TOWARD 50%, up or down.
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
        drawTextCentered(fb, 16, "EVOLVING", palColor(Pal::INK));
        if (v.phase == EvolvePhase::Flash) {
            // FX_EVO_FLASH: a bright block masks the morph.
            fb.fillRect(kMargin, 40, kActiveW - 2 * kMargin, 110, palColor(Pal::ACCENT));
        } else {
            drawPetCentered(fb, v.from, v.beat, 96);
        }
        return;
    }

    // Reveal: the new sprite, its name, and the stage indicator advanced.
    drawPetCentered(fb, v.to, v.beat, 78);
    drawTextCentered(fb, 126, v.toName, palColor(Pal::INK));
    drawStageIndicator(fb, (kActiveW - 130) / 2, 146, 130, v.toStage);
    if (v.pathLine) drawTextCentered(fb, 166, v.pathLine, palColor(Pal::INK_DIM));
    if (v.slotLine) drawTextCentered(fb, 180, v.slotLine, palColor(Pal::ACCENT));

    drawButtonHintCentered(fb, 200, "B CONTINUE", palColor(Pal::INK_DIM));
}

void drawCSFModal(Framebuffer& fb, const SpriteData* pet, CsfPhase phase, int beat) {
    fb.clear(palColor(Pal::PAPER));

    drawTextCentered(fb, 14, "CRITICAL SYSTEM FAILURE", palColor(Pal::INK));
    fb.fillRect(kMargin, 30, kActiveW - 2 * kMargin, 1, palColor(Pal::HOT));

    // The pet under FX_CRITICAL_FAIL's glitch bands, which jump on every heartbeat.
    drawPetCentered(fb, pet, beat, 96);
    for (int i = 0; i < 6; ++i) {
        const int gy = 58 + i * 13;
        const int gx = kMargin + ((beat * 5 + i * 11) % 48);
        const int gw = 70 + ((beat * 3 + i * 17) % 70);
        fb.fillRect(gx, gy, gw, 3, palColor(Pal::HOT));
    }

    drawTextCentered(fb, 150, "SPECIMEN LOST.", palColor(Pal::INK));
    drawTextCentered(fb, 164, "ARCHIVED AS CORRUPTED.", palColor(Pal::INK_DIM));

    drawButtonHintCentered(fb, 200,
                           phase == CsfPhase::Held ? "B ACKNOWLEDGE" : "SYSTEM HALTING",
                           palColor(Pal::INK_DIM));
}

int feedingHoldBeats() { return kSwallowBeat + emoteBeats(kFeedReaction); }

void drawFeedingModal(Framebuffer& fb, const PetModel& m, const FeedingView& v) {
    const ItemDef* food = v.food;
    fb.clear(palColor(Pal::PAPER));

    // The food stands whole long enough to be known, then comes apart into the pet, in its rarity's
    // colour. What it DID is the gauge rows below.
    const AbsorbPhase phase = absorbPhase(v.fxBeat, kAbsorbLeadBeats, kAbsorbBeats);
    if (v.foodIcon)
        drawPetAbsorbing(fb, {v.pet, kActiveW / 2, 80},
                         {v.foodIcon, rarityColor(food ? food->rarity : ItemDef::Rarity::Common)},
                         phase, v.beat);
    else
        drawPetCentered(fb, v.pet, v.beat, 80);
    if (v.pet)
        drawEmote(fb, kFeedReaction, v.beat - kSwallowBeat,
                  petBox(petCentred(*v.pet, v.beat, 80)));
    drawTextCentered(fb, 132, food ? food->displayName : "", palColor(Pal::INK));

    FeedGaugeRow rows[3];
    const int n = food ? buildFeedGaugeRows(*food, m, v.before, rows) : 0;

    // The rows are centred on y=168, however many there are.
    constexpr int kVitalsRowH = 22;
    const int top = 168 - (n - 1) * kVitalsRowH / 2;
    for (int i = 0; i < n; ++i) {
        const FeedGaugeRow& r = rows[i];
        const int y = top + i * kVitalsRowH;
        drawText(fb, kMargin, y, r.label, palColor(Pal::INK));
        drawGauge(fb, {70, y - 2, 110, 10}, {r.value, r.zone, r.ink, PulsePhase::Bright});
        char num[8];
        std::snprintf(num, sizeof(num), "%3d", r.value);
        drawText(fb, 188, y, num, palColor(Pal::INK));
        // Which way it moved, in a glyph as well as a colour.
        if (r.dir != 0)
            drawText(fb, 210, y, r.dir > 0 ? "+" : "-",
                     palColor(r.good ? Pal::CALM : Pal::WARN));
    }
}

void drawLockoutModal(Framebuffer& fb, const LockoutView& v) {
    fb.clear(palColor(Pal::PAPER));

    // FX_LOCKOUT_BAND.
    const bool on = pulseAt(v.beat) == PulsePhase::Bright;
    const Rgb565 band = on ? palColor(Pal::HOT) : palColor(Pal::INK_DIM);
    fb.fillRect(0, 0, kActiveW, 22, band);
    drawText(fb, kMargin, 8, "SYSTEM LOCKOUT", palColor(Pal::PAPER));
    char cd[16];
    const int left = std::max(0, v.secondsLeft);
    std::snprintf(cd, sizeof(cd), "%02d:%02d", left / 60, left % 60);
    drawTextRight(fb, 8, cd, palColor(Pal::PAPER));

    drawProgressBar(fb, {kMargin, 28, kActiveW - 2 * kMargin, 8}, v.remainFrac, palColor(Pal::HOT));

    drawPetCentered(fb, v.pet, v.beat, 90);

    // A Lockout is always hunger. For a pet already FAILING food clears the Lockout and does not
    // save it, so that says its own clock.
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

    // With no food the row still opens ITEMS, and says where food comes from: the walk.
    const char* feedLine = !v.hasFood    ? "NO FOOD - FIND IN EXPL"
                           : !failing     ? "FEED IT"
                           : v.yubiReady ? "FEED THE YUBI-COOKIE"
                                         : "FEED - WON'T SAVE IT";
    char payLine[20];
    std::snprintf(payLine, sizeof(payLine), "PAY %d BITS", v.bitsCost);
    const auto choice = [&](LockoutPath path, int y, const char* line, bool open) {
        const bool focused = v.focus == path;
        if (focused) drawRowCursor(fb, kMargin, y, palColor(Pal::ACCENT));
        drawText(fb, kMargin + 10, y, line,
                 palColor(!open ? Pal::INK_DIM : focused ? Pal::ACCENT : Pal::INK));
    };
    choice(LockoutPath::Feed, 150, feedLine, v.hasFood);
    choice(LockoutPath::Pay, 166, payLine, v.canPay);

    drawButtonHintCentered(fb, 200, "A SWITCH  B DO", palColor(Pal::INK_DIM));
}

}  // namespace mal
