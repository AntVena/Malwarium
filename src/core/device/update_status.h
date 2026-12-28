// update_status.h: what an update check or install came to, filled in by the device tier
// (platform/esp32/net_update.h) and read by the UPDATES screen and the native tests.
//
// A CHECK NEVER INSTALLS: it fills in an UpdateStatus, the operator reads it, and a second yes
// starts an InstallStatus job. The firmware and the SD 'Pedia version apart, so each is offered on
// its own.
#pragma once

#include <cstdint>
#include <cstdio>

namespace mal {

enum class UpdateState : unsigned char {
    Idle,      // nothing asked for
    Checking,  // associating, fetching, or parsing
    UpToDate,  // the list was read; nothing in it is newer
    Available, // the list was read; at least one artifact is newer
    Failed,    // see UpdateFail for which step gave up
};

// Why a check ended without an answer, apart because each has its own fix.
enum class UpdateFail : unsigned char {
    None,
    NoSource,    // this device has no manifest URL: nowhere to look
    NoNetwork,   // never associated
    NoAnswer,    // associated, but the host was unreachable
    NoManifest,  // the host answered, but not with a manifest (404, a portal page)
    Malformed,   // it parsed as far as "not the shape we publish"
};

// What a job is working on: one of the artifacts, or None for a CHECK.
enum class UpdateTarget : unsigned char { None, Firmware, Web };
constexpr UpdateTarget kUpdateArtifacts[] = {UpdateTarget::Firmware, UpdateTarget::Web};

class UpdateStatus {
public:
    UpdateState state = UpdateState::Idle;
    UpdateFail fail = UpdateFail::None;

    // The published version of an artifact newer than the one here, or "" when there is none. For
    // showing: which is newer was decided on the packed codes.
    const char* offered(UpdateTarget t) const { return versions_[static_cast<int>(t)]; }
    bool offers(UpdateTarget t) const { return offered(t)[0] != '\0'; }

    void offer(UpdateTarget t, const char* version) {
        std::snprintf(versions_[static_cast<int>(t)], sizeof(versions_[0]), "%s", version);
        state = UpdateState::Available;
    }
    // `t` is on the device now.
    void withdraw(UpdateTarget t) {
        versions_[static_cast<int>(t)][0] = '\0';
        for (const UpdateTarget left : kUpdateArtifacts)
            if (offers(left)) return;
        state = UpdateState::UpToDate;
    }

private:
    char versions_[1 + sizeof(kUpdateArtifacts) / sizeof(kUpdateArtifacts[0])][16] = {};
};

enum class InstallState : unsigned char {
    Idle,
    Downloading,  // bytes arriving; `received`/`total` drive the bar
    Verifying,    // the whole artifact is here: hashing it before it counts
    Installing,   // writing it where it will actually be used
    Done,
    Failed,
};

// Why an install stopped.
enum class InstallFail : unsigned char {
    None,
    NoNetwork,    // the association dropped, or the host stopped answering
    NotOffered,   // the host answered, but has no such artifact to give
    Truncated,    // fewer bytes arrived than the manifest said to expect
    Corrupt,      // every byte arrived and the digest still didn't match
    NoRoom,       // the artifact does not fit where it has to go
    WriteFailed,  // the flash slot or the card refused the write
};

struct InstallStatus {
    InstallState state = InstallState::Idle;
    InstallFail fail = InstallFail::None;
    UpdateTarget target = UpdateTarget::None;
    uint32_t received = 0;   // bytes written so far
    uint32_t total = 0;      // the manifest's declared size; 0 until known

    // Set by the device tier, which knows what it wrote.
    bool restartNeeded = false;
};

}  // namespace mal
