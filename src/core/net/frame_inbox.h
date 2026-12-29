// frame_inbox.h: radio frames waiting for the main loop. The receive callback runs in the Wi-Fi
// task and only copies bytes in; everything a frame leads to belongs to the main loop.
//
// A full inbox drops its OLDEST, since every frame it carries is repeated. Dropping moves the
// reader's end too, so NOTHING HERE IS SAFE TO CALL FROM TWO TASKS AT ONCE: the owner holds one
// lock across push and take (platform/esp32/net_link.h).
#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>

namespace mal {

template <size_t kFrameCap, int kDepth>
class FrameInbox {
public:
    struct Frame {
        uint8_t mac[6] = {0};
        uint8_t buf[kFrameCap] = {0};
        size_t len = 0;
    };

    // Keep a copy of one frame. One too long to hold is dropped.
    void push(const uint8_t* mac, const uint8_t* data, size_t len) {
        if (!mac || !data || len == 0 || len > kFrameCap) return;
        if (count_ == kDepth) dropOldest();
        Frame& f = frames_[(first_ + count_++) % kDepth];
        std::memcpy(f.mac, mac, sizeof(f.mac));
        std::memcpy(f.buf, data, len);
        f.len = len;
    }

    // Take the oldest frame. False when there is none.
    bool take(Frame* out) {
        if (count_ == 0) return false;
        *out = frames_[first_];
        dropOldest();
        return true;
    }

private:
    void dropOldest() {
        first_ = (first_ + 1) % kDepth;
        --count_;
    }

    Frame frames_[kDepth];
    int first_ = 0;
    int count_ = 0;
};

}  // namespace mal
