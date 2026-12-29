// pcap_sd_esp32.h: the PcapSink that writes a capture (core/net/pcap.h) to the mounted card.
// net_capture.h feeds it.
#pragma once

#include "config.h"

#if SD_ENABLED && SD_USE_SDMMC
#  include <cstdio>
#  include <unistd.h>   // fsync: commit FatFS dir entry + data to the card

#  include "core/net/pcap.h"

namespace mal {

// Opened to TRUNCATE and never append: a .pcap has ONE global header, so a second one midway is an
// invalid capture. The caller writes to a temp file and keeps the larger of it and what the card
// has (net_capture.h's placeSession).
class SdPcapSink : public PcapSink {
public:
    // Create/truncate `path` on the card. Returns false if the card isn't mounted
    // or the file can't be opened. Path is a full VFS path, e.g. "/sdcard/cap.pcap".
    bool open(const char* path) {
        close();
        f_ = std::fopen(path, "wb");
        return f_ != nullptr;
    }

    bool write(const uint8_t* data, size_t n) override {
        if (!f_) return false;
        return std::fwrite(data, 1, n, f_) == n;
    }

    // Make the file durable, not just buffered. fflush() only pushes the stdio
    // buffer into FatFS; FatFS defers the directory-entry (file-size) + data
    // commit until f_sync/f_close, so WITHOUT the fsync a card-pull or power loss
    // mid-session leaves the .pcap at 0 bytes on disk. fsync() maps to f_sync and
    // commits it. Called only on the coarse (~5s) flush + on seal, so the extra
    // cost is bounded and the worst-case loss on an unexpected removal is the last
    // flush interval, not the whole session.
    void flush() {
        if (!f_) return;
        std::fflush(f_);
        ::fsync(fileno(f_));
    }

    void close() {
        if (f_) {
            std::fclose(f_);
            f_ = nullptr;
        }
    }

    bool isOpen() const { return f_ != nullptr; }

    ~SdPcapSink() override { close(); }

private:
    FILE* f_ = nullptr;
};

} // namespace mal

#endif // SD_ENABLED && SD_USE_SDMMC
