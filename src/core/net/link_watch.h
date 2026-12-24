// link_watch.h: LINK's RESPONSIVE mode, which guards the home network without holding the
// radio on for it.
//
// It works because of who pays. A flag holder has the radio on for its whole window and
// beacons every second (net_link.h), so a guard only has to listen for a little over one
// beacon in every period to hear it. The guard sends nothing until it has heard one. Then it
// is AWAKE: it announces itself as LINK ON does and listens more often, until nobody has
// played for kLinkWatchAwakeMs.
//
// PURE: Game ticks it and reads it (homeWatchTick, game_flag.cpp); the radio is the device
// tier's.
#pragma once

#include <cstdint>

#include "core/deadline.h"
#include "tunables.h"

namespace mal {

// Save wire numbers (v37).
enum class LinkMode : uint8_t { Off = 0, On = 1, Responsive = 2 };
constexpr int kLinkModeCount = 3;

class LinkWatch {
public:
    void tick(uint32_t nowMs) {
        if (awake_ && nowMs - lastPlayMs_ >= kLinkWatchAwakeMs) awake_ = false;
        if (!running_ || nowMs - listenMs_ >= period()) {
            running_ = true;
            listenMs_ = nowMs;
        }
        listening_ = nowMs - listenMs_ < kLinkWatchListenMs;
    }

    // Another job needs the radio unbroken. Whether the watch is awake is kept.
    void pause() { running_ = listening_ = false; }

    void notePlay(uint32_t nowMs) {
        awake_ = true;
        lastPlayMs_ = nowMs;
    }

    bool awake() const { return awake_; }
    bool listening() const { return listening_; }

    // How long the device may sleep before the next listen; UINT32_MAX = none is due.
    uint32_t msUntilListen(uint32_t nowMs) const {
        if (!running_) return UINT32_MAX;
        const uint32_t since = nowMs - listenMs_;
        return listening_ || since >= period() ? 0 : period() - since;
    }

private:
    uint32_t period() const { return awake_ ? kLinkWatchAwakePeriodMs : kLinkWatchPeriodMs; }

    bool running_ = false;
    bool listening_ = false;
    bool awake_ = false;
    uint32_t listenMs_ = 0;    // when the current period's listen began
    uint32_t lastPlayMs_ = 0;
};

// A flag on the home network that somebody else is holding: what the home screen shows while
// there is still time to take it back.
struct HomeFlag {
    uint64_t holder = 0;       // packPeerKey form
    uint32_t nonce = 0;
    Deadline ends;
    char tag[kHackerTagMax + 1] = {0};
};

}  // namespace mal
