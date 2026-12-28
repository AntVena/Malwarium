// update_job.h: the operator-started update check or install, from the press that starts it to the
// terminal status the device tier reports, plus where this device looks for one. None of it is
// saved: a check's answer is stale the moment the device is off.
//
// Game owns one and feeds it; everything else reads it through Game::updateJob(). Each job raises
// its own connection, so how that went is the job's too.
#pragma once

#include <cstdint>
#include <cstring>

#include "core/device/net_status.h"
#include "core/device/update_status.h"
#include "core/net/update_source.h"

namespace mal {

class UpdateJob {
public:
    // True while a check OR an install is in flight. It outlives the screen that started it and
    // holds the radio (Game::netConnectWanted), so it must always reach a terminal outcome.
    bool live() const { return live_; }
    // What the live job is doing: None is a check, anything else an install.
    UpdateTarget target() const { return target_; }
    const UpdateStatus& status() const { return status_; }
    const InstallStatus& install() const { return install_; }
    // The association the job raised, the first step the UPDATES screen reports.
    const NetStatus& net() const { return net_; }

    // Without a source no check is offered.
    bool sourceKnown() const { return sourceKnown_; }
    // For showing: the engine never fetches it.
    const char* manifestUrl() const { return manifestUrl_; }

    // Each setter returns whether anything changed.
    bool setSourceKnown(bool on) {
        if (sourceKnown_ == on) return false;
        sourceKnown_ = on;
        return true;
    }
    bool setManifestUrl(const char* url) {
        const char* src = url ? url : "";
        if (std::strcmp(manifestUrl_, src) == 0) return false;
        std::strncpy(manifestUrl_, src, sizeof(manifestUrl_) - 1);
        manifestUrl_[sizeof(manifestUrl_) - 1] = '\0';
        sourceKnown_ = manifestUrl_[0] != '\0';
        if (!live_) status_ = UpdateStatus{};   // what the last address had, this one may not
        return true;
    }

    // Start a check. False if a job is already running (it is not restarted).
    bool startCheck() {
        if (live_) return false;
        live_ = true;
        connect();
        target_ = UpdateTarget::None;
        status_ = UpdateStatus{};
        status_.state = UpdateState::Checking;
        return true;
    }

    // THE SECOND YES. Only for what the last check offered, so never off a stale screen.
    bool startInstall(UpdateTarget t) {
        if (live_ || !status_.offers(t)) return false;
        live_ = true;
        connect();
        target_ = t;
        install_ = InstallStatus{};
        install_.state = InstallState::Downloading;
        install_.target = t;
        return true;
    }

    // The connection the job raised never came up.
    void failNoNetwork() {
        if (!live_) return;
        if (target_ == UpdateTarget::None) {
            status_.state = UpdateState::Failed;
            status_.fail = UpdateFail::NoNetwork;
        } else {
            install_.state = InstallState::Failed;
            install_.fail = InstallFail::NoNetwork;
        }
        end();
    }

    // A join that FAILED ends the job, which would otherwise hold the radio for nothing.
    void reportNet(const NetStatus& s) {
        net_ = s;
        if (s.state == NetState::Failed) failNoNetwork();
    }

    // A different network is stored, so how the last join went says nothing about the next.
    void forgetNet() {
        if (!live_) net_ = NetStatus{};
    }

    // What the device tier reports. A terminal state ends the job and hands the radio back, and its
    // status stands for the screen to show.
    void report(const UpdateStatus& s) {
        status_ = s;
        if (s.state != UpdateState::Checking) end();
    }
    void report(const InstallStatus& s) {
        install_ = s;
        if (s.state == InstallState::Done) status_.withdraw(target_);
        if (s.state == InstallState::Done || s.state == InstallState::Failed) end();
    }

    void clearInstallReport() { install_ = InstallStatus{}; }

private:
    // An install after a check joins again: holding the check's association would hold the radio.
    void connect() {
        net_ = NetStatus{};
        net_.state = NetState::Connecting;
    }
    // One job ends the same way whatever it was.
    void end() {
        live_ = false;
        target_ = UpdateTarget::None;
    }

    bool sourceKnown_ = false;
    char manifestUrl_[kUpdateUrlCap] = {0};
    bool live_ = false;
    UpdateTarget target_ = UpdateTarget::None;
    UpdateStatus status_;
    NetStatus net_;
    InstallStatus install_;
};

}  // namespace mal
