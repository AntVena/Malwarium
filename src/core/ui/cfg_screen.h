// cfg_screen.h: CFG's list, and the viewers, groups and confirms it opens. The list is exactly the
// viewport, so it never scrolls; settings that belong together sit behind DEVICE and RADIO, each a
// CfgScreen inside Nav::Detail and not a fourth level.
// Factory Reset is NOT a row: it is a hold of B on System Info.
// The rows are cfg_rows.h, the pickers cfg_pickers.h, UPDATES update_screen.h, the QR pages
// qr_screen.h.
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

// The RADIO row previews what the radio is DOING, not how many switches are on.
void drawCfgList(Framebuffer& fb, int cursor, const char* hackerTag,
                 const char* equippedTitle, RadioOwner radioOwner, int beat);

// DEVICE: settings with their live values, and two actions (TRAVEL MODE, FORMAT SD) with none to
// show. Ten rows, so it scrolls.
struct CfgDeviceView {
    int cursor = 0;
    UiMode uiMode = UiMode::IconsLabel;
    int brightness = 0;              // a level, previewed as a percentage
    SoundMode soundMode = SoundMode::Off;
    int volume = 0;                  // a level, previewed as a percentage
    const char* theme = "";
    const char* background = "";
    // CARE ALERTS, which flips in place on B.
    bool careAlerts = false;
    int beat = 0;                    // scrolls the focused label beside a long value
};
void drawCfgDevice(Framebuffer& fb, const CfgDeviceView& v);

// Says what stops, and how to wake it, which a dark device cannot tell you. `pick` 0 is NO, where
// it starts.
void drawTravelConfirm(Framebuffer& fb, int pick);

// Requested is the last thing on the panel before it goes dark, so it says the wake gesture and
// takes no button. Any button leaves NotSaved.
void drawTravelStatus(Framebuffer& fb, TravelSleepState state);

// Leads with what is lost and names the card, which may be one the boot mount refused. Starts on
// NO. A busy card (SdCardUse) has its YES struck through and says why.
void drawSdFormatConfirm(Framebuffer& fb, int pick, const SdStatus& sd, SdCardUse use);

// FORMATTING takes no button, so it has no hint band. Any button leaves OK or FAILED.
void drawSdFormatStatus(Framebuffer& fb, SdFormatState state, const SdStatus& sd);

// RADIO: the three switches in the arbiter's order, highest first, under a line naming who is on
// the air. `updateLive` adds a row above them that cannot be selected, since an update outranks all
// three.
// A switch is what the operator asked for, and a mark is what became of it: a row that is ON is
// INDENTED under a radio mark, filled on the air and hollow while it waits. None of it is colour.
struct CfgRadioView {
    int cursor = 0;
    RadioOwner owner = RadioOwner::None;
    // On the air under either of the arbiter's Scan or Capture.
    AuditMode audit = AuditMode::Off;
    LinkMode link = LinkMode::Off;
    bool apOn = false;
    bool updateLive = false;         // an update job claims the radio
};
void drawCfgRadio(Framebuffer& fb, const CfgRadioView& v);

// System Info, the device's one status readout. A re-checks the SD card here.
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
    // SHAKES is drawn only while capture is on.
    bool captureEnabled = false;
    int handshakesSeen = 0;
    // 0..1 while B is held: the hidden Factory Reset's bar.
    float holdFrac = 0.0f;
};
void drawSysInfo(Framebuffer& fb, const SysInfoView& v);

// `tag` is the working buffer. `caret` runs to kHackerTagMax, whose cell is the ⏎ confirm.
void drawHackerTag(Framebuffer& fb, const char* tag, int caret);

// `scope` 0 is Reset Pet, 1 Wipe Everything. `holdFrac` fills while B is held, and letting go
// aborts.
void drawFactoryReset(Framebuffer& fb, int scope, float holdFrac);
// The lines under the scope: what it loses, then what else it does.
constexpr int kFactoryResetLineCount = 3;
const char* factoryResetLine(int scope, int line);

} // namespace mal
