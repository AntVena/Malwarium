// download_meter.h: how far a download of a known size has got, and whether it is dead.
#pragma once

#include <cstddef>
#include <cstdint>

namespace mal {

class DownloadMeter {
public:
    enum class State : uint8_t { Arriving, Complete, CutShort };

    void begin(uint32_t total, uint32_t nowMs) {
        total_ = total;
        received_ = 0;
        lastByteMs_ = nowMs;
    }

    // How much of the `avail` bytes waiting to read into a buffer of `cap`: never past the
    // declared size, whatever the host goes on to send.
    size_t want(size_t avail, size_t cap) const {
        size_t n = avail < cap ? avail : cap;
        const uint32_t left = total_ - received_;
        return n < left ? n : left;
    }

    void took(size_t n, uint32_t nowMs) {
        received_ += static_cast<uint32_t>(n);
        lastByteMs_ = nowMs;
    }

    // Asked when nothing more could be read this pass. `open`: the host is still connected.
    State state(bool open, uint32_t nowMs, uint32_t stallMs) const {
        if (received_ >= total_) return State::Complete;
        return open && nowMs - lastByteMs_ < stallMs ? State::Arriving : State::CutShort;
    }

    uint32_t received() const { return received_; }
    uint32_t total() const { return total_; }

private:
    uint32_t total_ = 0;
    uint32_t received_ = 0;
    uint32_t lastByteMs_ = 0;
};

}  // namespace mal
