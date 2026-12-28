// net_sniff.h: device-tier network discovery: a periodic Wi-Fi scan that tells the engine each
// network heard (Game::registerNetwork).
//
// AUTHORIZED USE: PASSIVE ONLY. It listens, and never deauths or injects. Whether it runs is
// Game::radioScanWanted(): the AUDIT SCAN toggle, or a screen that needs live results.
// NET_SNIFF_ENABLED only says whether the board can.
//
// DUTY-CYCLED. A sweep takes 2 to 3s and recurs every NET_SNIFF_SCAN_INTERVAL_MS or so, so wants()
// claims the radio only while one is running or due. In between, the arbiter powers it down and the
// main loop can light-sleep through the gap, waking by msUntilNextSweep().
#pragma once

#include <cstdint>

#include "config.h"
#include "core/app/game.h"
#include "core/net/sweep_clock.h"
#include "platform/esp32/ssid_cache.h"

#if NET_SNIFF_ENABLED
#  include <WiFi.h>
#  include <esp_random.h>
#endif

namespace mal {

class NetSniff {
public:
    // Does NOT power the radio: the RadioArbiter decides when.
    void begin(Game* game) { game_ = game; }

    // Whether to OWN the radio this instant: scanning is wanted, and a sweep is running or due.
    bool wants(uint32_t nowMs) const {
#if NET_SNIFF_ENABLED
        return game_ && game_->radioScanWanted() &&
               sweeps_.wantsRadio(nowMs, game_->airwaves().networks().sweepAsked());
#else
        (void)nowMs;
        return false;
#endif
    }

    // 0 when it wants the radio now, UINT32_MAX when scanning is not wanted at all.
    uint32_t msUntilNextSweep(uint32_t nowMs) const {
#if NET_SNIFF_ENABLED
        if (!game_ || !game_->radioScanWanted()) return UINT32_MAX;
        return sweeps_.msUntilNext(nowMs, game_->airwaves().networks().sweepAsked());
#else
        (void)nowMs;
        return UINT32_MAX;
#endif
    }

    // One step, once the arbiter has granted the radio. The scan is async, so this never blocks.
    void service(uint32_t nowMs) {
#if NET_SNIFF_ENABLED
        if (!game_) return;
        if (!radioOn_) {
            WiFi.mode(WIFI_STA);
            WiFi.disconnect(false, false);
            radioOn_ = true;
            sweeps_.bringForward(nowMs);
            Serial.println("[sniff] radio up (STA, scan-only)");
        }

        if (sweeps_.sweeping()) {
            const int n = WiFi.scanComplete();
            const SweepResult got = sweeps_.settle(n, nowMs, esp_random());
            if (got == SweepResult::Waiting) return;
            if (got == SweepResult::GaveUp) {
                WiFi.scanDelete();
                game_->airwaves().networks().clearSweepAsk();
                return;
            }

            for (int i = 0; i < n; ++i) {
                uint8_t* bssid = WiFi.BSSID(i);      // 6 bytes, valid until scanDelete
                if (!bssid) continue;
                // A named String: a temporary's c_str() would dangle before the second call.
                String ssid = WiFi.SSID(i);
                game_->registerNetwork(bssid, ssid.c_str());
                // So a capture's .pcap can be named after its network (net_capture.h).
                SsidCache::instance().put(bssid, ssid.c_str());
            }
            Serial.printf("[sniff] sweep heard=%d\n", n);
            WiFi.scanDelete();
            game_->noteScanSweepDone();
            return;
        }

        if (sweeps_.due(nowMs, game_->airwaves().networks().sweepAsked())) {
            // async = true (non-blocking), show_hidden = false (passive discovery).
            WiFi.scanNetworks(true, false);
            sweeps_.begin(nowMs);
        }
#else
        (void)nowMs;
#endif
    }

    // Idempotent; safe to call every loop.
    void ensureDown() {
#if NET_SNIFF_ENABLED
        if (radioOn_) {
            if (sweeps_.sweeping()) { WiFi.scanDelete(); sweeps_.cancel(); }
            WiFi.mode(WIFI_OFF);
            radioOn_ = false;
        }
#endif
    }

    // The one safe moment to lend the radio to LINK (net_link.h): parking the channel mid-sweep
    // would corrupt the results.
    bool idleBetweenSweeps() const {
#if NET_SNIFF_ENABLED
        return radioOn_ && !sweeps_.sweeping();
#else
        return false;
#endif
    }

private:
    Game* game_ = nullptr;
#if NET_SNIFF_ENABLED
    bool radioOn_ = false;
    SweepClock sweeps_{SweepTimes{NET_SNIFF_SCAN_INTERVAL_MS, NET_SNIFF_SCAN_JITTER_MS,
                                  NET_SNIFF_SCAN_TIMEOUT_MS, NET_SNIFF_RETRY_MS}};
#endif
};

} // namespace mal
