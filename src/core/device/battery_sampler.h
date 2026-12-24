// battery_sampler.h: when to take a fresh battery reading.
//
// Charge moves over hours, so readings are far apart. Two things want them: a screen that
// draws the battery, which should show it as of now when it comes up, and the radio, which
// the low-battery guard (core/net/radio_choice.h) takes off a listening device. A capture runs
// with the panel dark in a pocket, so the radio's need does not depend on the screen.
#pragma once

#include <cstdint>

namespace mal {

// Who is looking at the reading. A dark panel shows nothing.
struct BatteryReaders {
    bool sysInfo = false;
    bool hackerFace = false;
    bool radioInUse = false;
};

class BatterySampler {
public:
    explicit constexpr BatterySampler(uint32_t everyMs) : everyMs_(everyMs) {}

    // True when a reading is wanted this pass; it is taken as read.
    bool due(const BatteryReaders& r, uint32_t nowMs) {
        const bool cameUp = (r.sysInfo && !was_.sysInfo) || (r.hackerFace && !was_.hackerFace);
        was_ = r;
        const bool read = r.sysInfo || r.hackerFace || r.radioInUse;
        if (!cameUp && !(read && nowMs - lastMs_ >= everyMs_)) return false;
        lastMs_ = nowMs;
        return true;
    }

private:
    uint32_t everyMs_;
    uint32_t lastMs_ = 0;
    BatteryReaders was_;
};

}  // namespace mal
