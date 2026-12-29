// gauges.h: the engine-drawn pieces that show an amount or a place in a sequence.
//   UI_GAUGE         10-cell segmented bar (dual-coded: fill level + zone colour)
//   UI_PROGRESS_BAR  a single bar that fills or counts down
//   UI_CARE_PIPS     2 Good + gate + 3 Bad mistake budget
//   UI_STAGE_INDICATOR  4 lifecycle nodes
//   UI_DIFFICULTY_PIPS  so many of so many
#pragma once

#include "core/content/defs.h"
#include "core/model/pet_model.h"   // Zone
#include "core/render/canvas.h"     // Rect
#include "core/render/color.h"

namespace mal {

class Framebuffer;

// --- The fragmentation dither ---
// Fragmentation is drawn as something still HAPPENING: rolled fresh from `beat`, so the disk reads
// as garbling itself. Every screen that shows it draws through these two (drawGauge's frontier
// cell, decryption_screen.h's played rows). The re-roll is also what makes it true: 4 rolls light 1
// to 4 blocks, so one frame held still is a wrong number, and the frames average to the right one.

// `draws` rolls into a 3x3 grid. Rolls collide, and the shortfall is RETURNED: the gauge spends it
// as holes in the cell behind the frontier. Salt `seed` per site, or neighbours shuffle in step and
// read as one flashing block.
int fragDitherPattern(bool lit[9], int draws, uint32_t seed);

// The far row and column absorb the rounding, so the sub-cells tile the box.
void drawSubGrid(Framebuffer& fb, int x, int y, int w, int h, const bool lit[9],
                 Rgb565 c);

// How a gauge colours its lit cells. The shape is the same for all, so each reads in grayscale.
enum class GaugeInk : uint8_t {
    Zone,       // the zone's danger colour
    // Purple to pink by position, with the dither above on the leftover value % 10.
    FragRamp,
    // No danger meaning of its own. The rival's Health in a fight: low is good news from one side
    // of it and bad from the other.
    Neutral,
};

// The ~1Hz Critical pulse. Only a Critical reading dims on Dim.
enum class PulsePhase : uint8_t { Bright, Dim };
constexpr PulsePhase pulseAt(int beat) {
    return ((beat / 2) & 1) == 0 ? PulsePhase::Bright : PulsePhase::Dim;
}

// `value` 0..100 lights floor(value/10) cells, and never none while there is any left. The polarity
// (vitality or hazard) is already in `zone`.
struct GaugeReading {
    int value;
    Zone zone;
    GaugeInk ink = GaugeInk::Zone;
    PulsePhase pulse = PulsePhase::Bright;
};
void drawGauge(Framebuffer& fb, const Rect& box, const GaugeReading& reading,
               int beat = 0);

// 2 Good pips, a gate, 3 Bad. `mistakes` 0..5; at the dying count the lit pips follow `pulse`.
void drawCarePips(Framebuffer& fb, int x, int y, int mistakes, PulsePhase pulse);

// `current` is bright and named, the past lit, the future dim.
void drawStageIndicator(Framebuffer& fb, int x, int y, int w, Stage current);

// One bar that fills or counts down. `t` 0..1.
void drawProgressBar(Framebuffer& fb, const Rect& bar, float t, Rgb565 c);
// Px of it filled, from the first inside the frame: for a mark laid over a bar that has to be seen
// on either side of the fill.
int barFillW(const Rect& bar, float t);
// Its leading edge shimmers per `beat`: the bar is full and there is more than it can show, such as
// a shield pool past max Health.
void drawChurningBar(Framebuffer& fb, const Rect& bar, float t, Rgb565 c, int beat);

// Solid diamonds for `filled`, hollow for the rest of `total`: 3 for an encounter's difficulty,
// kAreaCount for a ladder depth.
void drawDifficultyPips(Framebuffer& fb, int x, int y, int filled, int total);

}  // namespace mal
