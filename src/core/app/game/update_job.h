// update_job.h: the operator-started update check or install, from the press that starts
// it to the terminal status the device tier reports, plus where this device looks for one.
// Runtime only: where to look is device-tier (platform/esp32/update_source.h) and a
// check's answer is stale the moment the device is off, so none of it is saved.
//
// Game owns one and starts and feeds it (setUpdateStatus, setInstallStatus,
// setNetStatus), because a job also raises the connection it needs. Each job raises its
// own, so how that association went is the job's too. Everything else reads
// it through Game::updateJob().
#pragma once

#include <cstdint>
#include <cstring>

#include "core/device/net_status.h"
#include "core/device/update_status.h"

namespace mal {

class UpdateJob {
public:
    // True while a check OR an install is in flight. Latched rather than derived from
    // the screen, because a job outlives the screen that started it: this is what holds
    // the radio (Game::netConnectWanted) and what platform/esp32/net_update.h services,
    // and nothing else releases the radio, so it must always reach a terminal outcome.
    bool live() const { return live_; }
    // What the live job is doing: None is a check, anything else an install.
    UpdateTarget target() const { return target_; }
    const UpdateStatus& status() const { return status_; }
    const InstallStatus& install() const { return install_; }
    // The association the job raised: CONNECTING from its start, then what the device
    // tier pushes back (setNetStatus), the first step the UPDATES screen reports.
    const NetStatus& net() const { return net_; }

    // Whether this device knows WHERE to check. A device with no source isn't offered a
    // check it cannot perform.
    bool sourceKnown() const { return sourceKnown_; }
    // The manifest address. Display only (the engine never fetches), but readable so the
    // 'Pedia's user section can show what it is about to replace. Empty means no source.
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

    // THE SECOND YES. Refuses any target the last check didn't report as newer, so an
    // install can never run against a stale screen or a version the device never
    // confirmed exists.
    bool startInstall(UpdateTarget t) {
        if (live_) return false;
        if (t == UpdateTarget::Firmware && !status_.firmwareNewer) return false;
        if (t == UpdateTarget::Web && !status_.webNewer) return false;
        if (t == UpdateTarget::None) return false;
        live_ = true;
        connect();
        target_ = t;
        install_ = InstallStatus{};
        install_.state = InstallState::Downloading;
        install_.target = t;
        return true;
    }

    // The connection the job raised never came up: there is nothing to fetch over it,
    // and the screen has to say which step gave up.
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

    // The association outcome the device tier pushes back. A terminal FAILURE ends the
    // job as NoNetwork: a dead attempt must not keep the radio's top owner holding the AP
    // down while nothing happens.
    void reportNet(const NetStatus& s) {
        net_ = s;
        if (s.state == NetState::Failed) failNoNetwork();
    }

    // A different network is stored, so how the last join went says nothing about the next.
    void forgetNet() {
        if (!live_) net_ = NetStatus{};
    }

    // What the device tier reports. A terminal state ends the job and hands the radio
    // back; Checking (or an install still under way) keeps it. A finished install's
    // status stands so the screen can report what happened.
    void report(const UpdateStatus& s) {
        status_ = s;
        if (s.state != UpdateState::Checking) end();
    }
    void report(const InstallStatus& s) {
        install_ = s;
        if (s.state == InstallState::Done) withdrawOffer(target_);
        if (s.state == InstallState::Done || s.state == InstallState::Failed) end();
    }

    void clearInstallReport() { install_ = InstallStatus{}; }

private:
    // An install after a check reconnects rather than riding the check's association:
    // the window is shorter, and re-joining a known network costs seconds.
    void connect() {
        net_ = NetStatus{};
        net_.state = NetState::Connecting;
    }
    // `t` is on the device now, so what the last check found no longer includes it.
    void withdrawOffer(UpdateTarget t) {
        (t == UpdateTarget::Firmware ? status_.firmwareNewer : status_.webNewer) = false;
        if (!status_.firmwareNewer && !status_.webNewer) status_.state = UpdateState::UpToDate;
    }
    // One job ends the same way whatever it was.
    void end() {
        live_ = false;
        target_ = UpdateTarget::None;
    }

    bool sourceKnown_ = false;
    // Sized to match UpdateSource::kUrlCap and UpdateArtifact::url: the manifest's
    // address and the addresses inside it come off the same host, so a URL one can hold
    // and another can't would be a trap.
    char manifestUrl_[160] = {0};
    bool live_ = false;
    UpdateTarget target_ = UpdateTarget::None;
    UpdateStatus status_;
    NetStatus net_;
    InstallStatus install_;
};

}  // namespace mal
