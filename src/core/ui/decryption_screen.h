// decryption_screen.h: DISK DECRYPTION, the Ransomware line's hatch minigame.
//
// One screen for the whole game: the history, the row being built, and the verdict.
// Every played row stays on it, because the deduction is the game and nothing here is
// worth deducing off memory.
//
// The rules are core/model/disk_decryption.h; this file is the board and the copy.
#pragma once

#include <cstdint>

#include "core/model/disk_decryption.h"   // DecryptHints

namespace mal {

class Framebuffer;
class DiskDecryption;

// Where the board is played. Arcade swaps the prize line, which is otherwise priced in
// incubation a cabinet run doesn't have.
enum class DecryptStakes : uint8_t { Hatch, Arcade };

// The board. `beat` re-rolls the corruption dither on every repaint: a played row's damage is rolls
// into a 3x3 grid that may collide, so ONE frame is a sample, and animating it lets the eye average
// them back into the number. The FRAG gauge (gauges.h) draws the same stat the same way.
void drawDiskDecryption(Framebuffer& fb, const DiskDecryption& d, DecryptHints hints,
                        DecryptStakes stakes, int beat);

}  // namespace mal
