#include "core/ui/achievement_plate.h"

#include <algorithm>
#include <cstdio>

#include "tunables.h"
#include "core/content/content_achievements.h"
#include "core/content/registry.h"
#include "core/render/canvas.h"
#include "core/render/font.h"
#include "core/render/framebuffer.h"
#include "core/render/palette.h"
#include "core/ui/carousel.h"   // kLivingTop
#include "core/ui/layout.h"
#include "core/ui/widgets.h"

namespace mal {

namespace {

// What an unlock is announced as.
enum class PlateKind { One, Burst, EggLine };

// The reward line. Two rewards at once shorten the currency when they would overrun the plate.
void writeReward(char (&out)[40], const AchievementDef& d, const ContentRegistry& reg) {
    int bits = 0;
    const ItemDef* item = nullptr;
    for (const AchievementReward& r : d.rewards) {
        if (r.kind == AchievementReward::Kind::Bits) bits += r.magnitude;
        else if (r.kind == AchievementReward::Kind::Item && r.id)
            if (const ItemDef* it = reg.item(r.id)) item = it;
    }
    if (item && bits > 0) {
        std::snprintf(out, sizeof(out), "+%d BITS + %s", bits, item->displayName);
        if (textWidth(out) > kActiveW)
            std::snprintf(out, sizeof(out), "+%d B + %s", bits, item->displayName);
    } else if (item) {
        std::snprintf(out, sizeof(out), "+%s", item->displayName);
    } else if (bits > 0) {
        std::snprintf(out, sizeof(out), "+%d BITS", bits);
    }
}

}  // namespace

AchPlateCopy achPlateCopy(const AchievementDef& d, const EggLineDef* eggLine, int count,
                          const ContentRegistry& reg) {
    const PlateKind kind = count > 1 ? PlateKind::Burst
                         : eggLine   ? PlateKind::EggLine
                                     : PlateKind::One;
    AchPlateCopy c;
    c.kicker = "ACHIEVEMENT";
    switch (kind) {
        case PlateKind::One:
            std::snprintf(c.name, sizeof(c.name), "%s", d.displayName);
            writeReward(c.reward, d, reg);
            break;
        case PlateKind::Burst:
            std::snprintf(c.name, sizeof(c.name), "%d UNLOCKED", count);
            std::snprintf(c.reward, sizeof(c.reward), "%s +MORE", d.displayName);
            break;
        case PlateKind::EggLine:
            c.held = true;
            c.kicker = "NEW EGG LINE";
            std::snprintf(c.name, sizeof(c.name), "%s", eggLine->displayName);
            std::snprintf(c.reward, sizeof(c.reward), "ARCH > NEW EGG - ANY KEY");
            break;
    }
    return c;
}

namespace {

// Full-bleed: a line is centred over the whole canvas while it fits, and pulled in to the
// margins to scroll once it doesn't.
constexpr int kPlateScrollW = kActiveW - 2 * kMargin;
bool plateLineFits(const char* s) { return textWidth(s) <= kActiveW; }
int plateLineBeats(const char* s) {
    return marqueeCycleBeats(plateLineFits(s) ? "" : s, kPlateScrollW);
}

// The band fills the gap between the idle status slots above and the pet's crown below.
constexpr int kBandY = kLivingTop + 42;
constexpr int kBandH = 38;

// The two plates differ in value as well as hue, so a held one is known in grayscale.
struct PlateInks {
    Pal plate, body, quiet, reward;
};
constexpr PlateInks kNewsInks{Pal::TRACK, Pal::INK, Pal::INK_DIM, Pal::CALM};
constexpr PlateInks kHeldInks{Pal::NOTICE_HOLD, Pal::PAPER, Pal::PAPER, Pal::PAPER};

// The band opens from its own centre line over kAchPlateOpenBeats. Returns whether it has.
bool drawBand(Framebuffer& fb, const PlateInks& inks, int age) {
    const bool opening = age >= 0 && age < kAchPlateOpenBeats;
    const int h = opening ? kBandH * (age + 1) / (kAchPlateOpenBeats + 1) : kBandH;
    const int y = kBandY + (kBandH - h) / 2;
    fb.fillRect(0, y, kActiveW, h, palColor(inks.plate));
    fb.fillRect(0, y, kActiveW, 1, palColor(inks.quiet));
    fb.fillRect(0, y + h - 1, kActiveW, 1, palColor(inks.quiet));
    return !opening;
}

}  // namespace

uint32_t achPlateDwellMs(const AchPlateCopy& c) {
    const int beats = kAchPlateOpenBeats +
                      std::max(plateLineBeats(c.name), plateLineBeats(c.reward));
    return static_cast<uint32_t>(beats) * kHeartbeatMs;
}

void drawAchPlate(Framebuffer& fb, const AchPlateCopy& copy, int age) {
    const PlateInks& inks = copy.held ? kHeldInks : kNewsInks;
    if (!drawBand(fb, inks, age)) return;

    // The marquee runs on the plate's own age, so every name starts its travel from the head.
    const int spoken = age - kAchPlateOpenBeats;
    const auto line = [&](int y, const char* s, Pal ink) {
        if (plateLineFits(s)) drawTextCentered(fb, kBandY + y, s, palColor(ink));
        else drawTextMarquee(fb, {kMargin, kBandY + y, kPlateScrollW}, {s, palColor(ink)}, spoken,
                             Overflow::Scroll);
    };
    const bool flash = spoken < 4 && (spoken / 2) % 2 == 0;
    line(5, copy.kicker, flash ? inks.body : inks.quiet);
    line(15, copy.name, inks.body);
    if (copy.reward[0]) line(25, copy.reward, inks.reward);
}

}  // namespace mal
