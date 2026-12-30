#include "core/app/game/home_habitat.h"

#include <algorithm>
#include <cctype>
#include <cstring>

#include "core/render/framebuffer.h"
#include "core/render/canvas.h"
#include "core/render/dissolve.h"
#include "core/render/font.h"
#include "core/render/palette.h"
#include "core/render/shred.h"
#include "core/render/sprite.h"
#include "core/ui/widgets.h"
#include "generated/assets.h"

// habitat_feeding.cpp: what a skimming line does on the idle shelf
// (core/model/idle_feeding.h). The scraps it chases are drawn over the pet, which is
// usually larger than a scrap and would otherwise hide it the moment it arrives. Then
// the lookalike of its name on the caption row, and the login it types it into.

namespace mal {

namespace {

const SpriteData& mailSprite(MailKind k) {
    switch (k) {
        case MailKind::Address:  return ASSET_SPR_MAIL_ADDRESS;
        case MailKind::Password: return ASSET_SPR_MAIL_PASSWORD;
        case MailKind::Letter:   break;
    }
    return ASSET_SPR_MAIL_ENVELOPE;
}

// The swaps a typosquat makes, most convincing first. Never the first letter: that is
// the one a reader checks.
constexpr char kLookalikes[][2] = {
    {'O', '0'}, {'I', '1'}, {'L', 'I'}, {'E', '3'}, {'A', '4'}, {'S', '5'}, {'B', '8'},
};
constexpr int kNameMax = 24;

// A name in capitals and the letter of it a squat changes; swapAt is -1 when it has none.
struct Squat {
    char name[kNameMax];
    int swapAt = -1;
    char lookalike = '\0';
};

Squat squatOf(const char* real) {
    Squat q;
    int n = 0;
    for (; real[n] && n < kNameMax - 1; ++n)
        q.name[n] = static_cast<char>(std::toupper(static_cast<unsigned char>(real[n])));
    q.name[n] = '\0';
    for (const auto& swap : kLookalikes)
        for (int i = 1; i < n; ++i)
            if (q.name[i] == swap[0]) {
                q.swapAt = i;
                q.lookalike = swap[1];
                return q;
            }
    return q;
}

constexpr int kLoginW = 128;
constexpr int kLoginPad = 6;
constexpr int kLoginRowGap = 5;
constexpr int kLoginH = 2 * kFontH + 2 * kLoginPad + kLoginRowGap;
constexpr int kLoginTop = kLivingTop + 18;
constexpr int kDotPx = 4;
constexpr int kTearBandPx = 4;
constexpr int kTearMaxShearPx = 10;

constexpr int kLoginX = (kActiveW - kLoginW) / 2;

// The caption row: its name, and the one letter that changed, caught changing.
void drawSquatName(Framebuffer& fb, const Squat& q, bool changing) {
    const int nameW = textWidth(q.name);
    const int nx = (kActiveW - nameW) / 2;
    drawText(fb, nx, kLivingTop + 4, q.name, palColor(Pal::INK));
    if (changing && q.swapAt >= 0) {
        const char swapped[2] = {q.name[q.swapAt], '\0'};
        const int gx = nx + q.swapAt * kFontAdvance;
        fb.fillRect(gx, kLivingTop + 4, kFontAdvance, kFontH, palColor(Pal::PAPER));
        drawText(fb, gx, kLivingTop + 4, swapped, palColor(Pal::HOT));
    }
}

// Torn away: the box in bands, each knocked sideways, some gone.
void drawTornLogin(Framebuffer& fb, int beat) {
    for (int band = 0; band * kTearBandPx < kLoginH; ++band) {
        const uint32_t h = dissolveHash(band, beat);
        if (h % 3 == 0) continue;
        const int dx = static_cast<int>((h >> 4) % (2 * kTearMaxShearPx + 1)) -
                       kTearMaxShearPx;
        const int by = kLoginTop + band * kTearBandPx;
        const int bh = std::min(kTearBandPx, kLoginTop + kLoginH - by);
        fb.fillRect(kLoginX + dx, by, kLoginW, bh, palColor(Pal::PAPER));
        const Rgb565 edge = (h >> 9) & 1 ? palColor(Pal::HOT) : palColor(Pal::CALM);
        fb.fillRect(kLoginX + dx, by, 1, bh, edge);
        fb.fillRect(kLoginX + dx + kLoginW - 1, by, 1, bh, edge);
    }
}

// The name typed at the user row, then its password in dots.
void drawLoginTyping(Framebuffer& fb, const IdleFeeding& feeding, const char* name, int beat) {
    const int userY = kLoginTop + kLoginPad;
    const int passY = userY + kFontH + kLoginRowGap;
    const int fieldX = kLoginX + kLoginPad + kFontAdvance + 4;
    drawText(fb, kLoginX + kLoginPad, userY, "@", palColor(Pal::INK_DIM));
    drawText(fb, kLoginX + kLoginPad, passY, "*", palColor(Pal::INK_DIM));
    const int len = static_cast<int>(std::strlen(name));
    char typed[kNameMax];
    const int n = feeding.typed(len);
    std::memcpy(typed, name, static_cast<size_t>(n));
    typed[n] = '\0';
    const int end = drawText(fb, fieldX, userY, typed, palColor(Pal::INK));
    for (int i = 0; i < feeding.dots(); ++i)
        fb.fillRect(fieldX + i * (kDotPx + 4), passY + (kFontH - kDotPx) / 2, kDotPx, kDotPx,
                    palColor(Pal::INK));
    // The caret blinks wherever typing is happening.
    const bool user = feeding.loginStep() == LoginStep::User;
    if (beat & 1) {
        const int cx = user ? end + 1 : fieldX + feeding.dots() * (kDotPx + 4);
        fb.fillRect(cx, user ? userY : passY, 1, kFontH, palColor(Pal::INK));
    }
}

// The login, being filled in and then granted.
void drawLoginBox(Framebuffer& fb, const IdleFeeding& feeding, const char* name, int beat) {
    const bool granted = feeding.loginStep() == LoginStep::Granted;
    const Rect box = {kLoginX, kLoginTop, kLoginW, kLoginH};
    fb.fillRect(box.x, box.y, box.w, box.h, palColor(Pal::PAPER));
    strokeRect(fb, box, 1, palColor(granted ? Pal::CALM : Pal::INK_DIM));
    if (granted)
        drawTextCentered(fb, kLoginTop + (kLoginH - kFontH) / 2, "ACCESS GRANTED",
                         palColor(Pal::CALM));
    else
        drawLoginTyping(fb, feeding, name, beat);
}

}  // namespace

void HomeHabitat::drawFeedingMail(Framebuffer& fb, int beat) const {
    for (int i = 0; i < kIdleFeedLetters; ++i) {
        const Mail& m = feeding_.letter(i);
        if (m.state != MailState::Sinking && m.state != MailState::Bitten) continue;
        const SpriteData& s = mailSprite(m.kind);
        const int cx = kActiveW / 2 + logicalToActive(m.x);
        const int restsOn = kLivingBottom - logicalToActive(m.y);
        if (m.state == MailState::Bitten) {
            const uint8_t progress =
                static_cast<uint8_t>((m.biteBeat + 1) * 255 / kIdleFeedBiteBeats);
            drawShred(fb, standingAt(s, 0, cx, restsOn), palColor(Pal::INK), progress);
            continue;
        }
        // Rocking as it sinks, the way a flake does through water; still once it lands.
        const int frame = m.y == 0 ? 0 : 1 + ((beat + i) & 1);
        drawSpriteUpscaled(fb, standingAt(s, frame, cx, restsOn));
    }
}

void HomeHabitat::drawSquatLogin(Framebuffer& fb, const CreatureDef* creature, int beat) const {
    const FeedStage stage = feeding_.stage();
    if (!creature || (stage != FeedStage::Squat && stage != FeedStage::Login)) return;
    Squat q = squatOf(creature->displayName);
    const bool squatted = feeding_.squatted();
    const bool swapBeat =
        stage == FeedStage::Squat && feeding_.beatInStage() == kIdleSquatSwapBeat;
    if (squatted && q.swapAt >= 0) q.name[q.swapAt] = q.lookalike;

    drawSquatName(fb, q, swapBeat);
    if (stage != FeedStage::Login) return;

    if (feeding_.loginStep() == LoginStep::Torn) drawTornLogin(fb, beat);
    else drawLoginBox(fb, feeding_, q.name, beat);
}

}  // namespace mal
