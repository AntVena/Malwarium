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

// A simple key/value info line for the read-only viewers. The value starts at a fixed
// column so the whole page reads as one grid, and is held to what is left of the line:
// RANK's title and the Hacker Rank number it carries both grow without a ceiling, and
// an unclipped value would walk off the margin rather than stop at it.
void infoLine(Framebuffer& fb, int y, const char* key, const char* val,
              Rgb565 valColor) {
    constexpr int kValX = kMargin + 48;
    drawText(fb, kMargin, y, key, palColor(Pal::INK_DIM));
    drawTextMarquee(fb, {kValX, y, kActiveW - kMargin - kValX}, {val, valColor}, 0, Overflow::Clip);
}

// A settings list: the rows `cursor` is among, scrolled to follow it, with the bar that
// says there are more. `valueOf(row)` is the row's preview, or null for none. Every CFG row
// is selectable, so there are no headers to skip.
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

// A radio row's standing: OFF sits outside the group, and a row switched on is either on
// the air or waiting behind a row above it.
enum class RadioRowState : uint8_t { Off, Waiting, OnAir };

// A 7x7 radio button. Filled = this one is on the air; hollow = switched on and
// waiting behind something above it. Two shapes, not two colours: the pair has to
// read apart in a grayscale screenshot, which a filled/unfilled disc does and an
// accent/ink disc would not.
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

// One RADIO row. A row that is switched ON is INDENTED under a radio mark, so the
// rows in contention read as one group and the filled mark inside that group says
// which of them actually has the radio. A row that is off sits flush left with no
// mark: it is outside the group, not a member of it that happens to be losing.
// `val` is what the operator set the row to; the mark is what the arbiter did with
// it, and the two never restate each other.
//
// No row icon, unlike every other CFG list: the mark IS this screen's glyph and it wants
// the gutter.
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

// What a DEVICE row previews. The two actions (TRAVEL MODE, FORMAT SD) have no value.
// `brightBuf`/`volumeBuf` hold the formatted percentages the row can point at.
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
    // The switch row flips where it stands, so its verb is not OPEN.
    const bool onSwitch = v.cursor == rows.indexOf(CfgScreen::CareAlerts);
    drawHintBand(fb, onSwitch ? "A NEXT  B SWITCH  C BACK" : "A NEXT  B OPEN  C BACK");
}

void drawTravelConfirm(Framebuffer& fb, int pick) {
    drawHeaderBand(fb, "TRAVEL MODE?");

    // What it costs and what it buys, in that order. That the pet waits too is the whole
    // point of the mode and the reason it is not the same as switching the device
    // off mid-lifecycle, so it leads.
    drawText(fb, kMargin, 30, "THE DEVICE SLEEPS UNTIL", palColor(Pal::INK_DIM));
    drawText(fb, kMargin, 42, "YOU WAKE IT.", palColor(Pal::INK_DIM));
    drawText(fb, kMargin, 60, "YOUR PET WAITS WITH IT:", palColor(Pal::INK));
    drawText(fb, kMargin, 72, "NO HUNGER, NO DECAY,", palColor(Pal::INK));
    drawText(fb, kMargin, 84, "NO GROWTH.", palColor(Pal::INK));

    // The one instruction a dark device cannot give, so it is given here and
    // repeated on the frame that follows (drawTravelSleeping).
    drawText(fb, kMargin, 104, "WAKE: HOLD B+C TOGETHER", palColor(Pal::ACCENT));

    drawConfirmRows(fb, pick, "YES, SLEEP", VerbState::Ready);
}

void drawTravelSleeping(Framebuffer& fb) {
    drawHeaderBand(fb, "TRAVEL MODE");
    drawText(fb, kMargin, 80, "GOING TO SLEEP...", palColor(Pal::INK));
    drawText(fb, kMargin, 104, "HOLD B+C TOGETHER", palColor(Pal::ACCENT));
    drawText(fb, kMargin, 116, "TO WAKE ME UP.", palColor(Pal::ACCENT));
}

void drawSdFormatConfirm(Framebuffer& fb, int pick, const SdStatus& sd, SdCardUse use) {
    const bool blocked = use == SdCardUse::Busy;
    drawHeaderBand(fb, "FORMAT SD?");

    // What is lost leads, then what is gained, then what to do next: the reason
    // anyone formats a card here is to get the 'Pedia onto it.
    drawText(fb, kMargin, 30, "ERASES EVERYTHING ON THE", palColor(Pal::WARN));
    drawText(fb, kMargin, 42, "CARD AND MAKES IT FAT32.", palColor(Pal::WARN));
    char card[32];
    if (sd.present) std::snprintf(card, sizeof(card), "CARD: %luMB", (unsigned long)sd.sizeMB);
    else std::snprintf(card, sizeof(card), "CARD: NOT READABLE YET");
    drawText(fb, kMargin, 60, card, palColor(Pal::INK));
    drawText(fb, kMargin, 78, "THEN CFG > UPDATES CAN", palColor(Pal::INK_DIM));
    drawText(fb, kMargin, 90, "INSTALL THE 'PEDIA.", palColor(Pal::INK_DIM));

    // An update job writes the 'Pedia onto this card, so a format under it would
    // wreck the install and the card at once. Said in words, with the YES row
    // refused under it.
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

// What the operator set a RADIO row to, and what the arbiter did with it.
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
        // One row, two arbiter owners: the ladder's top rung runs as Capture and its lower
        // one as Scan, and either of them means this row is the one holding the radio.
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

    // The line the group exists for. Several rows can be switched on at once while
    // exactly one of them is on the air, so the screen names that one in words
    // before any mark has to be decoded, and names it even when it is nobody,
    // because "the radio is doing nothing" is a state the operator asked for too.
    char now[40];
    std::snprintf(now, sizeof(now), "ON AIR: %s",
                  owner == RadioOwner::None ? "NOBODY" : radioOwnerName(owner));
    drawText(fb, kMargin, 30, now,
             palColor(owner == RadioOwner::None ? Pal::INK_DIM : Pal::ACCENT));

    // A running update job outranks every toggle below, so it is drawn where its
    // priority puts it: above them, in the group, marked like them. It appears only
    // while it holds the radio and it is not a row the cursor can reach: there is
    // nothing to open, because nothing about it was set in advance. Without it the
    // screen would show three rows waiting on a winner it never named.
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

    // What the indent and the two marks mean. An operator who switched two rows on
    // is not looking at a bug, and this is where the screen says so: once, rather
    // than on each of the three screens the rows open.
    drawRadioMark(fb, kMargin, 158, RadioRowState::OnAir, palColor(Pal::ACCENT));
    drawText(fb, kMargin + 11, 158, "ON AIR", palColor(Pal::INK_DIM));
    drawRadioMark(fb, 76, 158, RadioRowState::Waiting, palColor(Pal::INK));
    drawText(fb, 87, 158, "WAITING", palColor(Pal::INK_DIM));
    drawText(fb, kMargin, 172, "NEAREST THE TOP WINS", palColor(Pal::INK_DIM));
    drawHintBand(fb, "A NEXT  B OPEN  C BACK");
}

namespace {

// SD is live: the device tier feeds a real mount reading. Present -> capacity ("nnMB",
// the number is the non-colour channel), or "OK" if size is unknown; absent (host / no
// card / bad card) -> dual-coded "ABSENT".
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

// BATT: live once the device tier feeds a reading. "CHG nn%" while charging (external
// power in), "nn%" on battery, "-" when absent (host / no monitor). The number is the
// non-colour channel; a low pack just adds HOT emphasis.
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

    // RADIO: which contender the arbiter has actually granted, named in words. Four
    // toggles resolve to one owner, and this is the only screen that reports the
    // resolution rather than an intent.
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

    // Hacker Rank: the "User Registry" progression tier, beside the HackerTag list row.
    infoLine(fb, 130, "RANK", v.rankTitle, palColor(Pal::INK));
    char nets[16];
    std::snprintf(nets, sizeof(nets), "%d", v.networksSeen);
    infoLine(fb, 146, "NETS", nets, palColor(Pal::INK));

    // TITLE: the equipped zone-completion Title, part of the User Registry beside RANK.
    // "NONE" when nothing is equipped: dual-coded (text), grayscale-safe.
    infoLine(fb, 162, "TITLE", v.equippedTitle, palColor(Pal::INK));

    // SHAKES: lifetime unique WPA handshakes captured, deduped by BSSID engine-side so
    // revisiting a known network never re-credits.
    if (v.captureEnabled) {
        char shakes[16];
        std::snprintf(shakes, sizeof(shakes), "%d", v.handshakesSeen);
        infoLine(fb, 178, "SHAKES", shakes, palColor(Pal::INK));
    }

    // The hidden Factory-Reset reveal: holding B fills a bar, on a plate over the last
    // lines of the page. Drawn only while held so the gesture stays undocumented on a
    // resting screen.
    if (v.holdFrac > 0.0f) {
        constexpr int kPlateTop = 158;
        fb.fillRect(0, kPlateTop, kActiveW, kActiveH - kHintBandH - kPlateTop,
                    palColor(Pal::PAPER));
        drawText(fb, kMargin, 168, "...", palColor(Pal::HOT));
        drawProgressBar(fb, {kMargin, 180, kActiveW - 2 * kMargin, 10}, v.holdFrac,
                        palColor(Pal::HOT));
    }

    // A re-checks the card (it lives here rather than on a list row because the SD
    // line above IS its result: insert a card, press A, watch the line change) and
    // C backs out. B is deliberately unnamed: it arms the hidden reveal above, and
    // naming it in the band would be the same as writing it on the screen.
    drawHintBand(fb, "A RECHECKS SD  C BACK");
}

void drawHackerTag(Framebuffer& fb, const char* tag, int caret) {
    drawHeaderBand(fb, "HACKERTAG");

    // Arcade entry grid: one cell per character, caret highlighted, a trailing ⏎
    // confirm cell. A/B/C carry editor meanings, so a hint band is shown.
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
    // The confirm cell (caret == kHackerTagMax).
    const int cx = x0 + n * (cellW + gap);
    const bool okFocus = (caret >= n);
    if (okFocus) fb.fillRect(cx, y, cellW, cellH, palColor(Pal::ACCENT));
    drawText(fb, cx + (cellW - textWidth("OK")) / 2, y + (cellH - kFontH) / 2, "OK",
             okFocus ? palColor(Pal::PAPER) : palColor(Pal::INK_DIM));

    // Live preview of the tag.
    drawText(fb, kMargin, 110, tag, palColor(Pal::INK));
    // B's meaning changes at the confirm cell (advance vs. save), so the band
    // reads that back rather than a caveat printed above it.
    drawHintBand(fb, caret >= n ? "A CYCLE  B SAVE  C DELETE"
                               : "A CYCLE  B NEXT  C DELETE");
}

// What each scope loses, then what else it does, in that order: the loss is the decision
// being made. RESET PET's first line says ONLY, because the rack's stored pets are a
// player's too and an operator should not have to guess whether they go with it.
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

    // Hold-B to commit; the fill bar IS the affordance (a screen that repurposes
    // B surfaces its own hint). Releasing early aborts.
    drawText(fb, kMargin, 150, "HOLD B TO WIPE", palColor(Pal::HOT));
    drawProgressBar(fb, {kMargin, 164, kActiveW - 2 * kMargin, 12}, holdFrac, palColor(Pal::HOT));
    // B is deliberately absent from the band: it is a HOLD, not a tap, and the
    // HOT line + fill bar above are its affordance. Naming it here in the same
    // voice as every tap in the app would invite one.
    drawHintBand(fb, "A SCOPE  C BACK");
}

} // namespace mal
