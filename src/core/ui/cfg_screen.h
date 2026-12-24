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
// Two units implement this header. cfg_screen.cpp draws the settings list and its
// viewers, toggles and groups: screens over state this device already holds.
// update_screen.cpp draws the UPDATES faces and the QR pages: screens that run a
// job, or hand a URL to something that can. The declarations below are grouped the
// same way, settings first.
#pragma once

#include <cstddef>
#include <cstdint>

#include "core/net/link_watch.h"   // LinkMode
#include "core/device/net_status.h"
#include "core/device/power_status.h"
#include "core/device/radio_status.h"
#include "core/device/sd_status.h"
#include "core/device/update_status.h"
#include "core/audio/sound.h"
#include "core/ui/ui_state.h"  // CfgScreen, UiMode

namespace mal {

class Framebuffer;
struct SpriteData;

// One CFG settings row: glyph + label + its L3 target. Shared by the top-level
// list and both group screens, so a row reads the same wherever it lives.
struct CfgRow {
    const char* label;
    const SpriteData* icon;
    CfgScreen target;
};

// The CFG row table (static). Includes the DEV "Reset to Hatch" row only when
// DEV_CFG_RESET_ROW is defined (dev_config.h, which needs -DMALWARIUM_DEV). Returns
// the row count and points `out` at the static array.
int cfgRows(const CfgRow*& out);

// The rows of a group screen: Device (UI MODE, BRIGHTNESS, SOUND, VOLUME, THEME,
// BACKGROUND, TRAVEL MODE…) or Radio (PEDIA AP, LINK, AUDIT). Any other screen has none, so
// a caller can ask "is this a group?" by testing the count. Returns the count, points `out`
// at the array.
int cfgGroupRows(CfgScreen group, const CfgRow*& out);

// The group screen a child returns to on C (or after applying), or the child's
// own value when it isn't inside one, so a radio toggle backs out to RADIO and
// a top-level row backs out to the list. PediaQr's parent is Radio: it is entered
// from PEDIA AP, which has already applied by then.
CfgScreen cfgParentGroup(CfgScreen s);

// Human-readable UI Mode label (shared by the list preview + the toggle screen).
const char* uiModeName(UiMode m);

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

// L3 THEME picker: which PAL_CORE colour set the whole interface is drawn in. Rows are
// content_themes.h's table in its own order; `pick` is the focused row, `equipped` the
// applied one, and `unlockedMask` bit i whether row i has been earned. B applies, C
// backs out.
//
// Each row paints a strip of SWATCHES in the set it is offering: paper, ink, accent and
// the calm/warn/hot ladder, read out of that theme rather than the live one
// (palColorIn). A theme is a thing you can only judge by looking at it, and a list of
// names would make choosing one a matter of applying each in turn. Every row still says
// its name and tags the applied one ACTIVE (a locked one LOCKED), so the screen reads
// with the colour taken away, which is the only reason a wall of swatches is allowed
// on it.
//
// A locked row is drawn dim and still drawn IN ITS OWN COLOURS, unlike a locked Title
// or background: what it is, is what you are being shown, and greying the swatches out
// would leave the row saying nothing at all. A walks onto it (the line under the header
// says where it comes from) and B refuses.
void drawThemePicker(Framebuffer& fb, int pick, int equipped, uint32_t unlockedMask);

// L3 BACKGROUND picker: the place the pet stands in (core/render/scenes.h).
//
// Row 0 is AUTO (the pet's own home, which is what the habitat drew before there was
// anything to choose), and rows 1..kBackgroundCount are content_backgrounds.h's table in
// its own order. `ownedMask` bit (row-1) is whether that row has been earned; a row that
// has not is greyed and refuses B, the way a locked Title does. It is 32 bits wide
// because kBackgrounds is a table that grows (every ladder on the device is a candidate
// to pay one out), and a mask narrower than the table it indexes fails by silently
// locking the rows past its end rather than by not compiling.
//
// A steps over EVERY row rather than only the owned ones, which is the difference
// between this and the Titles picker: the line under the header says what the focused
// row is earned by, so walking the locked ones is how an operator finds out what is out
// there. `pick` is the focused row and `equipped` the applied one.
void drawBackgrounds(Framebuffer& fb, int pick, uint32_t ownedMask, int equipped,
                     int beat);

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
    // 0 OFF / 1 SCAN / 2 SCAN+CAP. Its row reads as on-air under EITHER arbiter owner
    // the ladder resolves to (Scan or Capture).
    int auditLevel = 0;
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

// L3 UI Mode toggle. `pick` is the focused option (cycles A); B applies.
void drawUiModeToggle(Framebuffer& fb, int pick, UiMode current);

// L3 Brightness picker. A discrete backlight-level chooser: `pick` is the
// focused level (0..kBrightnessLevels-1, cycles A), `current` the applied level. Draws
// a level bar + percent so it reads in grayscale (fill height + number, not colour).
// B applies (the device tier then drives the backlight PWM).
void drawBrightness(Framebuffer& fb, int pick, int current);

void drawVolume(Framebuffer& fb, int pick, int current);

void drawSoundMode(Framebuffer& fb, int pick, SoundMode current);

// L3 Titles picker: equip a zone-completion Title on the HackerTag.
// Rows are NONE + one per sector Title; locked Titles show "LOCKED" and are
// unselectable, the equipped one shows "ACTIVE". `focusSector` is the highlighted
// choice (-1 = the NONE row, else a sector index); `unlockedMask` bit i = sector i
// unlocked; `equippedSector` is the currently-applied Title (-1 = none). Dual-coded
// (LOCKED/ACTIVE text + the row cursor): grayscale-safe. B applies, C cancels.
void drawTitles(Framebuffer& fb, int focusSector, uint32_t unlockedMask,
                int equippedSector, int beat);

// L3 Audit-mode escalating picker. One ordered control:
// 0 OFF (radio idle) / 1 SCAN (passive
// discovery, feeds NETS) / 2 SCAN+CAPTURE (adds passive WPA-handshake -> .pcap).
// Higher = more battery; capture structurally requires scan, so there is no
// scan-off/capture-on option. `current` is the live level, `pick` the focused one
// (cycles A). PASSIVE only: no deauth/injection; carries the authorized-use
// disclaimer since the top level writes captured frames to SD.
void drawAuditMode(Framebuffer& fb, int pick, int current);

// A two-way setting's live value, for the OFF/ON pickers below.
enum class OnOff : uint8_t { Off, On };

// L3 'Pedia local-AP toggle. OFF/ON like the audit toggles;
// names the SSID + landing URL so the player knows what to connect to.
void drawApToggle(Framebuffer& fb, int pick, OnOff current);

// L3 pet-to-pet LINK mode, OFF / RESPONSIVE / ON (rows, in that order), then HOME NET. Its copy
// leads with what it transmits: announcing identity is a different consent from the AUDIT ladder's
// listening, so the screen has to say so rather than let the player infer it from the row name.
struct LinkNotes {
    const char* homeNet = "";   // the network RESPONSIVE guards; empty = none chosen
    int beat = 0;               // scrolls a long name
    // Ambient discovery borrows the audit scan's radio window, so with the scan off LINK only
    // meets anyone while PEERS is open.
    bool peersOnly = false;
};
constexpr int kLinkHomeRow = kLinkModeCount;
void drawLinkMode(Framebuffer& fb, int pick, int current, const LinkNotes& notes);

// What the UPDATES screen says a check or an install died of, one line each.
const char* updateFailText(UpdateFail f);
const char* installFailText(InstallFail f);

// L3 update check, and the ONLY screen that ever puts this device on a network.
// CHECK NOW, plus an install row per artifact the last check found to be newer.
//
// There is no separate internet consent to arm first: pressing CHECK NOW is the
// directive to go online, and the job hands the radio back when it reaches a
// terminal outcome (Game::netConnectWanted). So the association's own progress is
// reported HERE, as the first step of a job: `net` drives the CONNECTING → FETCHING
// split and a failed join names the setup portal that fixes it.
//
struct UpdateCheckView {
    // Whether a check is even possible: a stored network and a manifest source, both of
    // which are SETUP rather than permission. When it isn't, the screen names the
    // missing piece instead of offering a button that would no-op.
    bool ready = false;
    bool provisioned = false;        // a network is stored
    bool sourceKnown = false;        // a manifest source is set; lights the flasher row
    const char* firmwareVersion = "";
    // Shown host-only beside the installed version: where this device looks, which a
    // card-less one can read nowhere else.
    const char* manifestUrl = "";
    int row = 0;                     // the focused row
};
void drawUpdateCheck(Framebuffer& fb, const UpdateStatus& status, const NetStatus& net,
                     const UpdateCheckView& v);

// How many rows drawUpdateCheck offers, so the input handler and the renderer
// agree on what A cycles through: CHECK NOW, then one install row per artifact
// reported newer, then FLASH OVER USB. Row 0 is always the check and the last row
// is always the flasher, which is why the middle is the only part that varies.
int updateCheckRows(const UpdateStatus& status);

// What B on `row` actually does. Three different acts share one cursor (start a
// check, open an install confirm, open the flasher QR), so both the input handler
// and the renderer ask this instead of deriving it from the index twice and
// eventually disagreeing.
enum class UpdateRowKind : unsigned char { Check, Install, FlashQr };
UpdateRowKind updateCheckRowKind(const UpdateStatus& status, int row);

// Which artifact an INSTALL row selects; None for any other row. Paired with
// updateCheckRowKind above, so a row can never install the artifact next to the
// one it names.
UpdateTarget updateCheckRowTarget(const UpdateStatus& status, int row);

// The second yes. Names what is about to be replaced and what it is replaced with,
// and starts on NO: an install is never one press away from the row that offered
// it. `pick` is 0 = NO, 1 = YES.
void drawUpdateConfirm(Framebuffer& fb, UpdateTarget target, const char* fromVersion,
                       const char* toVersion, int pick);

// A running (or finished) install: which artifact, how far in, and what it cost if
// it failed. Progress is dual-coded (a bar AND the byte counts), so the screen
// still reports in grayscale. `net` names the join an install does for itself,
// which is the phase before any byte arrives.
void drawUpdateProgress(Framebuffer& fb, const InstallStatus& install,
                        const NetStatus& net);

// Where the USB flasher lives, derived from the manifest address this device
// already checks: the publish host serves both, so `.../manifest.json` becomes
// `.../flash/` and nobody has to configure the same host twice. A device pointed
// at a fork, or at a laptop, gets that host's flasher for free.
//
// False (and an empty `out`) when there is no source to derive from, or the
// result wouldn't fit: a device with nowhere to look has no page to offer, and
// the UPDATES screen already says so.
bool updateFlasherUrl(const char* manifestUrl, char* out, size_t cap);

// L3 USB-flasher QR, reached from the UPDATES screen's last row. Encodes the
// address updateFlasherUrl derives from `manifestUrl` and says the two things a
// scanner can't: that the page needs Chrome on a computer, and that A is held
// down while the cable goes in. C exits.
void drawUpdateQr(Framebuffer& fb, const char* manifestUrl);

// L3 'Pedia QR: real, scannable QR pages the player cycles with A, in step order.
// Page 0 = join the local AP (WIFI: payload), then the home-network setup page
// while none is stored, then the 'Pedia URL. Reached by turning the AP on
// (PEDIA AP → ON). The AP address is fixed (192.168.4.1), so every code is static.
// Whether a home network is stored, which is what drops the setup page.
enum class HomeNetwork : uint8_t { Unsaved, Saved };
void drawPediaQr(Framebuffer& fb, int page, HomeNetwork home);

// How many QR pages the carousel offers, so the input handler and the renderer
// agree on what A wraps at. The setup step drops out once a network is stored.
int pediaQrPages(HomeNetwork home);

// L3 Factory Reset (hidden). `scope` 0 = Reset Pet, 1 = Wipe Everything
// (A cycles). `holdFrac` (0..1) is the hold-B-to-commit fill (releasing aborts).
void drawFactoryReset(Framebuffer& fb, int scope, float holdFrac);
// The lines under the scope: what it loses, then what else it does.
constexpr int kFactoryResetLineCount = 3;
const char* factoryResetLine(int scope, int line);

} // namespace mal
