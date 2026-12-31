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

// Who is looking, with nobody pressing. `Read`: something on screen is being read hands-off, so the
// wait starts over once it is done. `Walk`: a pet out in EXPLORE, watched a while and then left.
enum class PanelWatch : uint8_t { None, Walk, Read };

class PanelPower {
public:
    constexpr PanelPower(const PanelTimes& idle, const PanelTimes& walk)
        : idle_(idle), walk_(walk) {}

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

    // A dark panel stays dark whoever is looking. True when the state changed.
    bool tick(uint32_t nowMs, PanelWatch watch) {
        if (dark()) return false;
        if (watch == PanelWatch::Read) lastMs_ = nowMs;
        const PanelTimes& times = watch == PanelWatch::Walk ? walk_ : idle_;
        const uint32_t idle = nowMs - lastMs_;
        const PanelState now = times.darkMs > 0 && idle >= times.darkMs  ? PanelState::Dark
                               : times.dimMs > 0 && idle >= times.dimMs ? PanelState::Dimmed
                                                                        : PanelState::Lit;
        const bool changed = now != state_;
        state_ = now;
        return changed;
    }

private:
    PanelTimes idle_;
    PanelTimes walk_;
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
