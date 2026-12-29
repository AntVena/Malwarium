#include "core/app/game/hacker_screen.h"

#include <cstdio>

#include "tunables.h"
#include "core/app/operator.h"
#include "core/app/settings.h"
#include "core/content/content_crews.h"
#include "core/device/power_status.h"
#include "core/model/hacker_rank.h"
#include "core/render/canvas.h"
#include "core/render/font.h"
#include "core/render/framebuffer.h"
#include "core/render/palette.h"
#include "core/render/sprite.h"
#include "core/ui/carousel.h"
#include "core/ui/layout.h"
#include "core/ui/gauges.h"
#include "core/ui/widgets.h"
#include "generated/assets.h"

namespace mal {

namespace {
// The title line's indent past its ribbon (UI_TITLE_TAG, 7 wide) and a gap.
constexpr int kTitleTagW = 10;

// The operator's handle, framed like a prompt banner.
void drawHandle(Framebuffer& fb, const HackerHost& host, int y) {
    char tag[kHackerTagMax + 8];
    std::snprintf(tag, sizeof(tag), "// %s //", host.operatorRecord().hackerTag);
    drawText(fb, kMargin, y, tag, palColor(Pal::INK));
}

// The worn Title behind its ribbon.
void drawTitleLine(Framebuffer& fb, const HackerHost& host, int y) {
    const bool titled = host.operatorRecord().world.equippedTitle >= 0;
    const Rgb565 ink = palColor(titled ? Pal::ACCENT : Pal::INK_DIM);
    drawSpriteTinted(fb, ASSET_UI_TITLE_TAG, 0, kMargin, y, ink);
    drawTextMarquee(fb, {kMargin + kTitleTagW, y, kActiveW - 2 * kMargin - kTitleTagW},
                    {titled ? host.equippedTitleName() : "NO TITLE", ink}, host.screenBeat(),
                    Overflow::Scroll);
}
} // namespace

void HackerScreen::onProfile(HackerHost& host, const ButtonEvent& ev) {
    if (ev.button == Button::C) host.leaveToCarousel();
}

namespace {

void drawScanlines(Framebuffer& fb) {
    for (int y = kLivingTop; y < kLivingBottom; y += 4)
        for (int x = 0; x < kActiveW; ++x)
            fb.blendPixel(x, y, palColor(Pal::TRACK), 90);
}

// Each block of the console draws from `y` and returns the y the next one starts at.

int drawIdentity(Framebuffer& fb, const HackerHost& host, int y) {
    drawHandle(fb, host, y);
    y += kFontH + 6;

    if (const CrewDef* c = host.activeCrew())
        drawText(fb, kMargin, y, c->displayName, palColor(Pal::INK));
    else
        drawText(fb, kMargin, y, "NO CREW - SEE CREW SLOT", palColor(Pal::INK_DIM));
    y += kFontH + 4;

    drawTitleLine(fb, host, y);
    return y + kFontH + 6;
}

int drawStanding(Framebuffer& fb, const HackerHost& host, int y) {
    const Operator& op = host.operatorRecord();
    char rank[28];
    std::snprintf(rank, sizeof(rank), "RANK %d %s", op.hackerRank,
                  hackerRankTitle(op.hackerRank));
    const SpriteData& badge = ASSET_UI_RANK_BADGE;
    drawSpriteTinted(fb, badge, 0, kMargin, y, palColor(Pal::ACCENT));
    drawText(fb, kMargin + badge.frameW + 4, y + (badge.h - kFontH) / 2, rank,
             palColor(Pal::INK));
    y += badge.h + 4;
    char nets[20];
    std::snprintf(nets, sizeof(nets), "NETS %d", op.networksSeen);
    drawText(fb, kMargin, y, nets, palColor(Pal::INK_DIM));
    char shakes[20];
    std::snprintf(shakes, sizeof(shakes), "SHAKES %d", op.cant.handshakesSeen);
    drawTextRight(fb, y, shakes, palColor(Pal::INK_DIM));
    y += kFontH + 4;
    // Sightings owed a reward, which an EXPL walk pays out: a full queue says walk soon.
    char queued[24];
    std::snprintf(queued, sizeof(queued), "QUEUED %d/%d", host.networkSightings().pendingCount(),
                  kPendingNetworkQueueCap);
    drawText(fb, kMargin, y, queued,
             palColor(host.networkSightings().pendingFull() ? Pal::WARN : Pal::INK_DIM));
    return y + kFontH + 6;
}

// Absent on a board with the monitor off: an empty shell there would report a flat battery.
int drawBattery(Framebuffer& fb, const DeviceStatus& device, int y) {
    if (device.batteryLevel() < 0) return y;
    const PowerStatus& power = device.powerStatus();
    char pct[12];
    std::snprintf(pct, sizeof(pct), power.charging ? "CHG %d%%" : "%d%%", power.percent);
    const Rgb565 battColor = !power.charging && power.percent <= kBatteryLowPct
                                 ? palColor(Pal::HOT)
                                 : palColor(Pal::INK);
    const SpriteData& glyph = ASSET_ICON_SYS_BATTERY;
    drawSpriteTinted(fb, glyph, device.batteryLevel(), kMargin, y, battColor);
    drawText(fb, kMargin + glyph.frameW + 4, y + (glyph.h - kFontH) / 2, pct,
             battColor);
    return y + glyph.h + 6;
}

}  // namespace

void HackerScreen::drawHome(Framebuffer& fb, const HackerHost& host, int cursor) const {
    fb.clear(palColor(Pal::PAPER));
    drawScanlines(fb);

    int y = drawIdentity(fb, host, kLivingTop + 8);
    fb.fillRect(kMargin, y, kActiveW - 2 * kMargin, 1, palColor(Pal::TRACK));
    y = drawStanding(fb, host, y + 6);
    y = drawBattery(fb, host.deviceStatus(), y);

    const bool on = ((host.screenBeat() / 2) & 1) == 0;
    drawText(fb, kMargin, y, on ? "> _" : ">", palColor(Pal::ACCENT));

    unsigned accessibleMask = 0;
    for (int i = 0; i < kCarouselSlots; ++i)
        if (host.hackerSlotAccessible(i)) accessibleMask |= (1u << i);
    drawHackerCarousel(fb, cursor, host.settingsRecord().uiMode, accessibleMask);
}

namespace {

void drawProfileIdentity(Framebuffer& fb, const HackerHost& host) {
    drawHandle(fb, host, 28);

    // A line each: side by side, the widest pair leaves the crew five characters.
    const CrewDef* c = host.activeCrew();
    drawTextMarquee(fb, {kMargin, 44, kActiveW - 2 * kMargin},
                    {c ? c->displayName : "NO CREW",
                     c ? palColor(Pal::INK) : palColor(Pal::INK_DIM)},
                    host.screenBeat(), Overflow::Scroll);
    drawTitleLine(fb, host, 58);
    fb.fillRect(0, 68, kActiveW, 1, palColor(Pal::TRACK));
}

// The operator's standing, on a 16px pitch that the canvas has no tenth row for.
void drawProfileStanding(Framebuffer& fb, const HackerHost& host) {
    const Operator& op = host.operatorRecord();
    const auto row = [&](int y, const char* label, Pal ink, const char* format, auto... args) {
        char value[24];
        std::snprintf(value, sizeof(value), format, args...);
        drawLabelValue(fb, kMargin, y, {label, palColor(Pal::INK_DIM)}, {value, palColor(ink)},
                       host.screenBeat(), Overflow::Scroll);
    };
    row(76, "RANK", Pal::ACCENT, "R%d %s", op.hackerRank, hackerRankTitle(op.hackerRank));
    row(92, "NETS", Pal::INK, "%d", op.networksSeen);
    // Unspent over lifetime: a shake buys a sigil of the Cant (game_shiboleet.cpp).
    row(108, "SHAKES", Pal::INK, "%d/%d", op.cant.shakesUnspent(), op.cant.handshakesSeen);
    const int known = sigilCount(op.cant.sigils);
    row(124, "SIGILS",
        known == 0 ? Pal::INK_DIM : known >= kCantSigils ? Pal::ACCENT : Pal::INK, "%d/%d", known,
        kCantSigils);
    row(140, "SPECIES", Pal::INK, "%d", static_cast<int>(op.shelves.raisedCreatures.size()));
    row(156, "STEPS", Pal::INK, "%lu", static_cast<unsigned long>(op.lifetimeSteps));
    // Sightings waiting for a walk to bank them. At the cap each new one pushes the oldest out
    // unrewarded, so it warns.
    row(172, "QUEUED", host.networkSightings().pendingFull() ? Pal::WARN : Pal::INK, "%d/%d",
        host.networkSightings().pendingCount(), kPendingNetworkQueueCap);
    row(188, "BANDWIDTH", Pal::INK, "%d/%d", host.bandwidth(), host.rig().bandwidthMax());
    const float t = host.rig().bandwidthMax() > 0
                        ? static_cast<float>(host.bandwidth()) / host.rig().bandwidthMax() : 0.f;
    drawProgressBar(fb, {kMargin, 198, kActiveW - 2 * kMargin, 7}, t, palColor(Pal::ACCENT));
    drawLabelLongValue(fb, kMargin, 210, {"HOME NET", palColor(Pal::INK_DIM)},
                       {op.hasHomeNetwork() ? op.homeNetworkName : "NOT SET",
                        palColor(op.hasHomeNetwork() ? Pal::INK : Pal::INK_DIM)},
                       host.screenBeat(), Overflow::Scroll);
}

}  // namespace

void HackerScreen::drawProfile(Framebuffer& fb, const HackerHost& host) const {
    drawHeaderBand(fb, "PROFILE");
    drawProfileIdentity(fb, host);
    drawProfileStanding(fb, host);
}

}  // namespace mal
