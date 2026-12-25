// cfg_screen.h (CFG submenu): a settings list (L2) whose rows open
// read-only viewers / toggles / group screens (L3). Flattens the spec's "System
// Info" + "User Registry" into one list. The hidden Factory Reset is NOT a row:
// it is reached only by a hold-B gesture off System Info.
//
// The list is SIX rows, which is exactly the viewport (kVisibleRows), so it never
// scrolls. Settings that belong to one another are reached through a GROUP screen
// rather than as list peers: DEVICE holds what the device looks like and whether it
// is running at all, RADIO holds the three radio toggles (AUDIT / LINK / PEDIA AP)
// plus the one line that says which
// of them the arbiter has actually granted the radio. A group is not a fourth nav
// level: like the UPDATES screen's check/confirm/progress faces, it is another
// CfgScreen inside the same Nav::Detail, and its children return to it.
//
// Reaching the 'net is NOT a row here. It has no standing setting to hold: UPDATES
// raises the association as part of a job and drops it when the job ends, which is
// why that screen reports the connection instead of one of its own.
//
// The rows themselves are core/ui/cfg_rows.h, the screens that choose one value are
// core/ui/cfg_pickers.h, UPDATES is core/ui/update_screen.h, and the QR pages are
// core/ui/qr_screen.h.
#pragma once

#include <cstdint>

#include "core/net/audit_capture.h"   // AuditMode
#include "core/net/link_watch.h"      // LinkMode
#include "core/device/power_status.h"
#include "core/device/radio_status.h"
#include "core/device/sd_status.h"
#include "core/audio/sound.h"
#include "core/ui/ui_state.h"  // CfgScreen, UiMode

namespace mal {

class Framebuffer;

// L2 settings list. `hackerTag` drives the HACKERTAG row's value preview,
// `equippedTitle` the TITLE row's (the equipped Title name, or "NONE"), and
// `radioOwner` the RADIO row's: the row previews what the radio is DOING, not
// how many toggles are on, since only one of them can be live at a time.
void drawCfgList(Framebuffer& fb, int cursor, const char* hackerTag,
                 const char* equippedTitle, RadioOwner radioOwner, int beat);

// L3 DEVICE group: the presentation settings, each previewing its live value, plus
// TRAVEL MODE and FORMAT SD. B opens the focused row, C backs to the list. The two
// actions draw no value preview: the others are settings that are always at some
// level, and an action has no state to report, which the empty value column says
// without a word of copy.
// Ten rows, so it scrolls.
struct CfgDeviceView {
    int cursor = 0;
    UiMode uiMode = UiMode::IconsLabel;
    int brightness = 0;              // a level, previewed as a percentage
    SoundMode soundMode = SoundMode::Off;
    int volume = 0;                  // a level, previewed as a percentage
    const char* theme = "";
    const char* background = "";
    // The CARE ALERTS switch (Settings::careAlerts), previewed ON/OFF. That row flips in
    // place on B rather than opening a screen.
    bool careAlerts = false;
    int beat = 0;                    // scrolls the focused label beside a long value
};
void drawCfgDevice(Framebuffer& fb, const CfgDeviceView& v);

// L3 TRAVEL MODE confirm. The device is about to go dark indefinitely, so the copy
// leads with what stops (the pet waits with it) and ends with the one thing a dark device
// cannot tell you: how to bring it back. Starts on NO, like every other screen that
// asks a second time. `pick` is 0 = NO, 1 = YES.
void drawTravelConfirm(Framebuffer& fb, int pick);

// The frame that replaces the confirm once travel sleep is requested, held on the
// panel by the device tier for long enough to be read before it powers the panel
// down. It exists to answer the question a dark device provokes: this is the last
// thing on screen, so the wake gesture is what it says.
void drawTravelSleeping(Framebuffer& fb);

// L3 FORMAT SD confirm. Leads with what is lost (everything on the card), names the
// card it would act on (`sd`: its size, or that it can't be read yet. The usual reason
// to be here is a card the boot mount refused), and says what to do once it is ready.
// Starts on NO like every screen that asks a second time. A busy card (SdCardUse) has
// its YES row struck through, and the screen says why.
void drawSdFormatConfirm(Framebuffer& fb, int pick, const SdStatus& sd, SdCardUse use);

// The FORMAT SD faces after the yes: FORMATTING while the device tier works (no hint
// band. Every button is inert), then OK with the new size and the next step, or
// FAILED with the likely cause. Any button leaves from either result.
void drawSdFormatStatus(Framebuffer& fb, SdFormatState state, const SdStatus& sd);

// L3 RADIO group: the three radio toggles, in the arbiter's priority order with the
// highest first, headed by the one thing no individual toggle screen can report,
// which of them the arbiter has actually put on the air (`owner`). `updateLive`
// draws a fourth, non-selectable row ABOVE them for as long as an update job claims
// the radio: it outranks all three, so the screen would otherwise show a set of
// waiting rows with no winner named.
//
// Switching a row on is a directive, not a preference, so the screen owes the
// operator the difference between what they asked for and what the radio is doing.
// It draws that as one group: a row that is ON is INDENTED under a radio mark
// (filled = on the air, hollow = switched on, waiting behind a row above it), and a
// row that is OFF sits flush left with no mark, outside the group. The value column
// stays what the operator set; the mark is what became of it. Three channels
// (words in the header line, the mark's fill, the indent) none of them colour, so a
// grayscale screenshot still says who has the radio.
//
struct CfgRadioView {
    int cursor = 0;
    RadioOwner owner = RadioOwner::None;
    // Its row reads as on-air under EITHER arbiter owner the ladder resolves to (Scan or
    // Capture).
    AuditMode audit = AuditMode::Off;
    LinkMode link = LinkMode::Off;
    bool apOn = false;
    bool updateLive = false;         // an update job claims the radio
};
void drawCfgRadio(Framebuffer& fb, const CfgRadioView& v);

// L3 System Info viewer, and the device's one status readout. SD is live, and A
// re-checks it in place, which is why this screen owns that action rather than a list
// row the player would have to find. Hacker Rank surfaces here too (the spec's "User
// Registry," beside the HackerTag).
struct SysInfoView {
    RadioOwner owner = RadioOwner::None;   // the arbiter's live owner
    SdStatus sd;                           // the device tier's mount reading
    PowerStatus power;                     // BATT reads "-" unless power.present
    uint32_t uptimeMs = 0;
    const char* fwVersion = "";
    UiMode uiMode = UiMode::IconsLabel;
    const char* rankTitle = "";
    int networksSeen = 0;                  // NETS: the lifetime unique-network count
    const char* equippedTitle = "";
    // SHAKES (the lifetime unique-handshake count) is drawn only while the pcap
    // capture toggle is on.
    bool captureEnabled = false;
    int handshakesSeen = 0;
    // 0..1, the hidden Factory-Reset reveal bar while B is held (0 = no bar).
    float holdFrac = 0.0f;
};
void drawSysInfo(Framebuffer& fb, const SysInfoView& v);

// L3 HackerTag arcade editor. `tag` is the working buffer (fixed
// kHackerTagMax cells); `caret` is the focused cell (0..kHackerTagMax: the last
// position is the ⏎ confirm). Renders the cells, the caret highlight, the confirm
// cell, and the editor hint line (A cycle · B next · C delete).
void drawHackerTag(Framebuffer& fb, const char* tag, int caret);

// L3 Factory Reset (hidden). `scope` 0 = Reset Pet, 1 = Wipe Everything
// (A cycles). `holdFrac` (0..1) is the hold-B-to-commit fill (releasing aborts).
void drawFactoryReset(Framebuffer& fb, int scope, float holdFrac);
// The lines under the scope: what it loses, then what else it does.
constexpr int kFactoryResetLineCount = 3;
const char* factoryResetLine(int scope, int line);

} // namespace mal
