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

const char* uiModeName(UiMode m);

// content_themes.h's rows, each with a strip of swatches in ITS OWN colours: a theme can only be
// judged by looking. That goes for a locked one too, which A still reaches, since the line under
// the header says how it is earned. `unlockedMask` is a bit per row.
void drawThemePicker(Framebuffer& fb, int pick, int equipped, uint32_t unlockedMask);

// Row 0 is AUTO, the pet's own home, and then content_backgrounds.h's rows. Bit (row - 1) of
// `ownedMask` is whether that one is earned. A reaches the locked ones too, to read how.
void drawBackgrounds(Framebuffer& fb, int pick, uint32_t ownedMask, int equipped,
                     int beat);

void drawUiModeToggle(Framebuffer& fb, int pick, UiMode current);

void drawBrightness(Framebuffer& fb, int pick, int current);

void drawVolume(Framebuffer& fb, int pick, int current);

void drawSoundMode(Framebuffer& fb, int pick, SoundMode current);

// NONE, then a row for each area's Title. -1 is NONE in `focusSector` and in `equippedSector`, and
// `unlockedMask` is a bit per area. A locked one cannot be picked.
void drawTitles(Framebuffer& fb, int focusSector, uint32_t unlockedMask,
                int equippedSector, int beat);

// OFF, SCAN, or SCAN+CAPTURE, one ladder because capture needs the scan. It carries the
// authorized-use notice, since the last of them writes captured frames to the card.
void drawAuditMode(Framebuffer& fb, int pick, int current);

enum class OnOff : uint8_t { Off, On };

// Names the network and the page to open.
void drawApToggle(Framebuffer& fb, int pick, OnOff current);

// The LINK modes in order, then HOME NET. Its copy leads with what it TRANSMITS, because announcing
// who you are is a different thing to agree to than listening.
struct LinkNotes {
    const char* homeNet = "";   // the network RESPONSIVE guards; empty = none chosen
    int beat = 0;               // scrolls a long name
    // With the audit scan off, LINK has no radio time to borrow and only works while PEERS is open.
    bool peersOnly = false;
};
constexpr int kLinkHomeRow = kLinkModeCount;
void drawLinkMode(Framebuffer& fb, int pick, int current, const LinkNotes& notes);

} // namespace mal
