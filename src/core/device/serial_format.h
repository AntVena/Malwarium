// serial_format.h: the browser flasher's request to erase the SD card, as it arrives down
// the cable. platform/esp32/main.cpp documents the exchange and does the erasing.
#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>

namespace mal {

class SerialFormatAsk {
public:
    static constexpr const char* kCommand = "MALSD FORMAT";
    // The window after boot in which the command counts, once per boot. The operator has
    // just plugged the device in on purpose, and nothing left talking to the port later in
    // the session can wipe the card.
    static constexpr uint32_t kWindowMs = 120000;

    // One byte off the port. True once a line that is exactly the command has ended; any
    // other line is dropped.
    bool feed(char c) {
        if (c == '\r' || c == '\n') {
            const bool asked = !overlong_ && len_ == std::strlen(kCommand) &&
                               std::memcmp(line_, kCommand, len_) == 0;
            len_ = 0;
            overlong_ = false;
            return asked;
        }
        if (len_ < sizeof(line_)) line_[len_++] = c;
        else overlong_ = true;
        return false;
    }

    // `uptimeMs` is time since boot, and once refused for lateness it is refused for good.
    bool allowed(uint32_t uptimeMs) {
        if (uptimeMs > kWindowMs) spent_ = true;
        return !spent_;
    }
    void spend() { spent_ = true; }

private:
    char line_[24];
    size_t len_ = 0;
    bool overlong_ = false;
    bool spent_ = false;
};

}  // namespace mal
