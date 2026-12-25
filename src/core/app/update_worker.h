// update_worker.h: the steps of an update check and of an install, in the order that keeps a
// device running: nothing downloaded is made live until every byte of it is here and its
// digest matches, and a job that stops for any reason leaves nothing open behind it.
//
// platform/esp32/net_update.h does the fetching, hashing and writing (IUpdateIo) and calls
// service() each pass of the main loop.
#pragma once

#include <cstddef>
#include <cstdint>

#include "core/app/game/update_job.h"
#include "core/deadline.h"
#include "core/device/update_status.h"
#include "core/net/download_meter.h"
#include "core/net/update_manifest.h"

namespace mal {

class IUpdateIo {
public:
    virtual ~IUpdateIo() = default;

    // The published list as text, at most `cap` bytes of it. Longer is left cut off, which
    // the parser rejects.
    virtual UpdateFail fetchList(char* out, size_t cap, size_t* len) = 0;
    // The codes of what is installed. 0 is a web bundle with no marker, or no card.
    virtual uint32_t firmwareCode() = 0;
    virtual uint32_t webCode() = 0;

    // The artifact's bytes. closeDownload() follows every openDownload(), whatever it said.
    virtual InstallFail openDownload(const char* url) = 0;
    virtual size_t waiting() = 0;
    virtual size_t read(uint8_t* to, size_t n) = 0;
    virtual bool connected() = 0;
    virtual void closeDownload() = 0;

    // Where they are kept until they are proven: never what the device is running or
    // serving. An openStaging() that succeeded is followed by one commit() or discard().
    virtual InstallFail openStaging(UpdateTarget target, uint32_t size) = 0;
    virtual bool write(const uint8_t* p, size_t n) = 0;
    virtual bool commit(const UpdateArtifact& art) = 0;
    virtual void discard() = 0;

    virtual void hashStart() = 0;
    virtual void hashAdd(const uint8_t* p, size_t n) = 0;
    virtual void hashFinish(uint8_t out[32]) = 0;

    virtual void report(const UpdateStatus& s) = 0;
    virtual void report(const InstallStatus& s) = 0;
};

class UpdateWorker {
public:
    // `onlineWaitMs`: how long a job waits for the association it raised. `stallMs`: how
    // long a download may go without a byte.
    UpdateWorker(IUpdateIo& io, uint32_t onlineWaitMs, uint32_t stallMs)
        : io_(io), onlineWaitMs_(onlineWaitMs), stallMs_(stallMs) {}

    // One step of whatever job is live. A check is one step; an install moves one chunk, so
    // the panel keeps repainting under it.
    void service(const UpdateJob& job, uint32_t nowMs);

    // Whether the device has to restart into what was just installed.
    bool restartPending() const { return restartPending_; }

private:
    // Bytes moved per step: small enough to repaint between, large enough that the loop
    // around them isn't the bottleneck.
    static constexpr size_t kChunk = 4096;
    // Every chunk would mark the frame dirty hundreds of times a second for a bar that
    // moves in percent.
    static constexpr uint32_t kProgressMs = 200;

    void waitOnline(const UpdateJob& job, uint32_t nowMs);
    void check();
    void beginInstall(uint32_t nowMs);
    void moveChunk(uint32_t nowMs);
    void finishInstall();
    UpdateFail readList(UpdateManifest& man);
    void closeAll();
    void letGo();   // closeAll, and forget the install
    void fail(InstallFail why);
    void report(InstallState s, InstallFail f = InstallFail::None);

    IUpdateIo& io_;
    const uint32_t onlineWaitMs_;
    const uint32_t stallMs_;
    Deadline onlineWait_;

    UpdateTarget target_ = UpdateTarget::None;   // None between installs
    UpdateArtifact art_;
    DownloadMeter meter_;
    Deadline nextProgress_;
    bool downloadOpen_ = false;
    bool staged_ = false;
    bool restartPending_ = false;
    // A member, not a local: the device's loop task has an 8KB stack, and HTTPClient and a
    // parsed list are already on it.
    uint8_t chunk_[kChunk] = {0};
};

}  // namespace mal
