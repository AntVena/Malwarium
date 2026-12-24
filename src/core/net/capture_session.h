// capture_session.h: what one powered-up capture decides, apart from the radio and the card.
//
// A session follows one network, waits on its channel once it is heard, and keeps its file
// only if it beats the one already on the card. platform/esp32/net_capture.h owns the radio
// and asks these.
#pragma once

#include <cstdint>

#include "core/deadline.h"
#include "tunables.h"

namespace mal {

// Which network a session is following: the first one heard that is not already credited.
class CaptureTarget {
public:
    enum class Frame : uint8_t {
        Ignored,   // another network's, or one whose handshake is already credited
        First,     // the first from a network worth following: a file opens for it
        Followed,  // more from the network being followed
    };

    // `known`: this network's handshake is already in the ledger.
    Frame take(const uint8_t bssid[6], bool known);
    void reset() { following_ = false; }

private:
    bool following_ = false;
    uint8_t bssid_[6] = {0};
};

// Rotates the audit channels, except while an exchange just heard is being waited out.
class ChannelHopper {
public:
    // Back to the first channel, which the caller tunes to.
    void start(uint32_t nowMs);
    int channel() const { return kAuditChannels[at_]; }

    // Heard on `channel`: stay there for the rest of the exchange. False when that is no
    // channel to tune to.
    bool holdOn(int channel, uint32_t nowMs);

    // Whether it is time to move, in which case channel() is the new one.
    bool hop(uint32_t nowMs);

private:
    int at_ = 0;
    uint32_t lastHopMs_ = 0;
    Deadline hold_;
};

// Moves a sealed capture from `tmp` onto `target` if it holds any frame and is larger than
// what is there, since a larger file is a more complete handshake. Otherwise `tmp` is
// removed and `target` stands. True when the new one was kept.
bool keepBetterCapture(const char* tmp, const char* target, uint32_t frames);

}  // namespace mal
