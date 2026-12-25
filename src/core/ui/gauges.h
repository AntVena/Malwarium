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

// --- The fragmentation dither -----------------------------------------------
//
// Fragmentation is the one stat drawn as something still HAPPENING rather than as
// a level: its pixels are rolled fresh from `beat`, so the pattern reshuffles every
// repaint and the disk reads as actively garbling itself. Both screens that show
// fragmentation go through these two calls so they say it the same way: the FRAG
// gauge's frontier cell (drawGauge below) and Disk Decryption's played rows
// (decryption_screen.h). Anything else that grows a fragmentation read should join
// them here rather than rolling its own dither.
//
// Re-rolling is not decoration. Rolls can hit the same sub-cell, so 4 rolls light
// anywhere from 1 to 4 blocks. Held still, a screen shows the player a single draw
// and invites them to read it as the number; re-rolled per beat, the samples average
// back to the true figure over the frames they watch.

// Fills `lit` with `draws` rolls into a 3x3 grid, from `seed`. Rolls collide, so
// fewer than `draws` sub-cells light: the shortfall is RETURNED as the collision
// debt, which the gauge spends bleeding holes backward into the cell behind the
// frontier. Salt `seed` per site (cell index, row) or neighbouring dithers shuffle
// in lockstep and read as one flashing block rather than as noise.
int fragDitherPattern(bool lit[9], int draws, uint32_t seed);

// Paints a 3x3 sub-grid of `c` inside (x,y,w,h) per `lit` (row-major), absorbing
// any rounding at the far edge so the sub-cells tile the box exactly.
void drawSubGrid(Framebuffer& fb, int x, int y, int w, int h, const bool lit[9],
                 Rgb565 c);

// How a gauge colours its lit cells. The SHAPE channel is the same for all three,
// which is what keeps every gauge readable in grayscale.
enum class GaugeInk : uint8_t {
    Zone,       // the zone's danger colour
    // Purple->pink by position. The frontier cell (the leftover value % 10) breaks into a
    // 3x3 sub-grid seeded from `beat`, and a collision "debt" from that roll can bleed
    // backward into the previous solid cell as a few dark holes: Fragmentation's
    // glitchy, garbled edge instead of a hard stop.
    FragRamp,
    // INK, for a quantity with no danger meaning of its own. The combat screen's rival
    // Health is the case: the same amount of it is good news or bad depending on which
    // side of the fight you are reading it from, so it is drawn neutral while the pet's
    // own gauge beneath keeps the danger ramp.
    Neutral,
};

// Where the ~1Hz Critical pulse is in its cycle: pulseAt reads it off the heartbeat. Only
// a Critical reading dims on Dim.
enum class PulsePhase : uint8_t { Bright, Dim };
constexpr PulsePhase pulseAt(int beat) {
    return ((beat / 2) & 1) == 0 ? PulsePhase::Bright : PulsePhase::Dim;
}

// Segmented 10-cell gauge in the box (x,y,w,h). `value` 0..100 sets lit cells
// (floor(value/10), and never none while there is any left). Vitality/Hazard polarity is
// already baked into `zone`.
struct GaugeReading {
    int value;
    Zone zone;
    GaugeInk ink = GaugeInk::Zone;
    PulsePhase pulse = PulsePhase::Bright;
};
void drawGauge(Framebuffer& fb, const Rect& box, const GaugeReading& reading,
               int beat = 0);

// Care-mistake budget: 2 Good pips, a gate divider, 3 Bad pips. `mistakes` 0..5. At
// the dying count the lit pips pulse with `pulse`.
void drawCarePips(Framebuffer& fb, int x, int y, int mistakes, PulsePhase pulse);

// 4 lifecycle nodes; `current` is bright + named, past lit, future dim.
void drawStageIndicator(Framebuffer& fb, int x, int y, int w, Stage current);

// UI_PROGRESS_BAR: a single "fills up / counts down" bar, sharing the
// gauge visual language. `t` 0..1 sets the fill; `c` is the fill colour. The
// frame + remaining track read in grayscale (shape channel), so a partial bar
// is legible without colour. Reused by feeding, MAINT processes, the Lockout
// countdown, etc.
void drawProgressBar(Framebuffer& fb, const Rect& bar, float t, Rgb565 c);
// How many px of it are filled, from the first one inside its frame: for a mark laid over a
// bar that has to be seen on either side of the fill.
int barFillW(const Rect& bar, float t);
// The bar with a few ink-white flecks dithered into the fill's leading edge, reseeded per
// `beat` so they shimmer in place: the same "can't show past its own cap" cue as the
// Fragmentation frontier glitch (drawGauge above), for a bar whose backing value can
// exceed 100% of what it can render (e.g. a shield pool bigger than max health).
void drawChurningBar(Framebuffer& fb, const Rect& bar, float t, Rgb565 c, int beat);

// Difficulty pips: `filled` of `total`, accent diamonds for the tier and hollow track
// diamonds for the rest (UI_DIFFICULTY_PIPS), so it reads in grayscale by count and
// fill. `total` is the scale the count is read against: 3 for an encounter's
// difficulty, kAreaCount for a ladder depth, so the same widget answers "how deep" and
// "how hard" without either pretending to be the other's scale.
void drawDifficultyPips(Framebuffer& fb, int x, int y, int filled, int total);

}  // namespace mal
