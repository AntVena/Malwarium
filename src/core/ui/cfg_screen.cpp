#include "core/ui/cfg_screen.h"

#include <cstdio>

#include "tunables.h"
#include "core/render/canvas.h"
#include "core/render/font.h"
#include "core/render/framebuffer.h"
#include "core/render/palette.h"
#include "core/render/sprite.h"
#include "core/ui/cfg_pickers.h"   // uiModeName
#include "core/ui/cfg_rows.h"
#include "core/ui/layout.h"
#include "core/ui/button_hints.h"
#include "core/ui/gauges.h"
#include "core/ui/widgets.h"

namespace mal {

namespace {

// A line of a read-only page. The values share a column, and are cut at the margin: RANK's grows
// without a limit.
void infoLine(Framebuffer& fb, int y, const char* key, const char* val,
              Rgb565 valColor) {
    constexpr int kValX = kMargin + 48;
    drawText(fb, kMargin, y, key, palColor(Pal::INK_DIM));
    drawTextMarquee(fb, {kValX, y, kActiveW - kMargin - kValX}, {val, valColor}, 0, Overflow::Clip);
}

// `valueOf(row)` is the row's preview, or null for none.
template <typename ValueOf>
void settingsList(Framebuffer& fb, const CfgRows& rows, int cursor, int beat, ValueOf valueOf) {
    const int scrollTop = listScrollTop(cursor, rows.n, kVisibleRows);
    for (int v = 0; v < kVisibleRows && scrollTop + v < rows.n; ++v) {
        const int i = scrollTop + v;
        drawIconRow(fb, kRowTop + v * kRowH, rowFocus(i, cursor), rows[i].icon, rows[i].label,
                    {valueOf(rows[i]), palColor(Pal::INK_DIM)}, beat);
    }
    drawScrollbar(fb, kRowTop, kVisibleRows * kRowH, rows.n, scrollTop, kVisibleRows);
}

// A row switched on is on the air, or waiting for one that ranks above it.
enum class RadioRowState : uint8_t { Off, Waiting, OnAir };

// Filled is on the air and hollow is waiting, so the two read apart in grayscale.
void drawRadioMark(Framebuffer& fb, int x, int y, RadioRowState state, Rgb565 c) {
    const bool filled = state == RadioRowState::OnAir;
    static const int kInset[7] = {2, 1, 0, 0, 0, 1, 2};
    for (int row = 0; row < 7; ++row) {
        const int x0 = x + kInset[row];
        const int w = 7 - 2 * kInset[row];
        if (filled || row == 0 || row == 6) {
            fb.fillRect(x0, y + row, w, 1, c);
        } else {  // hollow: the two rim pixels only
            fb.fillRect(x0, y + row, 1, 1, c);
            fb.fillRect(x0 + w - 1, y + row, 1, 1, c);
        }
    }
}

// A row that is ON is indented under a mark, so those competing for the radio read as a group.
// `val` is what the operator chose, and the mark is what came of it.
void radioRow(Framebuffer& fb, int y, const CfgRow& row, RowFocus focus,
              RadioRowState state, const char* val) {
    const bool on = state != RadioRowState::Off;
    const int textY = y + (kRowH - kFontH) / 2;
    if (focus == RowFocus::Focused) drawRowSelection(fb, y, kRowH);
    if (on)
        drawRadioMark(fb, 18, textY, state,
                      palColor(state == RadioRowState::OnAir ? Pal::ACCENT : Pal::INK));
    drawText(fb, on ? 32 : 18, textY, row.label, palColor(Pal::INK));
    drawTextRight(fb, textY, val, palColor(on ? Pal::INK : Pal::INK_DIM));
}

} // namespace

void drawCfgList(Framebuffer& fb, int cursor, const char* hackerTag,
                 const char* equippedTitle, RadioOwner radioOwner, int beat) {
    drawHeaderBand(fb, "CFG");
    settingsList(fb, cfgRows(), cursor, beat, [&](const CfgRow& row) -> const char* {
        switch (row.target) {
            case CfgScreen::HackerTag: return hackerTag;
            case CfgScreen::Titles: return equippedTitle;
            case CfgScreen::Radio: return radioOwnerName(radioOwner);
            default: return nullptr;
        }
    });
    drawHintBand(fb, "A NEXT  B OPEN  C BACK");
}

namespace {

// TRAVEL MODE and FORMAT SD are actions, with no value.
const char* deviceRowValue(CfgScreen target, const CfgDeviceView& v, const char* brightBuf,
                           const char* volumeBuf) {
    switch (target) {
        case CfgScreen::UiMode: return uiModeName(v.uiMode);
        case CfgScreen::CareAlerts: return v.careAlerts ? "ON" : "OFF";
        case CfgScreen::Brightness: return brightBuf;
        case CfgScreen::Sound: return soundModeName(v.soundMode);
        case CfgScreen::Volume: return volumeBuf;
        case CfgScreen::Theme: return v.theme;
        case CfgScreen::Background: return v.background;
        default: return nullptr;
    }
}

}  // namespace

void drawCfgDevice(Framebuffer& fb, const CfgDeviceView& v) {
    drawHeaderBand(fb, "DEVICE");
    const CfgRows rows = cfgGroupRows(CfgScreen::Device);

    char brightBuf[8];
    std::snprintf(brightBuf, sizeof(brightBuf), "%d%%", brightnessPercent(v.brightness));
    char volumeBuf[8];
    std::snprintf(volumeBuf, sizeof(volumeBuf), "%d%%", volumePercent(v.volume));
    settingsList(fb, rows, v.cursor, v.beat, [&](const CfgRow& row) {
        return deviceRowValue(row.target, v, brightBuf, volumeBuf);
    });
    // This one flips where it is, so its verb is not OPEN.
    const bool onSwitch = v.cursor == rows.indexOf(CfgScreen::CareAlerts);
    drawHintBand(fb, onSwitch ? "A NEXT  B SWITCH  C BACK" : "A NEXT  B OPEN  C BACK");
}

void drawTravelConfirm(Framebuffer& fb, int pick) {
    drawHeaderBand(fb, "TRAVEL MODE?");

    drawText(fb, kMargin, 30, "THE DEVICE SLEEPS UNTIL", palColor(Pal::INK_DIM));
    drawText(fb, kMargin, 42, "YOU WAKE IT.", palColor(Pal::INK_DIM));
    drawText(fb, kMargin, 60, "YOUR PET WAITS WITH IT:", palColor(Pal::INK));
    drawText(fb, kMargin, 72, "NO HUNGER, NO DECAY,", palColor(Pal::INK));
    drawText(fb, kMargin, 84, "NO GROWTH.", palColor(Pal::INK));

    // A dark device cannot say this, so it is said here and again as it goes to sleep.
    drawText(fb, kMargin, 104, "WAKE: HOLD B+C TOGETHER", palColor(Pal::ACCENT));

    drawConfirmRows(fb, pick, "YES, SLEEP", VerbState::Ready);
}

void drawTravelStatus(Framebuffer& fb, TravelSleepState state) {
    drawHeaderBand(fb, "TRAVEL MODE");
    if (state == TravelSleepState::NotSaved) {
        drawText(fb, kMargin, 70, "STILL AWAKE - YOUR", palColor(Pal::WARN));
        drawText(fb, kMargin, 82, "PROGRESS DID NOT SAVE.", palColor(Pal::WARN));
        drawText(fb, kMargin, 106, "TRY AGAIN IN A MINUTE.", palColor(Pal::INK_DIM));
        drawHintBand(fb, "ANY BUTTON");
        return;
    }
    drawText(fb, kMargin, 80, "GOING TO SLEEP...", palColor(Pal::INK));
    drawText(fb, kMargin, 104, "HOLD B+C TOGETHER", palColor(Pal::ACCENT));
    drawText(fb, kMargin, 116, "TO WAKE ME UP.", palColor(Pal::ACCENT));
}

void drawSdFormatConfirm(Framebuffer& fb, int pick, const SdStatus& sd, SdCardUse use) {
    const bool blocked = use == SdCardUse::Busy;
    drawHeaderBand(fb, "FORMAT SD?");

    // What is lost, what is gained, and what to do next.
    drawText(fb, kMargin, 30, "ERASES EVERYTHING ON THE", palColor(Pal::WARN));
    drawText(fb, kMargin, 42, "CARD AND MAKES IT FAT32.", palColor(Pal::WARN));
    char card[32];
    if (sd.present) std::snprintf(card, sizeof(card), "CARD: %luMB", (unsigned long)sd.sizeMB);
    else std::snprintf(card, sizeof(card), "CARD: NOT READABLE YET");
    drawText(fb, kMargin, 60, card, palColor(Pal::INK));
    drawText(fb, kMargin, 78, "THEN CFG > UPDATES CAN", palColor(Pal::INK_DIM));
    drawText(fb, kMargin, 90, "INSTALL THE 'PEDIA.", palColor(Pal::INK_DIM));

    // It writes to this card, so a format now would ruin both.
    if (blocked) drawText(fb, kMargin, 106, "WAIT: AN UPDATE IS RUNNING", palColor(Pal::ACCENT));

    drawConfirmRows(fb, pick, "YES, ERASE IT",
                blocked ? VerbState::Unavailable : VerbState::Ready);
}

void drawSdFormatStatus(Framebuffer& fb, SdFormatState state, const SdStatus& sd) {
    drawHeaderBand(fb, "FORMAT SD");
    switch (state) {
        case SdFormatState::Working:
            drawText(fb, kMargin, 80, "FORMATTING...", palColor(Pal::INK));
            drawText(fb, kMargin, 104, "DON'T REMOVE THE CARD.", palColor(Pal::ACCENT));
            return;   // no hint band: every button is inert until it lands
        case SdFormatState::Done: {
            char line[32];
            std::snprintf(line, sizeof(line), "OK - %luMB READY", (unsigned long)sd.sizeMB);
            drawText(fb, kMargin, 70, line, palColor(Pal::INK));
            drawText(fb, kMargin, 94, "NEXT: CFG > UPDATES >", palColor(Pal::INK_DIM));
            drawText(fb, kMargin, 106, "CHECK NOW FOR THE 'PEDIA.", palColor(Pal::INK_DIM));
            break;
        }
        case SdFormatState::Failed:
        case SdFormatState::Idle:
            drawText(fb, kMargin, 70, "FAILED - CARD NOT", palColor(Pal::WARN));
            drawText(fb, kMargin, 82, "FORMATTED.", palColor(Pal::WARN));
            drawText(fb, kMargin, 106, "IS A CARD IN THE SLOT?", palColor(Pal::INK_DIM));
            drawText(fb, kMargin, 118, "RESEAT IT AND TRY AGAIN.", palColor(Pal::INK_DIM));
            break;
    }
    drawHintBand(fb, "ANY BUTTON");
}

namespace {

struct RadioReading {
    const char* val;
    RadioRowState state;
};
RadioReading radioReading(CfgScreen target, const CfgRadioView& v) {
    const auto reading = [](const char* val, bool on, bool live) {
        return RadioReading{val, !on    ? RadioRowState::Off
                                 : live ? RadioRowState::OnAir
                                        : RadioRowState::Waiting};
    };
    const RadioOwner owner = v.owner;
    switch (target) {
        case CfgScreen::PediaAp:
            return reading(v.apOn ? "ON" : "OFF", v.apOn, owner == RadioOwner::Ap);
        case CfgScreen::Link:
            return reading(v.link == LinkMode::On           ? "ON"
                           : v.link == LinkMode::Responsive ? "RESPONSIVE"
                                                            : "OFF",
                           v.link != LinkMode::Off, owner == RadioOwner::Link);
        // The ladder's two rungs are two owners.
        case CfgScreen::Audit:
            return reading(v.audit == AuditMode::ScanCapture ? "SCAN+CAP"
                           : v.audit == AuditMode::Scan      ? "SCAN"
                                                             : "OFF",
                           v.audit != AuditMode::Off,
                           owner == RadioOwner::Scan || owner == RadioOwner::Capture);
        default: return reading("OFF", false, false);
    }
}

}  // namespace

void drawCfgRadio(Framebuffer& fb, const CfgRadioView& v) {
    const RadioOwner owner = v.owner;
    drawHeaderBand(fb, "RADIO");
    const CfgRows rows = cfgGroupRows(CfgScreen::Radio);

    // Several can be switched on and only one is on the air, so it is named in words, NOBODY
    // included.
    char now[40];
    std::snprintf(now, sizeof(now), "ON AIR: %s",
                  owner == RadioOwner::None ? "NOBODY" : radioOwnerName(owner));
    drawText(fb, kMargin, 30, now,
             palColor(owner == RadioOwner::None ? Pal::INK_DIM : Pal::ACCENT));

    // An update ranks above every row, so it is drawn above them while it lasts. There is nothing
    // to open, so the cursor does not reach it.
    int top = 44;
    if (v.updateLive) {
        static const CfgRow kJob = {"UPDATE", nullptr, CfgScreen::Update};
        radioRow(fb, top, kJob, RowFocus::Resting,
                 owner == RadioOwner::Update ? RadioRowState::OnAir : RadioRowState::Waiting,
                 "RUNNING");
        top += kRowH;
    }

    for (int i = 0; i < rows.n; ++i) {
        const RadioReading r = radioReading(rows[i].target, v);
        radioRow(fb, top + i * kRowH, rows[i], rowFocus(i, v.cursor), r.state, r.val);
    }

    drawRadioMark(fb, kMargin, 158, RadioRowState::OnAir, palColor(Pal::ACCENT));
    drawText(fb, kMargin + 11, 158, "ON AIR", palColor(Pal::INK_DIM));
    drawRadioMark(fb, 76, 158, RadioRowState::Waiting, palColor(Pal::INK));
    drawText(fb, 87, 158, "WAITING", palColor(Pal::INK_DIM));
    drawText(fb, kMargin, 172, "NEAREST THE TOP WINS", palColor(Pal::INK_DIM));
    drawHintBand(fb, "A NEXT  B OPEN  C BACK");
}

namespace {

// The capacity, or OK when that is unknown.
void drawSdLine(Framebuffer& fb, int y, const SdStatus& sd) {
    if (!sd.present) {
        infoLine(fb, y, "SD", "ABSENT", palColor(Pal::INK_DIM));
        return;
    }
    char buf[16];
    const char* val = "OK";
    if (sd.sizeMB > 0) {
        std::snprintf(buf, sizeof(buf), "%uMB", static_cast<unsigned>(sd.sizeMB));
        val = buf;
    }
    infoLine(fb, y, "SD", val, palColor(Pal::INK));
}

void drawBattLine(Framebuffer& fb, int y, const PowerStatus& power) {
    if (!power.present || power.percent < 0) {
        infoLine(fb, y, "BATT", "-", palColor(Pal::INK_DIM));
        return;
    }
    char batt[16];
    Rgb565 col = palColor(Pal::INK);
    if (power.charging) {
        std::snprintf(batt, sizeof(batt), "CHG %d%%", power.percent);
    } else {
        std::snprintf(batt, sizeof(batt), "%d%%", power.percent);
        if (power.percent <= kBatteryLowPct) col = palColor(Pal::HOT);
    }
    infoLine(fb, y, "BATT", batt, col);
}

}  // namespace

void drawSysInfo(Framebuffer& fb, const SysInfoView& v) {
    drawHeaderBand(fb, "SYSTEM INFO");

    infoLine(fb, 34, "RADIO", radioOwnerName(v.owner),
             v.owner == RadioOwner::None ? palColor(Pal::INK_DIM) : palColor(Pal::INK));
    drawSdLine(fb, 50, v.sd);
    drawBattLine(fb, 66, v.power);

    char up[12];
    const uint32_t secs = v.uptimeMs / 1000u;
    std::snprintf(up, sizeof(up), "%u:%02u", secs / 60u,
                  static_cast<unsigned>(secs % 60u));
    infoLine(fb, 82, "UP", up, palColor(Pal::INK));
    infoLine(fb, 98, "FW", v.fwVersion, palColor(Pal::INK));
    infoLine(fb, 114, "UI", uiModeName(v.uiMode), palColor(Pal::INK));

    infoLine(fb, 130, "RANK", v.rankTitle, palColor(Pal::INK));
    char nets[16];
    std::snprintf(nets, sizeof(nets), "%d", v.networksSeen);
    infoLine(fb, 146, "NETS", nets, palColor(Pal::INK));

    infoLine(fb, 162, "TITLE", v.equippedTitle, palColor(Pal::INK));

    // Lifetime unique handshakes. A network already met never counts again.
    if (v.captureEnabled) {
        char shakes[16];
        std::snprintf(shakes, sizeof(shakes), "%d", v.handshakesSeen);
        infoLine(fb, 178, "SHAKES", shakes, palColor(Pal::INK));
    }

    // The hidden Factory Reset. Drawn only while B is held, so nothing gives it away.
    if (v.holdFrac > 0.0f) {
        constexpr int kPlateTop = 158;
        fb.fillRect(0, kPlateTop, kActiveW, kActiveH - kHintBandH - kPlateTop,
                    palColor(Pal::PAPER));
        drawText(fb, kMargin, 168, "...", palColor(Pal::HOT));
        drawProgressBar(fb, {kMargin, 180, kActiveW - 2 * kMargin, 10}, v.holdFrac,
                        palColor(Pal::HOT));
    }

    // A is here and not on a row of its own because the SD line above is its answer. B is left out
    // on purpose: naming it would give away the reset.
    drawHintBand(fb, "A RECHECKS SD  C BACK");
}

void drawHackerTag(Framebuffer& fb, const char* tag, int caret) {
    drawHeaderBand(fb, "HACKERTAG");

    // A cell to a character, then OK.
    const int n = kHackerTagMax;
    const int cellW = 16, cellH = 22, gap = 1;
    const int gridW = (n + 1) * cellW + n * gap;      // +1 for the confirm cell
    const int x0 = (kActiveW - gridW) / 2;
    const int y = 70;
    for (int i = 0; i < n; ++i) {
        const int cx = x0 + i * (cellW + gap);
        const bool focus = (i == caret);
        if (focus) fb.fillRect(cx, y, cellW, cellH, palColor(Pal::ACCENT));
        else fb.fillRect(cx, y + cellH - 2, cellW, 2, palColor(Pal::TRACK));
        char ch[2] = {tag[i], '\0'};
        drawText(fb, cx + (cellW - textWidth(ch)) / 2, y + (cellH - kFontH) / 2, ch,
                 focus ? palColor(Pal::PAPER) : palColor(Pal::INK));
    }
    const int cx = x0 + n * (cellW + gap);
    const bool okFocus = (caret >= n);
    if (okFocus) fb.fillRect(cx, y, cellW, cellH, palColor(Pal::ACCENT));
    drawText(fb, cx + (cellW - textWidth("OK")) / 2, y + (cellH - kFontH) / 2, "OK",
             okFocus ? palColor(Pal::PAPER) : palColor(Pal::INK_DIM));

    drawText(fb, kMargin, 110, tag, palColor(Pal::INK));
    drawHintBand(fb, caret >= n ? "A CYCLE  B SAVE  C DELETE"
                               : "A CYCLE  B NEXT  C DELETE");
}

// The loss first. The pets on the rack are the player's too, so RESET PET says ONLY.
namespace {
const char* const kFactoryResetLines[2][kFactoryResetLineCount] = {
    {"LOSES THIS PET ONLY.", "STORED PETS STAY RACKED.", "KEEPS BITS, RANK, PEDIA."},
    {"LOSES EVERY PET.", "CLEARS BITS, RANK, PEDIA.", "RADIOS BACK OFF."},
};
}  // namespace

const char* factoryResetLine(int scope, int line) { return kFactoryResetLines[scope][line]; }

void drawFactoryReset(Framebuffer& fb, int scope, float holdFrac) {
    drawHeaderBand(fb, "FACTORY RESET");
    const char* scopeName = scope == 0 ? "RESET PET" : "WIPE EVERYTHING";
    char line[28];
    std::snprintf(line, sizeof(line), "SCOPE: %s", scopeName);
    drawText(fb, kMargin, 40, line, palColor(Pal::INK));
    for (int i = 0; i < kFactoryResetLineCount; ++i)
        drawText(fb, kMargin, 56 + i * 12, factoryResetLine(scope, i),
                 palColor(i == 0 ? Pal::INK : Pal::INK_DIM));

    drawText(fb, kMargin, 150, "HOLD B TO WIPE", palColor(Pal::HOT));
    drawProgressBar(fb, {kMargin, 164, kActiveW - 2 * kMargin, 12}, holdFrac, palColor(Pal::HOT));
    // Not in the band, where every verb is a tap and this is a hold.
    drawHintBand(fb, "A SCOPE  C BACK");
}

} // namespace mal
