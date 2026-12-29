// battery_esp32.h: the battery and charge reader: the pack voltage off BAT_ADC (behind a 3:1
// divider) and the ETA6098 charge pin (open-drain, LOW while charging). The maths is
// core/device/power_status.h's. An absent reading on a board without either.
#pragma once

#include <Arduino.h>

#include "config.h"
#include "core/device/power_status.h"

namespace mal {

inline void beginBattery() {
#if BATTERY_MONITOR_ENABLED && defined(PIN_CHARGE_STAT) && (PIN_CHARGE_STAT >= 0)
    // STAT is open-drain; pull it up so "not charging" reads a clean HIGH.
    pinMode(PIN_CHARGE_STAT, INPUT_PULLUP);
#endif
}

inline PowerStatus readPowerStatus() {
    PowerStatus s;
#if BATTERY_MONITOR_ENABLED && (PIN_BATTERY_ADC >= 0)
    s.present = true;
    // analogReadMilliVolts is calibrated per-chip; scale by the divider to get
    // the true pack voltage, then map to a rough SoC (shared portable helper).
    const int packMv =
        static_cast<int>(analogReadMilliVolts(PIN_BATTERY_ADC) * BATTERY_ADC_DIVIDER);
    s.percent = batteryPercentFromMilliVolts(packMv);
#  if defined(PIN_CHARGE_STAT) && (PIN_CHARGE_STAT >= 0)
    s.charging = (digitalRead(PIN_CHARGE_STAT) == LOW);  // ETA6098: LOW = charging
#  endif
#endif
    return s;
}

} // namespace mal
