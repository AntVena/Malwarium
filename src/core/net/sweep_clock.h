// sweep_clock.h: when a Wi-Fi sweep is due, and when to stop waiting for one.
//
// A sweep's results arrive in two steps. The driver stops sweeping, and only later is the
// count posted; in between, asking for it answers "failed". Believing that early throws the
// results away as they land, so a negative count is only believed once a sweep has had far
// longer than one could take.
#pragma once

#include <cstdint>

namespace mal {

enum class SweepResult : uint8_t { Waiting, Landed, GaveUp };

// One sweep in flight.
class SweepWait {
public:
    explicit constexpr SweepWait(uint32_t timeoutMs) : timeoutMs_(timeoutMs) {}

    void begin(uint32_t nowMs) { running_ = true; startMs_ = nowMs; }
    void cancel() { running_ = false; }
    bool running() const { return running_; }

    // `count` is the radio's answer: how many networks, or negative for none yet.
    SweepResult settle(int count, uint32_t nowMs) {
        if (count < 0 && nowMs - startMs_ < timeoutMs_) return SweepResult::Waiting;
        running_ = false;
        return count < 0 ? SweepResult::GaveUp : SweepResult::Landed;
    }

private:
    uint32_t timeoutMs_;
    uint32_t startMs_ = 0;
    bool running_ = false;
};

struct SweepTimes {
    uint32_t intervalMs;
    uint32_t jitterMs;    // each gap is drawn this far either side of the interval
    uint32_t timeoutMs;
    uint32_t retryMs;     // the gap after a sweep that never reported
};

// Sweeps on a schedule, with the radio free in the gaps.
class SweepClock {
public:
    explicit constexpr SweepClock(const SweepTimes& t)
        : times_(t), gapMs_(t.intervalMs), wait_(t.timeoutMs) {}

    // `asked`: somebody wants one now, whatever the schedule says.
    bool due(uint32_t nowMs, bool asked) const {
        return asked || nowMs - lastMs_ >= gapMs_;
    }
    bool wantsRadio(uint32_t nowMs, bool asked) const {
        return wait_.running() || due(nowMs, asked);
    }
    uint32_t msUntilNext(uint32_t nowMs, bool asked) const {
        return wantsRadio(nowMs, asked) ? 0 : gapMs_ - (nowMs - lastMs_);
    }
    bool sweeping() const { return wait_.running(); }

    void begin(uint32_t nowMs) { wait_.begin(nowMs); }
    // The radio went to somebody else: the sweep is lost and is still due.
    void cancel() { wait_.cancel(); }
    // The next look at the clock is due, however long ago the last sweep was.
    void bringForward(uint32_t nowMs) { lastMs_ = nowMs - gapMs_; }

    // `roll` picks the gap to the next one.
    SweepResult settle(int count, uint32_t nowMs, uint32_t roll) {
        const SweepResult r = wait_.settle(count, nowMs);
        if (r == SweepResult::Waiting) return r;
        lastMs_ = nowMs;
        gapMs_ = r == SweepResult::GaveUp
                     ? times_.retryMs
                     : times_.intervalMs - times_.jitterMs + roll % (2 * times_.jitterMs + 1);
        return r;
    }

private:
    SweepTimes times_;
    uint32_t gapMs_;
    uint32_t lastMs_ = 0;
    SweepWait wait_;
};

}  // namespace mal
