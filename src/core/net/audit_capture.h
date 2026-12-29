// audit_capture.h: WHEN passive handshake capture may run. Pure: the device tier reports what its
// sniffer hears and reads the phase back, and pcap.h writes the bytes.
//
// AUTHORIZED USE, PASSIVE ONLY. Arming is an opt-in, a listening window is bounded, and sealing one
// starts a long cooldown, so the capture path can't be left armed.
//
// Clocks are game-ms, so a reboot clears any window; only the opt-in persists. Refunding a penalty
// costs little. The one window that does persist is a dying pet's (core/model/dying_window.h).
#pragma once

#include <cstdint>

#include "core/deadline.h"
#include "tunables.h"

namespace mal {

// Armed: listening. Hot: just captured, and broadcasting for kAuditHotBroadcastMs. Cooldown:
// sealed, for kAuditRearmCooldownMs, then armed again if the opt-in is still on.
enum class AuditPhase : uint8_t { Disarmed, Armed, Hot, Cooldown };

// The one CFG setting over scan and capture. A dial, so capturing without scanning cannot be asked
// for.
enum class AuditMode : uint8_t { Off = 0, Scan = 1, ScanCapture = 2 };

class AuditCapture {
public:
    AuditPhase phase() const { return phase_; }
    bool enabled() const { return enabled_; }             // toggle intent (persisted)
    bool armed() const { return phase_ == AuditPhase::Armed; }
    bool broadcasting() const { return phase_ == AuditPhase::Hot; }
    // Whether promiscuous capture should be running.
    bool capturing() const {
        return phase_ == AuditPhase::Armed || phase_ == AuditPhase::Hot;
    }

    // On arms at once unless cooling, and then when that clears. Off seals and starts the cooldown.
    void setEnabled(bool on, uint32_t nowMs);

    // A real WPA 4-way handshake was written to the .pcap: Armed goes Hot. Ignored in any other
    // phase.
    void noteHandshake(uint32_t nowMs);

    // A flag won from another operator (link_play.h): Hot on a fresh window from ANY phase, since
    // no capture put it there.
    void takeHot(uint32_t nowMs);

    // The hot window ran out, and was not ended early. A flag pays its hold bonus only then.
    bool lastSealWasExpiry() const { return lastSeal_ == SealCause::WindowRanOut; }

    // Expires the hot window, seals an Armed one that heard nothing for kAuditArmWindowMs, and
    // re-arms after the cooldown.
    void tick(uint32_t nowMs);

    // For the low-battery guard: seals a live session and keeps the opt-in, so it re-arms after the
    // cooldown.
    void sealActive(uint32_t nowMs);

    bool canArm(uint32_t nowMs) const;

    // 0 outside their own phase.
    uint32_t hotRemainingMs(uint32_t nowMs) const;
    uint32_t cooldownRemainingMs(uint32_t nowMs) const;

private:
    enum class SealCause : uint8_t { Stopped, WindowRanOut };
    void seal(uint32_t nowMs, SealCause cause);   // -> Cooldown, latch the cooldown clock

    AuditPhase phase_ = AuditPhase::Disarmed;
    bool enabled_ = false;       // toggle intent (Game persists this)
    bool sealed_ = false;        // has ever sealed -> the cooldown clock is valid
    Deadline hot_;               // when Hot expires
    uint32_t sealMs_ = 0;        // when the last seal happened (cooldown origin)
    uint32_t armedAtMs_ = 0;     // when the current Armed window began (arm-window)
    SealCause lastSeal_ = SealCause::Stopped;
};

} // namespace mal
