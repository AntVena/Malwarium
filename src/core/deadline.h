// deadline.h: a moment a millisecond clock will reach, and the one place that compares the
// two. Whatever ends at a set time (a timed buff, a lockout, a readout) holds one of these.
//
// The clocks are 32-bit and start again from zero every 49.7 days, the boot clock and the
// awake-time clock (Game::lifetimeUptimeMs) alike, so `now >= then` is wrong across the
// wrap: it ends a timer at once, or leaves it running for weeks. Elapsed time is a plain
// unsigned subtraction and needs none of this.
#pragma once

#include <cstdint>

namespace mal {

class Deadline {
public:
    // The furthest ahead a deadline may be set. Anything further off is one that passed,
    // read again as the clock comes back round.
    static constexpr uint32_t kMaxMs = 24u * 60u * 60u * 1000u;

    constexpr Deadline() = default;
    // `ms` from `nowMs`, up to kMaxMs.
    static constexpr Deadline in(uint32_t nowMs, uint32_t ms) {
        const uint32_t at = nowMs + (ms < kMaxMs ? ms : kMaxMs);
        return Deadline(at ? at : 1u);
    }
    // The save's word for it: the clock reading it falls on, 0 for none.
    static constexpr Deadline loaded(uint32_t atMs) { return Deadline(atMs); }
    constexpr uint32_t saved() const { return atMs_; }

    constexpr bool isSet() const { return atMs_ != 0; }
    // How long is left: 0 once it is reached, or with none set.
    constexpr uint32_t leftMs(uint32_t nowMs) const {
        const uint32_t left = atMs_ - nowMs;
        return isSet() && left <= kMaxMs ? left : 0;
    }
    constexpr bool pending(uint32_t nowMs) const { return leftMs(nowMs) > 0; }

    void clear() { atMs_ = 0; }
    // Forget one that has been reached. Whoever keeps a deadline for longer than its use
    // calls this as the clock runs, so it cannot come due a second time a wrap later.
    void lapse(uint32_t nowMs) {
        if (!pending(nowMs)) clear();
    }

private:
    explicit constexpr Deadline(uint32_t atMs) : atMs_(atMs) {}
    uint32_t atMs_ = 0;
};

}  // namespace mal
