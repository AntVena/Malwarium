// cfg_pickers.h: the CFG screens that choose one value out of a list or a ladder: how the
// device looks and sounds, what the pet stands in, the Title on the tag, and the three radio
// modes. Each says what is focused (`pick`) and what is in force, and draws the second as
// ACTIVE, so the two never have to be told apart by colour.
#pragma once

#include <cstdint>

#include "core/audio/sound.h"
#include "core/net/link_watch.h"   // LinkMode
#include "core/ui/ui_state.h"      // UiMode

namespace mal {

class Framebuffer;

// Human-readable UI Mode label (the DEVICE row, System Info and the picker).
const char* uiModeName(UiMode m);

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

} // namespace mal
