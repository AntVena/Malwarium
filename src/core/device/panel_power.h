// panel_power.h: when the panel dims and goes dark, and how long the whole device may sleep
// once it has.
//
// platform/esp32/main.cpp drives the backlight, the panel and the sleep off these.
#pragma once

#include <cstdint>

namespace mal {

enum class PanelState : uint8_t { Lit, Dimmed, Dark };

struct PanelTimes {
    uint32_t dimMs;     // 0 = never dims on the way
    uint32_t darkMs;    // 0 = never goes dark
};

class PanelPower {
public:
    explicit constexpr PanelPower(const PanelTimes& t) : times_(t) {}

    PanelState state() const { return state_; }
    bool dark() const { return state_ == PanelState::Dark; }

    // A press, an alert or a job on screen: fully lit again. Returns what it was, since a
    // press on a dark panel only wakes it.
    PanelState noteActivity(uint32_t nowMs) {
        const PanelState was = state_;
        lastMs_ = nowMs;
        state_ = PanelState::Lit;
        return was;
    }

    // `held`: something on screen is being read hands-off, so the wait starts over once it
    // is done. A dark panel stays dark either way. True when the state changed.
    bool tick(uint32_t nowMs, bool held) {
        if (dark()) return false;
        if (held) lastMs_ = nowMs;
        const uint32_t idle = nowMs - lastMs_;
        const PanelState now = times_.darkMs > 0 && idle >= times_.darkMs  ? PanelState::Dark
                               : times_.dimMs > 0 && idle >= times_.dimMs ? PanelState::Dimmed
                                                                          : PanelState::Lit;
        const bool changed = now != state_;
        state_ = now;
        return changed;
    }

private:
    PanelTimes times_;
    uint32_t lastMs_ = 0;
    PanelState state_ = PanelState::Lit;
};

// What the main loop knows as it decides whether to park the processor.
struct IdleReadings {
    bool panelDark = false;
    bool radioInUse = false;
    bool usbHost = false;      // one is attached, or a wake is too recent to tell
    bool soundPlaying = false;
    // Until the next thing that has to happen on time. UINT32_MAX = nothing is booked.
    uint32_t msToRadio = UINT32_MAX;
    uint32_t msToDeadline = UINT32_MAX;
};

// How long the device may sleep, up to `longestMs`. 0 = stay up.
constexpr uint32_t idleSleepMs(const IdleReadings& r, uint32_t longestMs) {
    if (!r.panelDark || r.radioInUse || r.usbHost || r.soundPlaying) return 0;
    const uint32_t due = r.msToRadio < r.msToDeadline ? r.msToRadio : r.msToDeadline;
    return due < longestMs ? due : longestMs;
}

}  // namespace mal
