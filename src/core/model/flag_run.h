// flag_run.h: one held handshake flag, a run (CONTRIBUTING, "Where state lives"). From
// the capture or the duel win that put it in hand until it banks or is lost. Game holds
// it only while a flag is held, beside the AuditCapture window that times it
// (game_flag.cpp).
//
// A reboot cannot resume the window (game-ms resets, no RTC), so the save keeps only
// the BSSID and a boot banks it the way a seal would.
#pragma once

#include <cstdint>

#include "core/deadline.h"
#include "tunables.h"

namespace mal {

// Whether the capture that opened a flag already put its BSSID in this device's handshake
// ledger. One won in a duel or restored from the save enters it when it banks.
enum class FlagSource : uint8_t { Capture, Elsewhere };

struct FlagRun {
    uint64_t bssid = 0;          // packBssid form
    uint32_t nonce = 0;          // never 0: a zero nonce on the HELLO means "no flag"
    FlagSource source = FlagSource::Elsewhere;
    bool seenThisSweep = false;
    uint8_t missedSweeps = 0;
    uint32_t lastSweepAskMs = 0;

    static FlagRun opened(uint64_t bssid, uint32_t nonce, FlagSource source) {
        FlagRun f;
        f.bssid = bssid;
        f.nonce = nonce ? nonce : 1u;
        f.source = source;
        return f;
    }

    // A scan sweep harvested. True once the holder has missed the network for
    // kFlagLostSightSweeps sweeps in a row.
    bool sweepDone() {
        missedSweeps = seenThisSweep ? 0 : static_cast<uint8_t>(missedSweeps + 1);
        seenThisSweep = false;
        return missedSweeps >= kFlagLostSightSweeps;
    }
};

// One flag this operator lost a duel for, and how long until it may challenge for that
// network again, on the lifetimeUptimeMs clock.
struct FlagLock {
    uint64_t bssid = 0;
    Deadline until;
};

}  // namespace mal
