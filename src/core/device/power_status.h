// power_status.h: the battery, pushed by the platform tier to Game::setPowerStatus. The ADC is the
// device's; the maths is here, where a gate can reach it. With no battery `present` stays false.
//
// The pack sags while the radio transmits, so readings of an unchanged battery differ by several
// points. smoothBatteryPercent settles them into one number, and batteryLevelStable keeps the glyph
// from flickering when that sits on a band edge.
#pragma once

#include <cstdint>

#include "core/is_index.h"

namespace mal {

struct PowerStatus {
    bool present = false;   // is a real battery-monitor reading available?
    bool charging = false;  // external power in AND actively charging (CHG_STAT low)
    int  percent = -1;      // 0..100 estimate, or -1 when unknown/absent
};

// Rough charge from a 1S Li-ion pack's millivolts: a straight line from 3.30 V empty to 4.20 V
// full, which is good enough to read "how full" at a glance.
inline int batteryPercentFromMilliVolts(int packMilliVolts) {
    constexpr int kEmptyMv = 3300;
    constexpr int kFullMv  = 4200;
    int pct = (packMilliVolts - kEmptyMv) * 100 / (kFullMv - kEmptyMv);
    if (pct < 0) pct = 0;
    if (pct > 100) pct = 100;
    return pct;
}

// At or below this a battery is worth doing something about. Shared, so the BATT line and the
// Hacker face's glyph raise the alarm together.
inline constexpr int kBatteryLowPct = 15;

// --- The glyph's fill levels ------------------------------------------------
//
// ICON_SYS_BATTERY has this many frames, from an empty shell to a full one. The level IS the
// non-colour channel, so a tint may only repeat what the fill and the percentage already say.
inline constexpr int kBatteryLevels = 5;

// The lowest percentage that reads as each level. Uneven: "nearly flat" is the reading a player
// acts on, and nobody acts on 90% against 100%.
inline constexpr int kBatteryLevelFloorPct[kBatteryLevels] = {0, 10, 35, 60, 85};

// How far past a band edge the percentage must travel before the glyph follows it.
// Without this a reading resting on an edge alternates fills every sample, which
// reads as a fault rather than as a battery.
inline constexpr int kBatteryLevelHysteresisPct = 3;

// Which fill a percentage reads as, ignoring whatever is on screen now.
inline int batteryLevel(int percent) {
    int lvl = 0;
    for (int i = kBatteryLevels - 1; i > 0; --i) {
        if (percent >= kBatteryLevelFloorPct[i]) { lvl = i; break; }
    }
    return lvl;
}

// Which fill to DRAW. `shown` is the level on screen, or -1 for none, when the fresh one lands as
// it is. Otherwise it moves only once the percentage clears the edge by the hysteresis margin, so a
// reading hovering on an edge does not flicker.
inline int batteryLevelStable(int percent, int shown) {
    const int fresh = batteryLevel(percent);
    if (!isIndex(shown, kBatteryLevels)) return fresh;
    if (fresh == shown) return shown;
    if (fresh > shown)  // rising: clear the floor of the level above by the margin
        return percent >= kBatteryLevelFloorPct[shown + 1] + kBatteryLevelHysteresisPct
                   ? fresh : shown;
    // falling: drop below this level's own floor by the margin
    return percent < kBatteryLevelFloorPct[shown] - kBatteryLevelHysteresisPct
               ? fresh : shown;
}

// Fold a fresh sample into the running reading, a quarter at a time, so one noisy sample moves it a
// few points and a real change settles within a handful. `prev` is -1 with no history: the first
// sample, or the first in kBatteryHistoryMs, lands as it is.
//
// The rounding guard is needed: (50*3 + 51)/4 truncates to 50 forever, so a reading one point from
// the truth would never arrive.
inline constexpr uint32_t kBatteryHistoryMs = 5u * 60 * 1000;
inline int smoothBatteryPercent(int prev, int sample) {
    if (prev < 0 || prev > 100) return sample;
    const int blended = (prev * 3 + sample + 2) / 4;
    if (blended == prev && sample != prev) return prev + (sample > prev ? 1 : -1);
    return blended;
}

// Where a CFG > DEVICE > TRAVEL MODE job stands. Idle is the confirm question; Requested is latched
// from the yes until the device sleeps, which is a reset; NotSaved is a yes that no save would land
// for, so the device stayed awake.
enum class TravelSleepState : uint8_t { Idle, Requested, NotSaved };

} // namespace mal
