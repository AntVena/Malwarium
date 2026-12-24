#include "core/net/capture_session.h"

#include <sys/stat.h>

#include <cstdio>
#include <cstring>

namespace mal {

CaptureTarget::Frame CaptureTarget::take(const uint8_t bssid[6], bool known) {
    if (following_)
        return std::memcmp(bssid, bssid_, sizeof(bssid_)) == 0 ? Frame::Followed
                                                               : Frame::Ignored;
    if (known) return Frame::Ignored;
    std::memcpy(bssid_, bssid, sizeof(bssid_));
    following_ = true;
    return Frame::First;
}

void ChannelHopper::start(uint32_t nowMs) {
    at_ = 0;
    lastHopMs_ = nowMs;
    hold_.clear();
}

bool ChannelHopper::holdOn(int channel, uint32_t nowMs) {
    if (channel < 1 || channel > 14) return false;
    hold_ = Deadline::in(nowMs, kAuditEapolHoldMs);
    return true;
}

bool ChannelHopper::hop(uint32_t nowMs) {
    if (hold_.pending(nowMs) || nowMs - lastHopMs_ < kAuditChannelDwellMs) return false;
    lastHopMs_ = nowMs;
    at_ = (at_ + 1) % kAuditChannelCount;
    return true;
}

namespace {
// -1 when there is no such file.
long fileSize(const char* path) {
    struct stat st;
    return ::stat(path, &st) == 0 ? static_cast<long>(st.st_size) : -1;
}
}  // namespace

bool keepBetterCapture(const char* tmp, const char* target, uint32_t frames) {
    const long had = fileSize(target);
    if (frames == 0 || fileSize(tmp) <= had) {
        std::remove(tmp);
        return false;
    }
    if (had >= 0) std::remove(target);   // FatFS will not rename onto a file
    return std::rename(tmp, target) == 0;
}

}  // namespace mal
