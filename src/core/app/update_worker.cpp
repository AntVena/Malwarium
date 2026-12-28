#include "core/app/update_worker.h"

#include <cstring>

namespace mal {

namespace {
// A published list is a few hundred bytes. The bound keeps a captive portal's login page from
// being read into RAM in full.
constexpr size_t kListCap = 2048;
}  // namespace

void UpdateWorker::service(const UpdateJob& job, uint32_t nowMs) {
    if (!job.live()) {   // no job, or one that ended without this end of it (consent withdrawn)
        letGo();
        onlineWait_.clear();
        return;
    }
    if (job.net().state != NetState::Online) { waitOnline(job, nowMs); return; }
    onlineWait_.clear();
    if (job.target() == UpdateTarget::None) { check(); return; }
    if (target_ != job.target()) {
        letGo();
        target_ = job.target();
        beginInstall(nowMs);
        return;
    }
    moveChunk(nowMs);
}

// A backstop: the device tier times the join out itself and says so, which ends the job
// (UpdateJob::reportNet). One that never hears must not hold the radio for good.
void UpdateWorker::waitOnline(const UpdateJob& job, uint32_t nowMs) {
    if (!onlineWait_.isSet()) onlineWait_ = Deadline::in(nowMs, onlineWaitMs_);
    if (onlineWait_.pending(nowMs)) return;
    if (job.target() != UpdateTarget::None) {
        target_ = job.target();
        fail(InstallFail::NoNetwork);
        return;
    }
    UpdateStatus st;
    st.state = UpdateState::Failed;
    st.fail = UpdateFail::NoNetwork;
    io_.report(st);
}

// None is success; anything else says which step gave up. An empty list is a publish host
// with nothing on it, which is an answer and so a success.
UpdateFail UpdateWorker::readList(UpdateManifest& man) {
    char body[kListCap];
    size_t len = 0;
    const UpdateFail got = io_.fetchList(body, sizeof(body), &len);
    if (got != UpdateFail::None) return got;
    return man.parse(body, len) == ManifestParse::Malformed ? UpdateFail::Malformed
                                                            : UpdateFail::None;
}

void UpdateWorker::check() {
    UpdateManifest man;
    UpdateStatus st;
    st.fail = readList(man);
    if (st.fail != UpdateFail::None) st.state = UpdateState::Failed;
    else st = updatesOffered(man, io_.firmwareCode(), io_.webCode());
    io_.report(st);
}

// The list is read again rather than trusting a row kept from the check: the address, size
// and digest used are then ones published together. The host may hold something else by now,
// so the row must still be newer than what is installed: a yes to an update never puts an
// older build on.
void UpdateWorker::beginInstall(uint32_t nowMs) {
    UpdateManifest man;
    const UpdateFail unread = readList(man);
    if (unread != UpdateFail::None) {
        fail(unread == UpdateFail::NoAnswer ? InstallFail::NoNetwork : InstallFail::NotOffered);
        return;
    }
    const bool firmware = target_ == UpdateTarget::Firmware;
    const UpdateArtifact* a = man.byId(firmware ? "firmware" : "web");
    const uint32_t installed = firmware ? io_.firmwareCode() : io_.webCode();
    if (!a || !artifactIsNewer(*a, installed)) { fail(InstallFail::NotOffered); return; }
    art_ = *a;

    const InstallFail unstaged = io_.openStaging(target_, art_.size);
    if (unstaged != InstallFail::None) { fail(unstaged); return; }
    staged_ = true;
    downloadOpen_ = true;
    const InstallFail unopened = io_.openDownload(art_.url);
    if (unopened != InstallFail::None) { fail(unopened); return; }

    io_.hashStart();
    meter_.begin(art_.size, nowMs);
    nextProgress_ = Deadline::in(nowMs, kProgressMs);
    report(InstallState::Downloading);
}

void UpdateWorker::moveChunk(uint32_t nowMs) {
    const size_t waiting = io_.waiting();
    if (waiting > 0) {
        const size_t got = io_.read(chunk_, meter_.want(waiting, sizeof(chunk_)));
        if (got > 0) {
            if (!io_.write(chunk_, got)) { fail(InstallFail::WriteFailed); return; }
            io_.hashAdd(chunk_, got);
            meter_.took(got, nowMs);
        }
    }
    // Bytes still waiting to be read are as good as a live connection.
    switch (meter_.state(waiting > 0 || io_.connected(), nowMs, stallMs_)) {
        case DownloadMeter::State::Arriving: break;
        case DownloadMeter::State::Complete: finishInstall(); return;
        case DownloadMeter::State::CutShort: fail(InstallFail::Truncated); return;
    }
    if (!nextProgress_.pending(nowMs)) {
        nextProgress_ = Deadline::in(nowMs, kProgressMs);
        report(InstallState::Downloading);
    }
}

// The one gate between a damaged download and a device that won't start.
void UpdateWorker::finishInstall() {
    io_.closeDownload();
    downloadOpen_ = false;
    report(InstallState::Verifying);
    uint8_t got[32];
    io_.hashFinish(got);
    if (std::memcmp(got, art_.sha256, sizeof(got)) != 0) { fail(InstallFail::Corrupt); return; }

    report(InstallState::Installing);
    staged_ = false;   // commit() closes what it is given, whether or not it can use it
    if (!io_.commit(art_)) { fail(InstallFail::WriteFailed); return; }
    if (target_ == UpdateTarget::Firmware) restartPending_ = true;
    report(InstallState::Done);
    letGo();
}

void UpdateWorker::closeAll() {
    if (downloadOpen_) io_.closeDownload();
    if (staged_) io_.discard();
    downloadOpen_ = staged_ = false;
}

void UpdateWorker::letGo() {
    closeAll();
    target_ = UpdateTarget::None;
    art_ = UpdateArtifact{};
    meter_ = DownloadMeter{};
}

void UpdateWorker::fail(InstallFail why) {
    closeAll();
    report(InstallState::Failed, why);
    letGo();
}

// Done and Failed end the job, which hands the radio back.
void UpdateWorker::report(InstallState s, InstallFail f) {
    InstallStatus st;
    st.state = s;
    st.fail = f;
    st.target = target_;
    st.received = meter_.received();
    st.total = art_.size;
    st.restartNeeded = s == InstallState::Done && target_ == UpdateTarget::Firmware;
    io_.report(st);
}

}  // namespace mal
