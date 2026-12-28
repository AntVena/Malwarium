// net_link.h: device-tier ESP-NOW, and only the radio. It carries the HELLO beacon
// (core/net/peer_link.h), broadcast, and the 1v1 duel (core/net/pvp_link.h), unicast. Received
// frames wait for the main loop and go to the engine undecoded.
//
// CONNECTIONLESS: the people we merely HEAR never enter the 20-entry ESP-NOW peer table.
//
// SAME CHANNEL OR NOTHING: frames ride whatever channel the radio is parked on, and two
// unassociated devices cannot agree on one. So PEER_LINK_CHANNEL is a constant.
//
// TWO WAYS TO GET AIRTIME, because an unassociated listener cannot use modem sleep, so there is no
// cheap always-on mode:
// service(): this tier OWNS the radio, only while something cannot wait (wants()).
// piggyback(): a scan's sweep has left the radio hot, and PEER_BURST_MS more of it costs far less
// than a power cycle. The ambient path, so it exists only while the scan runs.
#pragma once

#include <cstdint>
#include <cstring>

#include "config.h"
#include "core/app/game.h"
#include "core/net/frame_inbox.h"
#include "core/net/peer_link.h"
#include "core/net/pvp_link.h"

#if LINK_ENABLED
#  include <WiFi.h>
#  include <esp_mac.h>
#  include <esp_now.h>
#  include <esp_wifi.h>
#endif

namespace mal {

class NetLink {
public:
    // Does NOT power the radio: the RadioArbiter decides when.
    void begin(Game* game) {
        game_ = game;
#if LINK_ENABLED
        instance_ = this;
        // Duels need the MAC to decide who hosts (pvpHostIsLocal). esp_read_mac needs no radio, so
        // it is known from boot.
        uint8_t mac[6] = {0};
        if (esp_read_mac(mac, ESP_MAC_WIFI_STA) == ESP_OK && game_)
            game_->setLocalRadioMac(mac);
#endif
    }

    // Whether to OWN the radio now (Game::linkForegroundWanted). Ambient LINK never does: it rides
    // the scan's window.
    bool wants() const {
#if LINK_ENABLED
        return game_ && game_->linkForegroundWanted();
#else
        return false;
#endif
    }

    // One step, once the arbiter has granted the radio. Non-blocking.
    void service(uint32_t nowMs) {
#if LINK_ENABLED
        if (!game_) return;
        if (!radioOn_) {
            WiFi.mode(WIFI_STA);
            WiFi.disconnect(false, false);
            esp_wifi_set_channel(PEER_LINK_CHANNEL, WIFI_SECOND_CHAN_NONE);
            radioOn_ = true;
            lastBeaconMs_ = nowMs - PEER_BEACON_INTERVAL_MS;   // announce immediately
            Serial.println("[link] radio up (STA, esp-now broadcast)");
        }
        if (!startEspNow()) return;   // tried again next pass; ensureDown still has the radio
        converse(nowMs);
#else
        (void)nowMs;
#endif
    }

    // The arbiter keeps the SCAN owner up while this holds, so a window lasts PEER_BURST_MS and not
    // one loop.
    bool windowOpen(uint32_t nowMs) const {
#if LINK_ENABLED
        return windowOpen_ && game_ && game_->linkWanted() &&
               nowMs - windowStartMs_ < PEER_BURST_MS;
#else
        (void)nowMs;
        return false;
#endif
    }

    // Announce and listen on the scan's hot radio, only between sweeps. The scan still owns its
    // power, and its next sweep covers every channel wherever this parked it. ensureDown() ends the
    // window.
    void piggyback(uint32_t nowMs) {
#if LINK_ENABLED
        if (!game_ || !game_->linkWanted()) return;
        if (!windowOpen_) {
            esp_wifi_set_channel(PEER_LINK_CHANNEL, WIFI_SECOND_CHAN_NONE);
            if (!startEspNow()) return;
            windowOpen_ = true;
            windowStartMs_ = nowMs;
            lastBeaconMs_ = nowMs - PEER_BEACON_INTERVAL_MS;   // announce immediately
        }
        converse(nowMs);
#else
        (void)nowMs;
#endif
    }

    // Idempotent; safe to call every loop.
    void ensureDown() {
#if LINK_ENABLED
        if (espNowUp_) drainInbox();   // whoever was heard since the last pass still counts
        stopEspNow();
        if (radioOn_) {
            WiFi.mode(WIFI_OFF);
            radioOn_ = false;
        }
        windowOpen_ = false;
#endif
    }

private:
#if LINK_ENABLED
    void converse(uint32_t nowMs) {
        // A RESPONSIVE listen holds the radio without the consent to speak.
        if (game_->linkWanted() && nowMs - lastBeaconMs_ >= PEER_BEACON_INTERVAL_MS) {
            announce();
            lastBeaconMs_ = nowMs;
        }
        drainInbox();
        drainDuelFrames();
    }

    bool startEspNow() {
        if (espNowUp_) return true;
        if (esp_now_init() != ESP_OK) return false;
        esp_now_register_recv_cb(&NetLink::onRecv);
        // Sending needs a peer entry even for broadcast. Receiving does not.
        esp_now_peer_info_t peer = {};
        std::memset(peer.peer_addr, 0xFF, ESP_NOW_ETH_ALEN);
        peer.channel = PEER_LINK_CHANNEL;
        peer.encrypt = false;
        peer.ifidx = WIFI_IF_STA;
        esp_now_add_peer(&peer);
        espNowUp_ = true;
        return true;
    }

    void stopEspNow() {
        if (!espNowUp_) return;
        esp_now_unregister_recv_cb();
        esp_now_deinit();
        espNowUp_ = false;
    }

    void announce() {
        if (!espNowUp_ || !game_) return;
        const PeerHello hello = game_->peerHello();
        uint8_t frame[kPeerHelloSize];
        if (encodePeerHello(hello, frame, sizeof(frame)) != kPeerHelloSize) return;
        static const uint8_t kBroadcast[6] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
        esp_now_send(kBroadcast, frame, kPeerHelloSize);
    }

    // Send every duel frame the engine has queued (LinkPlay::takeOut).
    // The addressee STAYS registered: esp_now_send() returns long before the radio transmits, so
    // removing the peer after it can lose the frame. A duel has one, and stopEspNow() drops the
    // table.
    void drainDuelFrames() {
        if (!espNowUp_ || !game_) return;
        uint8_t mac[6];
        uint8_t buf[kPvpFrameCap];
        size_t len = 0;
        while (game_->linkPlay().takeOut(mac, buf, sizeof(buf), &len)) {
            esp_now_peer_info_t peer = {};
            std::memcpy(peer.peer_addr, mac, ESP_NOW_ETH_ALEN);
            peer.channel = PEER_LINK_CHANNEL;
            peer.encrypt = false;
            peer.ifidx = WIFI_IF_STA;
            esp_now_add_peer(&peer);          // already-present is fine; the send is what matters
            const esp_err_t err = esp_now_send(mac, buf, len);
            Serial.printf("[pvp] tx type=%u len=%u -> %02X:%02X err=%d\n",
                          static_cast<unsigned>(buf[5]), static_cast<unsigned>(len),
                          mac[4], mac[5], static_cast<int>(err));
        }
    }

    // THE DEFERRAL IS THE POINT. onRecv runs in the WiFi task, and what a frame leads to (a roster
    // the PEERS screen is walking, a card write, a fight) belongs to the main loop.
    void drainInbox() {
        if (!game_) return;
        HelloInbox::Frame hello;
        while (takeFrame(hellos_, &hello)) game_->registerPeer(hello.mac, hello.buf, hello.len);
        DuelInbox::Frame r;
        while (takeFrame(duels_, &r)) {
            Serial.printf("[pvp] rx type=%u len=%u from %02X:%02X\n",
                          static_cast<unsigned>(r.len > 5 ? r.buf[5] : 0),
                          static_cast<unsigned>(r.len), r.mac[4], r.mac[5]);
            game_->linkPlay().onFrame(*game_, r.mac, r.buf, r.len);
        }
        // So a stalled handshake says which stage it died at.
        const PvpSession* duel = game_->linkPlay().session();
        const uint8_t phase = static_cast<uint8_t>(game_->linkPlay().phase());
        if (phase != lastPhase_) {
            static const char* kNames[] = {"idle", "inviting", "invited",
                                           "arming", "caught", "fighting", "result"};
            static_assert(sizeof(kNames) / sizeof(kNames[0]) ==
                              static_cast<size_t>(PvpPhase::Result) + 1,
                          "one name per PvpPhase");
            Serial.printf("[pvp] phase %s -> %s (host=%d)\n", kNames[lastPhase_],
                          kNames[phase], duel && duel->host ? 1 : 0);
            lastPhase_ = phase;
        }
    }

    // A plain C callback in the WiFi task, so the one live instance is routed through here.
    // Two inboxes, because beacons vastly outnumber duel frames and must not crowd out a handshake.
    // The engine's decoders decide what a frame really is.
    static void onRecv(const uint8_t* mac, const uint8_t* data, int len) {
        if (!instance_ || len <= 0) return;
        const size_t n = static_cast<size_t>(len);
        portENTER_CRITICAL(&instance_->mux_);
        if (isPvpFrame(data, n)) instance_->duels_.push(mac, data, n);
        else if (n == kPeerHelloSize) instance_->hellos_.push(mac, data, n);
        portEXIT_CRITICAL(&instance_->mux_);
    }

    template <typename Inbox>
    bool takeFrame(Inbox& from, typename Inbox::Frame* out) {
        portENTER_CRITICAL(&mux_);
        const bool got = from.take(out);
        portEXIT_CRITICAL(&mux_);
        return got;
    }

    // A whole handshake inside one loop, and a table of operators beaconing while one frame is
    // painted.
    using DuelInbox = FrameInbox<kPvpFrameCap, 4>;
    using HelloInbox = FrameInbox<kPeerHelloSize, 8>;
    DuelInbox duels_;
    HelloInbox hellos_;
    portMUX_TYPE mux_ = portMUX_INITIALIZER_UNLOCKED;   // held across every push and take

    static NetLink* instance_;
    bool radioOn_ = false;
    bool espNowUp_ = false;
    uint8_t lastPhase_ = 0;
    uint32_t lastBeaconMs_ = 0;
    bool windowOpen_ = false;     // an ambient window on the scan's radio (piggyback)
    uint32_t windowStartMs_ = 0;
#endif
    Game* game_ = nullptr;
};

#if LINK_ENABLED
inline NetLink* NetLink::instance_ = nullptr;
#endif

}  // namespace mal
