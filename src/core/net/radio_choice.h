// radio_choice.h: which one consumer gets the radio, out of everything that wants it now.
//
// Priority: UPDATE > AP > LINK > CAPTURE > SCAN. Why each sits where it does is told beside
// the hardware, in platform/esp32/radio_arbiter.h, which fills in the claims and carries the
// answer out.
#pragma once

#include "core/device/power_status.h"
#include "core/device/radio_status.h"
#include "tunables.h"

namespace mal {

struct RadioClaims {
    bool update = false;
    bool ap = false;
    bool link = false;
    bool capture = false;
    bool scan = false;
    // A sweep was asked for by name, rather than coming round on the schedule.
    bool sweepAsked = false;
    // Ambient LINK is still using the radio the last sweep left up.
    bool linkWindow = false;
};

// Listening for a handshake holds the receiver open, so a low battery refuses it. A battery
// that is charging, absent or unread never does.
inline bool batteryAllowsCapture(const PowerStatus& p) {
    if (!p.present || p.charging || p.percent < 0) return true;
    return p.percent >= kAuditMinBatteryPct;
}

inline RadioOwner chooseRadioOwner(const RadioClaims& c, const PowerStatus& power) {
    if (c.update) return RadioOwner::Update;
    if (c.ap) return RadioOwner::Ap;
    // A flag challenge is matched against the scan and a held flag is checked against it,
    // so LINK, which would keep the scan stale, lets one asked-for sweep go first.
    if (c.link) return c.sweepAsked && c.scan ? RadioOwner::Scan : RadioOwner::Link;
    if (c.capture && batteryAllowsCapture(power)) return RadioOwner::Capture;
    if (c.scan || c.linkWindow) return RadioOwner::Scan;
    return RadioOwner::None;
}

}  // namespace mal
