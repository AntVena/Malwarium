#include "core/ui/walk_screens.h"

#include <cstdio>

#include "core/render/absorb.h"
#include "core/render/canvas.h"
#include "core/render/font.h"
#include "core/render/framebuffer.h"
#include "core/render/palette.h"
#include "core/render/sprite.h"
#include "core/ui/layout.h"
#include "core/ui/button_hints.h"
#include "core/ui/gauges.h"
#include "core/ui/widgets.h"
#include "generated/assets.h"
#include "tunables.h"

namespace mal {

void drawExploreBadge(Framebuffer& fb, const char* label, const ExploreBadge& badge) {
    const int y = kLivingTop + 4;
    char left[28];
    std::snprintf(left, sizeof(left), "EXPL %s", label ? label : "");
    drawText(fb, kMargin, y, left, palColor(Pal::INK));
    char right[16];
    Pal ink = Pal::ACCENT;
    switch (badge.mode) {
        case ExploreBadgeMode::Wins:
            std::snprintf(right, sizeof(right), "WINS %d/%d", badge.count, badge.of);
            ink = Pal::INK_DIM;
            break;
        case ExploreBadgeMode::BossReady:
            std::snprintf(right, sizeof(right), "BOSS READY");
            break;
        case ExploreBadgeMode::AutoNext:
            if (badge.count > 0)
                std::snprintf(right, sizeof(right), "NEXT IN %d", badge.count);
            else
                std::snprintf(right, sizeof(right), "NEXT NOW");
            break;
        case ExploreBadgeMode::Farming:
            if (badge.count > 0) {
                std::snprintf(right, sizeof(right), "FARM %d/%d", badge.count, badge.of);
                ink = Pal::CALM;
            } else {
                std::snprintf(right, sizeof(right), "FARM LOW");
                ink = Pal::WARN;
            }
            break;
        case ExploreBadgeMode::Depth:
            std::snprintf(right, sizeof(right), "DEPTH %d", badge.count);
            break;
    }
    drawTextRight(fb, y, right, palColor(ink));
}

namespace {

constexpr int kControlW = 184, kControlH = 178;
constexpr int kControlX = (kActiveW - kControlW) / 2, kControlY = (kActiveH - kControlH) / 2;

// A row's right field: a WORD, since nothing here is carried by colour alone.
struct ControlState {
    char text[16] = {};
    Pal ink = Pal::INK_DIM;
};
ControlState controlWord(const char* text, bool on) {
    ControlState s;
    std::snprintf(s.text, sizeof(s.text), "%s", text);
    if (on) s.ink = Pal::ACCENT;
    return s;
}

// The mode's ON/OFF, or WARP's reason for being inert.
ControlState controlState(ExploreControlRow row, const ExploreControlView& v) {
    switch (row) {
        case ExploreControlRow::Sinkhole: {
            if (!v.sinkholeOn) return controlWord("OFF", false);
            if (v.sinkholesHeld == 0) return controlWord("ON - NONE", false);
            char held[16];
            std::snprintf(held, sizeof(held), "ON X%d", v.sinkholesHeld);
            return controlWord(held, true);
        }
        case ExploreControlRow::AutoProgress: return controlWord(v.autoOn ? "ON" : "OFF", v.autoOn);
        case ExploreControlRow::Sound:
            return controlWord(v.sound == ExploreSound::OffInCfg ? "OFF IN CFG"
                               : v.sound == ExploreSound::On     ? "ON"
                                                                 : "MUTED",
                               v.sound == ExploreSound::On);
        case ExploreControlRow::Warp: return controlWord(v.hasWarpKey ? "" : "NO KEY", false);
        default: return {};
    }
}

const char* controlLabel(ExploreControlRow row, const ExploreControlView& v) {
    static const char* kLabels[kExploreControlRows] = {
        "NETWORK PING", "SHORTCUT", "", "SINKHOLES", "SOUND", "STOP EXPLORE"};
    if (row == ExploreControlRow::AutoProgress) return v.autoLabel;
    return kLabels[static_cast<int>(row)];
}

// One row per action, cursor-highlighted: the same filled-track + caret idiom every other
// list uses, so it reads in grayscale. WARP with no key held stays on the list rather than
// being skipped: the row is what says the action exists at all, and its reason is spelled
// out beside it.
void drawControlRows(Framebuffer& fb, const ExploreControlView& v) {
    constexpr int kTop = kControlY + 28, kPitch = 18;
    for (int i = 0; i < kExploreControlRows; ++i) {
        const auto row = static_cast<ExploreControlRow>(i);
        const int y = kTop + i * kPitch;
        if (i == v.cursor) {
            fb.fillRect(kControlX + 6, y - 3, kControlW - 12, kPitch - 2, palColor(Pal::TRACK));
            drawRowCursor(fb, kControlX + 8, y, palColor(Pal::ACCENT));
        }
        const bool inert = row == ExploreControlRow::Warp && !v.hasWarpKey;
        drawText(fb, kControlX + 20, y, controlLabel(row, v),
                 palColor(inert ? Pal::INK_DIM : Pal::INK));
        const ControlState state = controlState(row, v);
        drawText(fb, kControlX + kControlW - 10 - textWidth(state.text), y, state.text,
                 palColor(state.ink));
    }
}

// The footer, under a rule and out of the cursor's reach, since it is a reading: what this rung
// pays. 100% is what a level-matched wild pays. Under it the pet has outgrown the rung (WARN), and
// over it the walk is punching up or a bonus is live (CALM).
void drawControlYield(Framebuffer& fb, int xpEfficiencyPct) {
    const int footY = kControlY + kControlH - 32;
    fb.fillRect(kControlX + 8, footY - 8, kControlW - 16, 1, palColor(Pal::TRACK));
    drawText(fb, kControlX + 10, footY, "XP / WIN", palColor(Pal::INK_DIM));
    char eff[12];
    std::snprintf(eff, sizeof(eff), "%d%%", xpEfficiencyPct);
    const Rgb565 ec = xpEfficiencyPct < 100 ? palColor(Pal::WARN)
                    : xpEfficiencyPct > 100 ? palColor(Pal::CALM)
                                            : palColor(Pal::INK);
    drawText(fb, kControlX + kControlW - 10 - textWidth(eff), footY, eff, ec);
}

}  // namespace

// The A+C list over the habitat: a bordered PAPER panel, centred in the living area.
void drawExploreControl(Framebuffer& fb, const ExploreControlView& v) {
    fb.fillRect(kControlX - 2, kControlY - 2, kControlW + 4, kControlH + 4, palColor(Pal::TRACK));
    fb.fillRect(kControlX, kControlY, kControlW, kControlH, palColor(Pal::PAPER));
    drawText(fb, kControlX + 10, kControlY + 8, "EXPLORE", palColor(Pal::INK));
    fb.fillRect(kControlX + 8, kControlY + 22, kControlW - 16, 1, palColor(Pal::TRACK));

    drawControlRows(fb, v);
    drawControlYield(fb, v.xpEfficiencyPct);
    drawButtonHintCentered(fb, kControlY + kControlH - 14, "A NEXT  B DO  C BACK",
                           palColor(Pal::INK_DIM));
}

namespace {
// The absorb stage: where the pet stands. The dissolve finishes well inside
// kExploreRevealHoldBeats, so the pet is standing with its afterglow when the screen
// auto-continues.
constexpr int kWifiStageCy = 140;

// How much of the glyph each discovery takes. A nibble is deliberately well short of
// half: the network has to still be recognisably standing there afterwards, because
// "some of it" is the whole reading.
constexpr uint8_t kWifiNibbleBite = 96;

uint8_t wifiAbsorbBite(WifiAbsorb a) {
    switch (a) {
        case WifiAbsorb::Whole: return 255;
        case WifiAbsorb::Nibble: return kWifiNibbleBite;
        case WifiAbsorb::Untouched: return 0;
        case WifiAbsorb::None: break;
    }
    return 0;
}
}  // namespace

void drawWifiEvent(Framebuffer& fb, const WifiEventView& v) {
    drawHeaderBand(fb, v.sectorName);

    // The three lines stack under the header rule, so the lower half belongs to the pet and the
    // glyph. The discovery line is drawn only when there was one, and scrolls, since it carries a
    // real SSID.
    if (v.discoveryLine && v.discoveryLine[0])
        drawTextMarquee(fb, {kMargin, 32, kActiveW - 2 * kMargin},
                        {v.discoveryLine, palColor(Pal::INK_DIM)}, v.beat, Overflow::Scroll);

    if (v.banner && v.banner[0])
        drawTextCentered(fb, 50, v.banner, palColor(Pal::ACCENT));
    if (v.outcomeLine && v.outcomeLine[0])
        drawTextCentered(fb, 68, v.outcomeLine, palColor(Pal::INK_DIM));

    // The pet, and the network going into it. WifiAbsorb::None had nothing queued to
    // find, so there is no glyph to draw at all: the pet just stands there, which is
    // exactly what "WANTS NEW NETWORKS..." means.
    const AbsorbPhase phase = absorbPhase(v.fxBeat, kAbsorbLeadBeats, kAbsorbBeats,
                                          wifiAbsorbBite(v.absorb));
    drawPetAbsorbing(fb, {v.pet, kActiveW / 2, kWifiStageCy},
                     {v.absorb == WifiAbsorb::None ? nullptr : &ASSET_ICON_EVENT_WIFI,
                      palColor(Pal::ACCENT)},
                     phase, v.beat);

    const char* hint = "B CONTINUE";
    drawHintBand(fb, hint);
}

void drawWarpPicker(Framebuffer& fb, const WarpPickerRow* rows, int rowCount, int cursor) {
    drawHeaderBand(fb, "SHORTCUT TO...");
    // Two lines a row, both inside the selection fill: the destination over the key it
    // spends, the shape EXPL's rows use.
    constexpr int kNameDy = 5;
    constexpr int kKeyDy = kNameDy + kFontH + 4;
    for (int i = 0; i < rowCount; ++i) {
        const WarpPickerRow& r = rows[i];
        const int y = kRowTop + i * kRowH;
        if (i == cursor) drawRowSelection(fb, y, kRowH);
        drawLabelValue(fb, 24, y + kNameDy,
                       {r.name, palColor(r.held ? Pal::INK : Pal::INK_DIM)},
                       {r.kind, palColor(r.held ? Pal::ACCENT : Pal::INK_DIM)}, 0,
                       Overflow::Clip);
        char key[40];
        std::snprintf(key, sizeof(key), "%s %s", r.held ? "SPENDS" : "NO", r.keyName);
        drawTextMarquee(fb, {24, y + kKeyDy, kActiveW - kMargin - 24},
                        {key, palColor(Pal::INK_DIM)}, 0, Overflow::Clip);
    }
    drawHintBand(fb, "A NEXT  B GO  C BACK");
}

// Post-encounter status readout: a brief, informational-only
// overlay. No decision, so the hint band spells out the one break from the
// standard A/B/C contract (ANY button dismisses, not just B/C).
void drawPostEncounter(Framebuffer& fb, const PostEncounterView& v) {
    drawHeaderBand(fb, "STATUS");

    // Bandwidth line: current/max + this encounter's delta, dual-coded by the
    // explicit signed number, except when there was nothing left to spend
    // (bwBefore == 0), where a "+0"/"-0" delta would misleadingly read as "no
    // change happened" instead of "nothing to spend" (feedback intent).
    char bwLine[32];
    if (v.bwBefore <= 0) {
        std::snprintf(bwLine, sizeof(bwLine), "BANDWIDTH %d/%d  LOW", v.bwAfter, v.bwMax);
        drawText(fb, kMargin, 60, bwLine, palColor(Pal::WARN));
    } else {
        std::snprintf(bwLine, sizeof(bwLine), "BANDWIDTH %d/%d  %+d", v.bwAfter, v.bwMax,
                     v.bwAfter - v.bwBefore);
        drawText(fb, kMargin, 60, bwLine, palColor(Pal::INK));
    }

    // Fragmentation line: omitted entirely when frag wasn't in play this
    // encounter (None). A distinct WORD (not colour alone) carries SHIELDED vs
    // the rise amount.
    if (v.fragState != PostEncounterFragState::None) {
        char fragLine[24];
        if (v.fragState == PostEncounterFragState::Shielded) {
            std::snprintf(fragLine, sizeof(fragLine), "FRAG SHIELDED");
            drawText(fb, kMargin, 80, fragLine, palColor(Pal::CALM));
        } else {
            std::snprintf(fragLine, sizeof(fragLine), "FRAG +%d", v.fragDelta);
            drawText(fb, kMargin, 80, fragLine, palColor(Pal::HOT));
        }
    }

    // Level-up line: naming the stat a fight's XP raised so growth isn't
    // silent. A gain is good news → the CALM zone; the stat WORD + "+n" carry the
    // read without colour. Sits below the frag row (which tops out at y=80).
    if (v.levelLine && v.levelLine[0])
        drawText(fb, kMargin, 100, v.levelLine, palColor(Pal::CALM));

    const char* hint = "ANY BUTTON";
    drawHintBand(fb, hint);
}

}  // namespace mal
