// device_status.h: what the device tier last reported about the hardware, and the one-shot requests
// the CFG pages leave for it (re-mount or format the card, travel sleep). Never saved: each is a
// reading of now, or a request a reboot answers. Game feeds it from its set* entry points, and
// everything else reads Game::deviceStatus().
#pragma once

#include <cstdint>
#include <cstring>

#include "tunables.h"
#include "version.h"
#include "core/device/power_status.h"
#include "core/device/radio_status.h"
#include "core/device/sd_status.h"

namespace mal {

class DeviceStatus {
public:
    // Each setter and request returns whether anything a screen draws changed.

    // The percentage is smoothed and the fill resolved here, so the BATT line and the glyph agree
    // about one battery. A sample landing on the same number changes nothing, so a fast sampler
    // cannot drive the redraw.
    bool setPower(const PowerStatus& p, uint32_t nowMs) {
        PowerStatus next = p;
        const bool readable = p.present && p.percent >= 0;
        const bool recent = power_.present && nowMs - powerAtMs_ < kBatteryHistoryMs;
        if (readable) next.percent = smoothBatteryPercent(recent ? power_.percent : -1, p.percent);
        const int level = readable ? batteryLevelStable(next.percent, recent ? batteryLevel_ : -1)
                                   : -1;
        const bool changed = next.present != power_.present ||
                             next.charging != power_.charging ||
                             next.percent != power_.percent || level != batteryLevel_;
        power_ = next;
        powerAtMs_ = nowMs;
        batteryLevel_ = level;
        return changed;
    }
    // The last SMOOTHED reading.
    const PowerStatus& powerStatus() const { return power_; }
    // Which ICON_SYS_BATTERY frame the reading draws as, or -1 when there is no reading
    // (host builds, or a board with the monitor disabled). It is also the state
    // batteryLevelStable holds a glyph steady with across a band edge.
    int batteryLevel() const { return batteryLevel_; }

    // A card just becoming present (boot mount or a runtime re-check) arms the idle
    // screen's SD-present flash; a fresh reading of a card already present does not.
    void setSd(const SdStatus& s, uint32_t nowMs) {
        if (s.present && !sd_.present) {
            sdRevealAtMs_ = nowMs;
            sdRevealArmed_ = true;
        }
        sd_ = s;
    }
    const SdStatus& sdStatus() const { return sd_; }
    // The flash lasts kSdIconRevealMs after the card became present. The armed guard
    // lets a boot mount at game-ms 0 still reveal.
    bool sdIconVisible(uint32_t nowMs) const {
        return sd_.present && sdRevealArmed_ && (nowMs - sdRevealAtMs_) < kSdIconRevealMs;
    }

    // A card inserted after boot is invisible until the device loop unmounts, remounts
    // and pushes a fresh reading. CFG asks; the device tier acts, then clears it.
    void requestSdRecheck() { sdRecheck_ = true; }
    bool sdRecheckRequested() const { return sdRecheck_; }
    void clearSdRecheck() { sdRecheck_ = false; }

    // FORMAT SD. The operator's yes latches Working; the device tier formats, remounts and reports
    // Done or Failed. Latched, since the tier may decline a pass while an update is writing to the
    // card, and be asked again.
    void requestSdFormat() { sdFormat_ = SdFormatState::Working; }
    bool sdFormatRequested() const { return sdFormat_ == SdFormatState::Working; }
    void finishSdFormat(bool ok) { sdFormat_ = ok ? SdFormatState::Done : SdFormatState::Failed; }
    void clearSdFormatResult() { sdFormat_ = SdFormatState::Idle; }
    SdFormatState sdFormatState() const { return sdFormat_; }

    // Travel sleep. Latched: the device tier may hold it a moment (an OTA image on trial
    // must commit before a reset is safe). A device that woke from one is not still
    // asking, since the sleep is a reset. One whose save keeps being refused gives up, or its
    // notice would hold every button until the battery died.
    void requestTravelSleep() {
        travelSleep_ = TravelSleepState::Requested;
        travelRefusals_ = 0;
    }
    void noteTravelSaveRefused() {
        if (++travelRefusals_ >= kTravelSaveTries) travelSleep_ = TravelSleepState::NotSaved;
    }
    void clearTravelSleep() { travelSleep_ = TravelSleepState::Idle; }
    TravelSleepState travelSleepState() const { return travelSleep_; }
    bool travelSleepRequested() const { return travelSleep_ == TravelSleepState::Requested; }

    // Which consent holds the radio, pushed by the arbiter (platform/esp32/radio_arbiter.h)
    // whenever it hands ownership over. None on host.
    bool setRadioOwner(RadioOwner o) {
        if (radioOwner_ == o) return false;
        radioOwner_ = o;
        return true;
    }
    RadioOwner radioOwner() const { return radioOwner_; }

    // The running firmware, as the screens name it. A literal: this build's own, unless a
    // test holds it still so a recorded frame does not follow the version.
    void setFirmwareVersion(const char* v) { firmware_ = v; }
    const char* firmwareVersion() const { return firmware_; }

    // The web 'Pedia bundle on the card, off its marker (platform/esp32/web_bundle.h). Display
    // only: whether one is newer is decided device-side. Empty or null reads as UNKNOWN.
    bool setWebBundleVersion(const char* v) {
        const char* src = (v && v[0]) ? v : "UNKNOWN";
        if (std::strcmp(webBundle_, src) == 0) return false;
        std::strncpy(webBundle_, src, sizeof(webBundle_) - 1);
        webBundle_[sizeof(webBundle_) - 1] = '\0';
        return true;
    }
    const char* webBundleVersion() const { return webBundle_; }

    // Whether a home network is STORED (platform/esp32/net_credentials.h). Just a bool:
    // the engine never holds, renders or saves the credentials, and nothing saved may let
    // this device reach the 'net without the operator asking again.
    bool setNetProvisioned(bool on) {
        if (netProvisioned_ == on) return false;
        netProvisioned_ = on;
        return true;
    }
    bool netProvisioned() const { return netProvisioned_; }

    // This device's own radio MAC, packed (packPeerKey); 0 on host, which has none.
    void setRadioKey(uint64_t key) { radioKey_ = key; }
    uint64_t radioKey() const { return radioKey_; }

private:
    PowerStatus power_;
    uint32_t powerAtMs_ = 0;
    int batteryLevel_ = -1;
    SdStatus sd_;
    uint32_t sdRevealAtMs_ = 0;
    bool sdRevealArmed_ = false;
    bool sdRecheck_ = false;
    SdFormatState sdFormat_ = SdFormatState::Idle;
    TravelSleepState travelSleep_ = TravelSleepState::Idle;
    int travelRefusals_ = 0;
    RadioOwner radioOwner_ = RadioOwner::None;
    const char* firmware_ = kFirmwareVersion;
    char webBundle_[16] = "UNKNOWN";
    bool netProvisioned_ = false;
    uint64_t radioKey_ = 0;
};

}  // namespace mal
