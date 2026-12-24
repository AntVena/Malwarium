#include "core/ui/walk_screens.h"

#include <cstdio>

#include "core/render/absorb.h"
#include "core/render/canvas.h"
#include "core/render/font.h"
#include "core/render/framebuffer.h"
#include "core/render/palette.h"
#include "core/render/sprite.h"
#include "core/ui/layout.h"
#include "core/ui/widgets.h"
#include "generated/assets.h"
#include "tunables.h"

namespace mal {

// Explore-mode idle badge: a thin status line under the top track. A
// pulsing cursor + "EXPL <label>" (the armed sub-area) on the left, and on the right the
// mode's own field: "WINS n/N" or "NEXT IN n" (fractions/counts), "BOSS READY" (a tag).
// Dual-coded (glyph + text + fraction), so the running state, which sub-area, and the
// streak all read in grayscale. Drawn over the idle habitat while explore-mode is
// active.
void drawExploreBadge(Framebuffer& fb, const char* label, int count, int countMax,
                      ExploreBadgeMode mode) {
    const int y = kLivingTop + 4;
    drawRowCursor(fb, kMargin, y, palColor(Pal::ACCENT));
    char left[28];
    std::snprintf(left, sizeof(left), "EXPL %s", label ? label : "");
    drawText(fb, kMargin + 12, y, left, palColor(Pal::INK));
    // Right field, dual-coded (a distinct WORD per mode so it reads in grayscale).
    char right[16];
    Rgb565 rc = palColor(Pal::INK_DIM);
    switch (mode) {
        case ExploreBadgeMode::BossReady:
            std::snprintf(right, sizeof(right), "BOSS READY");
            rc = palColor(Pal::ACCENT); break;
        case ExploreBadgeMode::Farming:
            // count = Bandwidth remaining, countMax = pool. Full loot while it
            // lasts ("FARM n/N", CALM); once depleted the decay applies
            // ("FARM LOW", WARN). Dual-coded: distinct WORD + a fraction/absence.
            if (count > 0) {
                std::snprintf(right, sizeof(right), "FARM %d/%d", count, countMax);
                rc = palColor(Pal::CALM);
            } else {
                std::snprintf(right, sizeof(right), "FARM LOW");
                rc = palColor(Pal::WARN);
            }
            break;
        case ExploreBadgeMode::AutoNext: {
            // count = the streak, countMax = the target auto-progress steps at, so the
            // field counts DOWN to the next rung instead of up toward a boss this
            // cleared sub-area no longer has. Zero is drawn as a word rather than
            // "NEXT IN 0": the step happens on the next hand-back to the walk, so the
            // number is already spent by the time it would read.
            const int remain = countMax - count;
            if (remain > 0) std::snprintf(right, sizeof(right), "NEXT IN %d", remain);
            else            std::snprintf(right, sizeof(right), "NEXT NOW");
            rc = palColor(Pal::ACCENT);
            break;
        }
        case ExploreBadgeMode::Depth:
            std::snprintf(right, sizeof(right), "DEPTH %d", count);
            rc = palColor(Pal::ACCENT); break;
        case ExploreBadgeMode::Wins:
        default:
            std::snprintf(right, sizeof(right), "WINS %d/%d", count, countMax); break;
    }
    drawTextRight(fb, y, right, rc);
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
        "NETWORK PING", "SHORTCUT", "AUTO-PROGRESS", "SINKHOLES", "SOUND", "STOP EXPLORE"};
    if (row == ExploreControlRow::AutoProgress && v.autoRow == ExploreAutoRow::Redive)
        return "AUTO-REDIVE";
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

// The footer, under a rule: what this rung is actually paying. Below the rows and
// outside the cursor's reach, because it is a reading and not a thing to press:
// the same separation the panel's title keeps above them. 100% is the flat base a
// level-matched wild pays; under it the pet has outgrown the rung (WARN), over it
// the walk is punching up or a bonus is live (CALM). Dual-coded: the percentage is
// the channel, colour only the emphasis.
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

// Explore-control overlay: the A+C chord opens this short list over the habitat.
// Network Ping (force the next step) · Warp (if a key is held) · the AUTO-PROGRESS and
// SOUND switches · Stop. Standard A/B/C returns, spelled out (grayscale-safe). A bordered
// PAPER panel (TRACK outline via a 2px inset) centered over the living area.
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

// The scale an encounter's difficulty is counted against.
constexpr int kEncounterPips = 3;

void drawEncounterIntro(Framebuffer& fb, const EncounterIntroView& v) {
    const SpriteData* enemySprite = v.enemySprite;
    const int choice = v.choice;
    drawHeaderBand(fb, "WILD MALBEAST", nullptr, palColor(Pal::INK_DIM),
                   palColor(Pal::WARN));

    if (enemySprite) {
        const int frame = idleFrame(*enemySprite, v.beat);
        const int w = enemySprite->frameW * kScaleNum / kScaleDen;
        const int h = enemySprite->h * kScaleNum / kScaleDen;
        const int x = (kActiveW - w) / 2;
        const int y = 96 - h;
        // Turned the way the RIGHT-hand combat seat will hold it (ui/combat_screen.cpp),
        // which is the seat every wild takes: the creature the player is sizing up here
        // is the one they are about to face, and it should not turn round between the two
        // screens. Centred rather than seated, so the mirror is the whole of the change.
        drawSpriteUpscaled(fb, {*enemySprite, frame, x, y, kScaleNum, kScaleDen, /*row=*/0,
                            spriteMirrorToFace(*enemySprite, Facing::Left)});
    }
    drawText(fb, kMargin, 100, v.enemyName, palColor(Pal::INK));
    char lvBuf[8];
    std::snprintf(lvBuf, sizeof(lvBuf), "Lv %d", v.level);
    drawTextRight(fb, 100, lvBuf, palColor(Pal::INK_DIM));
    drawDifficultyPips(fb, kMargin, 114, v.diffPips, kEncounterPips);

    const char* options[3] = {"FIGHT", "FLEE", v.bypassName};
    const int n = v.bypassName ? 3 : 2;
    const int top = 140, rowH = 18;
    for (int i = 0; i < n; ++i) {
        const int y = top + i * rowH;
        if (i == choice) drawRowCursor(fb, 8, y, palColor(Pal::ACCENT));
        drawText(fb, 20, y, options[i],
                 i == choice ? palColor(Pal::ACCENT) : palColor(Pal::INK));
    }

    // C answers the encounter rather than leaving it, so the band names the answer.
    const char* hint = "A SWITCH  B DO  C FLEE";
    drawHintBand(fb, hint);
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

    // The three lines stack immediately under the header rule so the whole lower half
    // of the canvas belongs to the pet and the glyph it is working on. The
    // real-network-discovery beat (new / familiar / home-turf / empty-queue) is an
    // independent line from the guardian/cache/friendly one, drawn only when
    // resolveNetworkDiscovery() actually set it.
    // The discovery line carries a real SSID, so it is the one that can outrun the
    // canvas: it scrolls inside the margins rather than being centred off both edges.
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
