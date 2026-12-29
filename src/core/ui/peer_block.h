// peer_block.h: one operator as LINK and PEERS list them, and the note both close on.
#pragma once

#include "core/net/airwaves.h"       // PeerRow
#include "core/ui/button_hints.h"    // kHackerHintRuleY
#include "core/ui/layout.h"          // kLineH
#include "core/ui/widgets.h"         // RowFocus

namespace mal {

class Framebuffer;

// Tag, pet and crew, with the cursor when focused. The right end of the tag line is the list's own.
constexpr int kPeerBlockH = kLineH * 3 + 6;

// The note LINK and PEERS close on while linkAmbientStarved: ambient discovery borrows the
// audit scan's radio window, so with the scan off the toggle works and finds nobody. Said, so
// the device does not look broken. A list on the same screen ends above kAmbientNoteY.
constexpr int kAmbientNoteY = kHackerHintRuleY - 8;
void drawAmbientNote(Framebuffer& fb);
void drawPeerBlock(Framebuffer& fb, const PeerRow& row, int y, RowFocus focus);

}  // namespace mal
