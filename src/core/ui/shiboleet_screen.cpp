#include "core/ui/shiboleet_screen.h"

#include "core/model/cant.h"
#include "core/render/canvas.h"
#include "core/render/font.h"
#include "core/render/framebuffer.h"
#include "core/render/palette.h"

#include <cstdio>
#include "core/ui/layout.h"
#include "core/ui/button_hints.h"
#include "core/ui/gauges.h"
#include "core/ui/widgets.h"

namespace mal {

namespace {

// The riddle board. Every top is fixed: a shorter riddle leaves air and never moves the replies,
// so a player finds them where they were last time.
constexpr int kDemeanourY = 32;
constexpr int kGreetingY = 48;
constexpr int kGreetingLines = 2;
constexpr int kRiddleTop = 76;
constexpr int kRiddleLineH = kFontH + 3;
constexpr int kReplyTop = 126;

// The riddles are authored in columns (content_riddles.h) and drawn in pixels.
constexpr int kRiddleBodyW = kRiddleBodyCols * kFontAdvance;
constexpr int kRiddleReplyIndent = kRiddleReplyIndentCols * kFontAdvance;
constexpr int kRiddleReplyW = kRiddleReplyCols * kFontAdvance;
constexpr int kReplyPitch = 19;

// The Cant strip along the foot: a cell for each letter.
constexpr int kStripCellW = kFontAdvance;
constexpr int kStripW = kCantSigils * kStripCellW;
constexpr int kStripX = (kActiveW - kStripW) / 2;
constexpr int kStripY = kActiveH - kHintBandH - 14;
constexpr int kStripH = 9;

constexpr int kClockY = kStripY - 6;

// The hail and the verdict, one layout: what is happening, the guardian, what it does and says,
// then under the rule what that means for the pet.
constexpr int kMeetBannerY = 28;
constexpr int kMeetCellY = 42;      // the swarm, kGuardianCellW x kGuardianCellH
constexpr int kMeetCellX = (kActiveW - kGuardianCellW) / 2;
constexpr int kMeetSeenY = 104;     // the gesture: plain, dim, one line
constexpr int kMeetSaidY = 116;     // what it says: the Cant, up to two lines
constexpr int kMeetLines = 2;
constexpr int kMeetRuleY = 144;
constexpr int kMeetNoteY = 152;
constexpr int kMeetNote2Y = 170;
static_assert(kMeetCellY + kGuardianCellH < kMeetSeenY,
              "the swarm's cell must clear the gesture line under it");

// ACCENT and not a wild encounter's WARN: something is talking, and this is no alarm.
void drawNameAndCount(Framebuffer& fb, const GuardianView& g) {
    char count[12];
    std::snprintf(count, sizeof(count), "%d/%d", sigilCount(g.sigils), kCantSigils);
    drawHeaderBand(fb, g.name, count, palColor(Pal::INK_DIM), palColor(Pal::ACCENT));
}

void drawCantStrip(Framebuffer& fb, uint32_t sigils) {
    for (int i = 0; i < kCantSigils; ++i) {
        const int x = kStripX + i * kStripCellW;
        const bool known = (sigils & (1u << i)) != 0;
        if (known) {
            fb.fillRect(x, kStripY, kStripCellW - 1, kStripH, palColor(Pal::ACCENT));
            const char s[2] = {static_cast<char>('A' + i), '\0'};
            drawText(fb, x, kStripY + 1, s, palColor(Pal::PAPER));
        } else {
            // No letter, not even a dim one: the pet does not half know it.
            fb.fillRect(x, kStripY + kStripH - 1, kStripCellW - 1, 1,
                        palColor(Pal::TRACK));
        }
    }
}

}  // namespace

void drawShiboleet(Framebuffer& fb, const GuardianView& g, const RiddleView& r) {
    drawNameAndCount(fb, g);
    drawTextMarquee(fb, {kMargin, kDemeanourY, kRiddleBodyW},
                    {g.demeanour, palColor(Pal::INK_DIM)}, /*beat=*/0, Overflow::Clip);
    drawTextWrapped(fb, {kMargin, kGreetingY, kRiddleBodyW, kRiddleLineH, kGreetingLines},
                    {r.greeting, palColor(Pal::INK)});
    drawTextWrapped(fb, {kMargin, kRiddleTop, kRiddleBodyW, kRiddleLineH, kRiddleBodyLines},
                    {r.riddle, palColor(Pal::INK)});

    for (int i = 0; i < kRiddleReplies; ++i) {
        const int y = kReplyTop + i * kReplyPitch;
        const bool on = (i == r.cursor);
        if (on) drawRowCursor(fb, kMargin, y, palColor(Pal::ACCENT));
        drawTextMarquee(fb, {kMargin + kRiddleReplyIndent, y, kRiddleReplyW},
                        {r.replies[i], on ? palColor(Pal::ACCENT) : palColor(Pal::INK)},
                        /*beat=*/0, Overflow::Clip);
    }

    // The time left to answer, so it empties.
    const float left = 1.0f - r.holdFrac;
    drawProgressBar(fb, {kMargin, kClockY, kActiveW - 2 * kMargin, 3}, left,
                    palColor(left < 0.25f ? Pal::WARN : Pal::INK_DIM));

    drawCantStrip(fb, g.sigils);

    // Not BACK: leaving is an answer, and the wrong one.
    drawHintBand(fb, "A SWITCH  B SPEAK  C REFUSE");
}

namespace {

// What the hail and the verdict share. `tone` is the banner's and the body's.
void drawMeetingChrome(Framebuffer& fb, const GuardianView& g, const char* banner,
                       Rgb565 tone, const char* speech) {
    drawNameAndCount(fb, g);
    drawTextCentered(fb, kMeetBannerY, banner, tone);
    if (g.swarm)
        drawSwarm(fb, *g.swarm, {kMeetCellX, kMeetCellY, kGuardianCellW, kGuardianCellH},
                  {tone, palColor(Pal::INK_DIM)});
    drawTextWrapped(fb, {kMargin, kMeetSeenY, kRiddleBodyW, kRiddleLineH, kMeetLines},
                    {g.demeanour, palColor(Pal::INK_DIM)});
    drawTextWrapped(fb, {kMargin, kMeetSaidY, kRiddleBodyW, kRiddleLineH, kMeetLines},
                    {speech, palColor(Pal::INK)});

    fb.fillRect(kMargin, kMeetRuleY, kActiveW - 2 * kMargin, 1, palColor(Pal::TRACK));
}

// In words, so a grayscale screen still says whether the pet was believed.
const char* verdictBanner(GuardianOutcome outcome) {
    switch (outcome) {
        case GuardianOutcome::Pleased:    return "IT IS SATISFIED";
        case GuardianOutcome::Displeased: return "IT IS DISPLEASED";
        case GuardianOutcome::Affront:    return "IT REFUSES TO ASK";
        case GuardianOutcome::Boon:       return "IT SPEAKS FREELY";
    }
    return "";
}

}  // namespace

void drawShiboleetHail(Framebuffer& fb, const GuardianView& g, const char* greeting,
                       int shakes) {
    const uint32_t sigils = g.sigils;
    drawMeetingChrome(fb, g, "IT SPEAKS THE CANT", palColor(Pal::ACCENT), greeting);

    // The one place the shake-for-a-sigil trade is explained.
    char line[48];
    std::snprintf(line, sizeof(line), "YOU READ %d OF %d SIGILS", sigilCount(sigils),
                  kCantSigils);
    drawTextCentered(fb, kMeetNoteY, line, palColor(Pal::INK));

    if (sigilCount(sigils) >= kCantSigils) {
        drawTextCentered(fb, kMeetNote2Y, "NOTHING LEFT TO LEARN", palColor(Pal::INK_DIM));
    } else if (shakes > 0) {
        std::snprintf(line, sizeof(line), "SHAKES %d - ONE PER SIGIL", shakes);
        drawTextCentered(fb, kMeetNote2Y, line, palColor(Pal::ACCENT));
    } else {
        drawTextCentered(fb, kMeetNote2Y, "NO SHAKE TO TRADE", palColor(Pal::INK_DIM));
    }

    drawCantStrip(fb, sigils);
    drawHintBand(fb, "B LISTEN");
}

void drawShiboleetVerdict(Framebuffer& fb, const GuardianView& g, const VerdictView& v) {
    const Rgb565 tone = palColor(v.fights ? Pal::WARN : Pal::ACCENT);
    drawMeetingChrome(fb, g, verdictBanner(v.outcome), tone, v.speech);

    drawTextCentered(fb, kMeetNoteY, v.ledger, tone);
    drawTextCentered(fb, kMeetNote2Y, v.flavor, palColor(Pal::INK));

    // A sigil this answer bought is lit here.
    drawCantStrip(fb, g.sigils);
    drawHintBand(fb, v.fights ? "B FACE IT" : "B CONTINUE");
}

}  // namespace mal
