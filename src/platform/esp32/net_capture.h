// net_capture.h: the radio half of the handshake capture. Puts the radio in promiscuous mode, hops
// the 2.4GHz channels and lands WPA 4-way EAPOL frames in /sdcard/audit_<network>.pcap. The parts
// that decide are in core/net/ and tested there (eapol.h, capture_session.h, pcap_naming.h); no
// native test sees this glue.
// AUTHORIZED USE, PASSIVE ONLY. It records frames already on the air: no deauth, no injection, no
// forcing a re-key. It runs only under the persisted, default-OFF "AUDIT CAPTURE" opt-in, and the
// RadioArbiter never lets it share the radio.
// BATTERY: promiscuous RX is the dominant draw. AuditCapture bounds a listen, the low-battery guard
// seals it, and the callback queues only EAPOL.
// Needs a radio (NET_SNIFF_ENABLED) and the SDMMC card sink; any other board gets the stub at the
// end.
#pragma once

#include <cstdint>
#include <cstdio>

#include "config.h"
#include "core/app/game.h"
#include "core/deadline.h"

#if NET_SNIFF_ENABLED && SD_ENABLED && SD_USE_SDMMC
#  define MAL_NET_CAPTURE 1
#else
#  define MAL_NET_CAPTURE 0
#endif

// The RX heartbeat and the per-frame trace. The "[cap] armed / handshake / sealed" lines are never
// gated.
#ifndef NET_CAPTURE_DEBUG
#  define NET_CAPTURE_DEBUG 1
#endif

#if MAL_NET_CAPTURE
#  include <Arduino.h>
#  include <cstdio>
#  include <cstring>

#  include "esp_timer.h"
#  include "esp_wifi.h"

#  include "core/net/capture_session.h"
#  include "core/net/eapol.h"
#  include "core/net/pcap.h"
#  include "core/net/pcap_naming.h"
#  include "platform/esp32/pcap_sd_esp32.h"
#  include "platform/esp32/ssid_cache.h"

namespace mal {

class NetCapture {
public:
    void begin(Game* game) { game_ = game; }

    // Armed only: a Hot device has its handshake and holds a flag, which needs the scan (is the
    // network still in sight?) and the LINK beacon that rides it (link_play.h).
    bool wants() const {
        return game_ && game_->airwaves().capture().armed();
    }

    // One step, ASSUMING the arbiter granted the radio. The Wi-Fi task only queues frames; the card
    // is written here.
    void service(uint32_t nowMs) {
        if (!game_) return;
        if (!radioOn_) powerUp(nowMs);

        drain(nowMs);  // queued EAPOL frames -> .pcap + ledger (+ may channel-lock)

        // A handshake lands on the AP's own channel, so rotate, unless one was just heard and is
        // being held on for the rest of it.
        if (hopper_.hop(nowMs))
            esp_wifi_set_channel(hopper_.channel(), WIFI_SECOND_CHAN_NONE);

        // Is it hearing traffic at all? The first question when a handshake does not register.
#if NET_CAPTURE_DEBUG
        if (nowMs - lastStatMs_ >= kStatIntervalMs) {
            lastStatMs_ = nowMs;
            Serial.printf("[cap] rx data=%lu eapol=%lu ch=%d\n",
                          (unsigned long)rxData_, (unsigned long)rxEapol_,
                          hopper_.channel());
        }
#endif

        // Card writes are slow and costly, so never per frame.
        if (nowMs - lastFlushMs_ >= kFlushIntervalMs) {
            lastFlushMs_ = nowMs;
            sink_.flush();
        }
    }

    // Idempotent. Seals the session file.
    void ensureDown() {
        if (!radioOn_) return;
        powerDown();
    }

private:
    struct BssidText {
        char s[18];
        explicit BssidText(const uint8_t* b) {
            std::snprintf(s, sizeof(s), "%02x:%02x:%02x:%02x:%02x:%02x", b[0], b[1], b[2],
                          b[3], b[4], b[5]);
        }
    };

    // --- RX path (runs in the WiFi task) ------------------------------------
    // esp_wifi_set_promiscuous_rx_cb takes a plain function.
    static inline NetCapture* s_active = nullptr;  // C++17 inline: no separate defn
    static void rxTrampoline(void* buf, wifi_promiscuous_pkt_type_t type) {
        if (!s_active || type != WIFI_PKT_DATA) return;
        auto* pkt = static_cast<wifi_promiscuous_pkt_t*>(buf);
        uint32_t len = pkt->rx_ctrl.sig_len;
        if (len > 4) len -= 4;  // drop the trailing FCS (not part of the MPDU)
        s_active->onFrame(pkt->payload, len, pkt->rx_ctrl.channel);
    }

    void onFrame(const uint8_t* frame, uint32_t len, uint8_t chan) {
        ++rxData_;  // every promiscuous DATA frame (RX-alive diagnostic)
        EapolKeyInfo info = parseEapolKey(frame, len);
        if (!info.isEapolKey) return;
        ++rxEapol_;

        const uint32_t store = len > kMaxFrame ? kMaxFrame : len;
        portENTER_CRITICAL(&mux_);
        const uint16_t next = static_cast<uint16_t>((head_ + 1) % kRingDepth);
        if (next != tail_) {  // drop on overflow rather than block the WiFi task
            Slot& s = ring_[head_];
            const int64_t us = esp_timer_get_time();  // monotonic since boot (no RTC)
            s.tsSec = static_cast<uint32_t>(us / 1000000);
            s.tsUsec = static_cast<uint32_t>(us % 1000000);
            s.len = static_cast<uint16_t>(store);
            s.origLen = len;
            s.msg = static_cast<int8_t>(info.msg);
            s.chan = chan;
            for (int i = 0; i < 6; ++i) s.bssid[i] = info.bssid[i];
            for (uint32_t i = 0; i < store; ++i) s.data[i] = frame[i];
            head_ = next;
        }
        portEXIT_CRITICAL(&mux_);
    }

    // --- Drain (runs on the main task) --------------------------------------
    // A file is opened at the first frame of a network not already in the SHAKES ledger, one a
    // powered session. Opened in powerUp() it would leave an empty .pcap for every arm and seal.
    void drain(uint32_t nowMs) {
        for (;;) {
            Slot local;
            portENTER_CRITICAL(&mux_);
            if (tail_ == head_) { portEXIT_CRITICAL(&mux_); break; }  // empty
            local = ring_[tail_];
            tail_ = static_cast<uint16_t>((tail_ + 1) % kRingDepth);
            portEXIT_CRITICAL(&mux_);

            const CaptureTarget::Frame frame =
                target_.take(local.bssid, game_->airwaves().handshakeHeld(local.bssid));
            if (frame == CaptureTarget::Frame::Ignored) continue;
            if (frame == CaptureTarget::Frame::First) openSessionFor(local.bssid);

            if (sink_.isOpen())
                writer_.writeFrame(sink_, {local.data, local.len, local.origLen}, local.tsSec,
                                   local.tsUsec);
#if NET_CAPTURE_DEBUG
            Serial.printf("[cap] eapol bssid=%s msg=%d ch=%d\n", BssidText(local.bssid).s,
                          local.msg, local.chan);
#endif

            // Stay for the rest of the 4-way instead of hopping away mid-exchange.
            if (hopper_.holdOn(local.chan, nowMs))
                esp_wifi_set_channel(local.chan, WIFI_SECOND_CHAN_NONE);

            // Once per AP: registerHandshake also turns the policy hot.
            if (tracker_.observe(local.bssid, local.msg)) {
                game_->registerHandshake(local.bssid);
                Serial.printf("[cap] handshake bssid=%s -> SHAKES=%d\n",
                              BssidText(local.bssid).s,
                              game_->operatorRecord().cant.handshakesSeen);
            }
        }
    }

    // --- Radio + session lifecycle ------------------------------------------
    void powerUp(uint32_t nowMs) {
        // The default config is sized for a station that joins and transmits. A sniffer keeps a
        // small RX pool, no static TX buffers and no block-ack state, which is most of the driver's
        // heap.
        wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
        cfg.static_rx_buf_num = 4;
        cfg.dynamic_rx_buf_num = 16;
        cfg.tx_buf_type = 1;                       // dynamic: allocated only on a send
        cfg.static_tx_buf_num = 0;
        cfg.dynamic_tx_buf_num = 4;
        cfg.cache_tx_buf_num = 0;
        cfg.ampdu_rx_enable = 0;
        cfg.ampdu_tx_enable = 0;
        cfg.amsdu_tx_enable = 0;
        cfg.mgmt_sbuf_num = 6;
        const esp_err_t initErr = esp_wifi_init(&cfg);
        if (initErr != ESP_OK)                     // ESP_ERR_WIFI_INIT_STATE = already up
            Serial.printf("[cap] wifi init err=0x%x\n", (unsigned)initErr);
        esp_wifi_set_storage(WIFI_STORAGE_RAM);
        esp_wifi_set_mode(WIFI_MODE_NULL);
        esp_wifi_start();

        // EAPOL is a data frame, and skipping the rest cuts wakeups.
        wifi_promiscuous_filter_t filter = {};
        filter.filter_mask = WIFI_PROMIS_FILTER_MASK_DATA;
        esp_wifi_set_promiscuous_filter(&filter);
        s_active = this;
        esp_wifi_set_promiscuous_rx_cb(&rxTrampoline);
        esp_wifi_set_promiscuous(true);
        hopper_.start(nowMs);
        esp_wifi_set_channel(hopper_.channel(), WIFI_SECOND_CHAN_NONE);

        radioOn_ = true;
        lastFlushMs_ = nowMs;
        lastStatMs_ = nowMs;
        target_.reset();
        rxData_ = rxEapol_ = 0;
        Serial.printf("[cap] armed ch=%d free=%u largest=%u\n", hopper_.channel(),
                      (unsigned)ESP.getFreeHeap(), (unsigned)ESP.getMaxAllocHeap());
    }

    void powerDown() {
        esp_wifi_set_promiscuous(false);
        esp_wifi_set_promiscuous_rx_cb(nullptr);
        s_active = nullptr;
        drain(millis());         // flush any last queued frames before closing
        esp_wifi_stop();
        esp_wifi_deinit();
        radioOn_ = false;

        if (sink_.isOpen()) {
            sink_.flush();
            Serial.printf("[cap] sealed %s frames=%lu bytes=%lu\n", targetPath_,
                          (unsigned long)writer_.frames(),
                          (unsigned long)writer_.bytesWritten());
            sink_.close();
            placeSession();   // keep-if-larger: temp -> network-named final, or drop
        }
        tracker_.reset();
        target_.reset();
        head_ = tail_ = 0;
    }

    // Named for the network (pcap_naming.h) but written to a TEMP file, which placeSession settles:
    // a partial capture must never replace a better one.
    void openSessionFor(const uint8_t bssid[6]) {
        const char* ssid = SsidCache::instance().get(bssid);   // nullptr if unscanned
        buildPcapFilename(targetPath_, sizeof(targetPath_), "/sdcard/audit_", bssid,
                          ssid);
        std::snprintf(tmpPath_, sizeof(tmpPath_), "/sdcard/audit_.tmp.pcap");
        writer_ = PcapWriter{};        // fresh counters per session
        if (sink_.open(tmpPath_)) writer_.begin(sink_);
        Serial.printf("[cap] session file=%s (via %s)\n",
                      sink_.isOpen() ? targetPath_ : "(open failed)", tmpPath_);
    }

    // Against what the card already holds for this network.
    void placeSession() {
        if (tmpPath_[0] == '\0') return;
        const bool kept = keepBetterCapture(tmpPath_, targetPath_, writer_.frames());
        Serial.printf("[cap] %s %s\n", kept ? "kept" : "discarded a capture no better than",
                      targetPath_);
        tmpPath_[0] = targetPath_[0] = '\0';
    }

    // --- Ring buffer --------------------------------------------------------
    // EAPOL frames are small, so the ring is a few KB. When it overflows a frame is dropped: the
    // callback never blocks.
    static constexpr uint32_t kMaxFrame = 256;
    static constexpr int kRingDepth = 12;
    static constexpr uint32_t kFlushIntervalMs = 5000;
    static constexpr uint32_t kStatIntervalMs = 10000;  // RX heartbeat cadence
    struct Slot {
        uint8_t data[kMaxFrame];
        uint32_t origLen;   // true frame length (pcap orig_len; may exceed stored)
        uint32_t tsSec, tsUsec;
        uint16_t len;       // bytes stored in data[]
        uint8_t bssid[6];
        uint8_t chan;       // 802.11 channel the frame was received on
        int8_t msg;
    };

    Game* game_ = nullptr;
    bool radioOn_ = false;
    uint32_t lastFlushMs_ = 0;
    uint32_t lastStatMs_ = 0;
    char targetPath_[64] = {0};   // final network-named path (kept if it wins)
    char tmpPath_[32] = {0};      // scratch file this session writes to first
    CaptureTarget target_;
    ChannelHopper hopper_;
    volatile uint32_t rxData_ = 0;   // promiscuous DATA frames seen (WiFi task)
    volatile uint32_t rxEapol_ = 0;  // of which EAPOL-Key

    PcapWriter writer_;
    SdPcapSink sink_;
    HandshakeTracker tracker_;

    Slot ring_[kRingDepth];
    volatile uint16_t head_ = 0;   // written by the WiFi task
    volatile uint16_t tail_ = 0;   // written by the main task
    portMUX_TYPE mux_ = portMUX_INITIALIZER_UNLOCKED;
};

} // namespace mal

#else  // !MAL_NET_CAPTURE: inert stub (card-less / SPI-SD / radio-less board)

namespace mal {
class Game;
class NetCapture {
public:
    void begin(Game*) {}
    bool wants() const { return false; }
    void service(uint32_t) {}
    void ensureDown() {}
};
} // namespace mal

#endif // MAL_NET_CAPTURE
