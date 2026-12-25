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

AchPlateCopy achPlateCopy(const AchievementDef& d, const EggLineDef* eggLine, int count,
                          const ContentRegistry& reg) {
    AchPlateCopy c;
    // The one announcement that is not just news: an unlock that put a NEW KIND OF EGG
    // in the hatch menu. It gets the held plate (a different colour, its own copy, and
    // no deadline), because it is the only banner with an instruction in it, and a
    // three-second window is no way to deliver one.
    c.held = eggLine && count == 1;
    c.kicker = c.held ? "NEW EGG LINE" : "ACHIEVEMENT";

    // A burst says how many first and names one of them, so a long back-catalogue drop
    // still tells the player something specific about what they got.
    if (count > 1)
        std::snprintf(c.name, sizeof(c.name), "%d UNLOCKED", count);
    else if (c.held)
        // The LINE, not the achievement that earned it: "Hash Collision" is the thing
        // they just did, and "Metamorphic" is the thing they can now do about it. Only
        // one of those belongs on a banner whose whole job is to point at the hatch.
        std::snprintf(c.name, sizeof(c.name), "%s", eggLine->displayName);
    else
        std::snprintf(c.name, sizeof(c.name), "%s", d.displayName);

    // The third line is the reward, so the player knows a Commendation Cache is
    // waiting in the VAULT.
    int rewardBits = 0;
    const char* rewardItem = nullptr;
    for (const AchievementReward& r : d.rewards) {
        if (r.kind == AchievementReward::Kind::Bits) rewardBits += r.magnitude;
        else if (r.kind == AchievementReward::Kind::Item && r.id)
            if (const ItemDef* it = reg.item(r.id)) rewardItem = it->displayName;
    }
    if (c.held)
        // A held plate says where to go and how to dismiss it. The rewards are still
        // paid; they are simply not what this banner is for.
        std::snprintf(c.reward, sizeof(c.reward), "ARCH > NEW EGG - ANY KEY");
    else if (count > 1)
        std::snprintf(c.reward, sizeof(c.reward), "%s +MORE", d.displayName);
    else if (rewardItem && rewardBits > 0) {
        // Two rewards on one line is the only combination too wide for the plate:
        // "+400 BITS + COMMENDATION CACHE" is 30 characters against a 28-character
        // canvas. The currency abbreviates to the B the shop prices already use, which
        // buys back the three characters the pair needs.
        std::snprintf(c.reward, sizeof(c.reward), "+%d BITS + %s", rewardBits, rewardItem);
        if (textWidth(c.reward) > kActiveW)
            std::snprintf(c.reward, sizeof(c.reward), "+%d B + %s", rewardBits, rewardItem);
    } else if (rewardItem)
        std::snprintf(c.reward, sizeof(c.reward), "+%s", rewardItem);
    else if (rewardBits > 0)
        std::snprintf(c.reward, sizeof(c.reward), "+%d BITS", rewardBits);
    return c;
}

namespace {
// A line on the plate, which is full-bleed: centred over the whole canvas while it fits,
// pulled in to the margins to scroll once it doesn't.
constexpr int kPlateScrollW = kActiveW - 2 * kMargin;
bool plateLineFits(const char* s) { return textWidth(s) <= kActiveW; }
int plateLineBeats(const char* s) {
    return marqueeCycleBeats(plateLineFits(s) ? "" : s, kPlateScrollW);
}
}  // namespace

uint32_t achPlateDwellMs(const AchPlateCopy& c) {
    // ONE FULL MARQUEE CYCLE of the longest line. A line that
    // fits is two holds (read the head, read the tail, at the marquee's own rate), and one
    // that travels is those two holds plus the travel between them. The time comes from
    // the COPY, so a long name cannot leave mid-word, and nobody has to guess a constant
    // that suits every name in the table. The lines appear once the plate is open, so
    // their time starts there.
    const int beats = kAchPlateOpenBeats +
                      std::max(plateLineBeats(c.name), plateLineBeats(c.reward));
    return static_cast<uint32_t>(beats) * kHeartbeatMs;
}

void drawAchPlate(Framebuffer& fb, const AchPlateCopy& copy, int age) {
    // The band sits in the gap between two things it must not cover: the idle status
    // slots along the top of the living area (SD top-left, hunger top-right, the capture
    // badge under it. Reserved out to kLivingTop+40, and gated as such), and the pet
    // itself, which is anchored down on the shelf. Centring it would put the plate over
    // the pet's face for the whole announcement.
    // Three lines at font pitch, no more: the band has to fit the gap between the
    // reserved status slots above and the pet's crown below, and a taller plate would
    // have to cover one of them.
    const int bandY = kLivingTop + 42;
    const int bandH = 38;
    // The held plate inverts: a light NOTICE_HOLD ground with PAPER text on it, against
    // the ordinary banner's dark TRACK with INK text. The two plates differ in value as
    // well as hue, so a held one is recognisable in grayscale before a word of it is
    // read.
    const bool held = copy.held;
    const Rgb565 plate = held ? palColor(Pal::NOTICE_HOLD) : palColor(Pal::TRACK);
    const Rgb565 body = held ? palColor(Pal::PAPER) : palColor(Pal::INK);
    const Rgb565 quiet = held ? palColor(Pal::PAPER) : palColor(Pal::INK_DIM);

    // ARRIVAL. The plate opens from its own centre line over its first beats, so
    // the announcement ENTERS rather than replacing a frame of habitat between two
    // repaints. Shape only, which is the same reason the plate is a plate: a wipe reads
    // at a glance in grayscale, where a fade is only a value the eye has nothing to
    // compare against. Held plates open too: the instruction can wait three beats.
    const bool opening = age >= 0 && age < kAchPlateOpenBeats;
    const int open = opening ? bandH * (age + 1) / (kAchPlateOpenBeats + 1) : bandH;
    const int drawH = open < 2 ? 2 : open;            // never thinner than its own rules
    const int drawY = bandY + (bandH - drawH) / 2;
    fb.fillRect(0, drawY, kActiveW, drawH, plate);
    // A 1px lid and sill: the band has to read as a plate laid over the habitat rather
    // than a hole in it, and an edge is the only cue that survives desaturation.
    fb.fillRect(0, drawY, kActiveW, 1, quiet);
    fb.fillRect(0, drawY + drawH - 1, kActiveW, 1, quiet);
    if (drawH < bandH) return;                        // still opening: the plate alone

    // Every line on this plate is content (an achievement name, an egg line, an item),
    // so none can be centred and left to run: a name wider than the canvas would be
    // cut at both ends and look like a rendering fault (plateLineFits). The marquee is
    // driven from the banner's OWN age rather than the free-running beat, so every
    // announcement starts its travel at the same place: on the shared clock a long
    // name could arrive already halfway past.
    const int age0 = age - kAchPlateOpenBeats;
    auto plateLine = [&](int ly, const char* s, Rgb565 col) {
        if (plateLineFits(s)) drawTextCentered(fb, ly, s, col);
        else drawTextMarquee(fb, {kMargin, ly, kPlateScrollW}, {s, col}, age0, Overflow::Scroll);
    };

    // The kicker pulses between its two inks for its first beats to draw the eye. The
    // step is in value, so it survives the grayscale gate.
    const bool flash = age0 < 4 && ((age0 / 2) % 2 == 0);
    plateLine(bandY + 5, copy.kicker, flash ? body : quiet);
    plateLine(bandY + 15, copy.name, body);
    if (copy.reward[0])
        plateLine(bandY + 25, copy.reward, held ? body : palColor(Pal::CALM));
}

}  // namespace mal
