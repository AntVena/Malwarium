// net_link.h: device-tier pet-to-pet discovery (ESP-NOW broadcast).
//
// Carries two formats over one radio: the HELLO beacon (core/net/peer_link.h), which
// is broadcast and announces this device, and the 1v1 duel handshake
// (core/net/pvp_link.h), which is unicast to one operator. Every received frame
// waits for the main loop, which hands it to the engine: Game::registerPeer for a beacon, Game::onPvpFrame for a duel
// frame, which owns the decoding, the snapshot, the roster and the session state.
// Nothing here parses a payload or decides what a meeting or a duel is; this file is
// the radio and nothing else. The two formats are told apart by their magic, so the
// engine seam that rejects one simply gets offered the other.
//
// CONNECTIONLESS. Broadcast frames need no pairing and no association, and the
// people we merely HEAR never enter the ESP-NOW peer table, so the met-list is
// bounded by storage rather than by the 20-peer limit. Only the broadcast address
// itself is registered, because sending requires a peer entry even for broadcast.
//
// SAME CHANNEL OR NOTHING. ESP-NOW frames ride whatever channel the radio is parked
// on, and two unassociated devices have no way to converge on one. PEER_LINK_CHANNEL
// (config.h) is the fixed meeting point; a device parked elsewhere is simply
// inaudible, which is why the channel is a config constant rather than a scan.
//
// TWO WAYS TO GET AIRTIME, because an unassociated listener cannot use Wi-Fi modem
// sleep (that needs an AP's DTIM beacons). Its receiver is on continuously, so
// there is no cheap always-on mode:
//   * service(): this tier OWNS the radio, beaconing, listening, and sending queued
//     duel frames continuously. The arbiter grants that only for the stretch a PEERS
//     or LINK screen is open, a duel is in flight or a flag is held
//     (Game::linkForegroundWanted), where the exchange has to be immediate. All are
//     short: a flag lasts one hot window.
//   * piggyback(): the audit SCAN owns a radio that is already hot and is idle
//     between sweeps. Announcing into that window costs the window, not a whole
//     power cycle. This is the ambient path, and it exists only while the scan runs
//     (Game::linkAmbientStarved is how the UI says so when it doesn't).
//
// Device-only; compiled only into the esp32 build behind LINK_ENABLED.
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
    // Wire the engine seam. Does NOT power the radio: the RadioArbiter decides when
    // this owner may run (service) vs must stand down (ensureDown).
    void begin(Game* game) {
        game_ = game;
#if LINK_ENABLED
        instance_ = this;
        // Hand the engine this device's own radio MAC. Duels need it to decide which
        // side hosts (pvpHostIsLocal, core/net/pvp_link.h), and esp_read_mac returns
        // the burned-in address without the radio being powered, so the identity is
        // known from boot rather than only once LINK first wins the arbiter. A build
        // without LINK never calls this, leaving the key 0 and duels inert.
        uint8_t mac[6] = {0};
        if (esp_read_mac(mac, ESP_MAC_WIFI_STA) == ESP_OK && game_)
            game_->setLocalRadioMac(mac);
#endif
    }

    // Whether this tier should OWN the radio right now. Only the foreground cases
    // (Game::linkForegroundWanted): the PEERS or LINK screen is open and wants
    // discovery inside a second, a duel session is mid-handshake, this device holds a flag a
    // chaser must be able to reach, or RESPONSIVE is taking a listen. None can wait on the
    // scan. Ambient LINK deliberately does not claim ownership: it rides the scan's window
    // instead, so LINK ON never powers the radio up on a schedule of its own.
    bool wants() const {
#if LINK_ENABLED
        return game_ && game_->linkForegroundWanted();
#else
        return false;
#endif
    }

    // Run one step ASSUMING the arbiter has granted this owner the radio: bring it
    // up in STA (never associating), park it on the rendezvous channel, and beacon
    // on PEER_BEACON_INTERVAL_MS. Receiving is interrupt-driven, so listening costs
    // nothing here beyond the radio already being on. Non-blocking.
    void service(uint32_t nowMs) {
#if LINK_ENABLED
        if (!game_) return;
        if (!radioOn_) {
            WiFi.mode(WIFI_STA);
            WiFi.disconnect(false, false);
            esp_wifi_set_channel(PEER_LINK_CHANNEL, WIFI_SECOND_CHAN_NONE);
            radioOn_ = true;
            if (!startEspNow()) { radioOn_ = false; return; }
            lastBeaconMs_ = nowMs - PEER_BEACON_INTERVAL_MS;   // announce immediately
            Serial.println("[link] radio up (STA, esp-now broadcast)");
        }
        // A RESPONSIVE listen holds the radio without the consent to speak.
        if (game_->linkWanted() && nowMs - lastBeaconMs_ >= PEER_BEACON_INTERVAL_MS) {
            announce();
            lastBeaconMs_ = nowMs;
        }
        drainInbox();
        drainDuelFrames();
#else
        (void)nowMs;
#endif
    }

    // Announce into a radio window the SCAN owner already has hot. Call only while
    // the scan is idle between sweeps; this parks the channel and beacons, and does
    // not touch the radio's power state: the scan still owns that, and its next
    // sweep re-sweeps every channel regardless of where we left it parked.
    //
    // The window is bounded by PEER_BURST_MS so a burst can't crowd out the sweep
    // cadence the scan exists to run.
    void piggyback(uint32_t nowMs) {
#if LINK_ENABLED
        if (!game_ || !game_->linkWanted()) return;
        drainInbox();
        drainDuelFrames();
        if (burstStartMs_ == 0 || nowMs - burstStartMs_ >= kBurstPeriodMs) {
            burstStartMs_ = nowMs;
            if (!espNowUp_) {
                esp_wifi_set_channel(PEER_LINK_CHANNEL, WIFI_SECOND_CHAN_NONE);
                if (!startEspNow()) return;
            }
            announce();
            lastBeaconMs_ = nowMs;
            return;
        }
        // Inside the open window: keep announcing, so a peer whose own window
        // overlaps ours by only part of its length still hears us.
        if (nowMs - burstStartMs_ < PEER_BURST_MS &&
            nowMs - lastBeaconMs_ >= PEER_BEACON_INTERVAL_MS) {
            announce();
            lastBeaconMs_ = nowMs;
        }
#else
        (void)nowMs;
#endif
    }

    // Fully release the radio (the arbiter handed it to another owner, or nobody
    // wants it). Idempotent; safe to call every loop.
    void ensureDown() {
#if LINK_ENABLED
        if (espNowUp_) drainInbox();   // whoever was heard since the last pass still counts
        stopEspNow();
        if (radioOn_) {
            WiFi.mode(WIFI_OFF);
            radioOn_ = false;
        }
        burstStartMs_ = 0;
#endif
    }

    bool radioOn() const {
#if LINK_ENABLED
        return radioOn_;
#else
        return false;
#endif
    }

private:
#if LINK_ENABLED
    // How often a piggyback window opens: once per scan cycle, since that is how
    // often the scan's radio-up window comes around to borrow.
    static constexpr uint32_t kBurstPeriodMs = NET_SNIFF_SCAN_INTERVAL_MS;

    bool startEspNow() {
        if (espNowUp_) return true;
        if (esp_now_init() != ESP_OK) return false;
        esp_now_register_recv_cb(&NetLink::onRecv);
        // Sending needs a peer entry even for broadcast; RECEIVING does not, which
        // is what keeps the met-list off the 20-peer table entirely.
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
        PeerHello hello;
        game_->buildPeerHello(&hello);
        uint8_t frame[kPeerHelloSize];
        if (encodePeerHello(hello, frame, sizeof(frame)) != kPeerHelloSize) return;
        static const uint8_t kBroadcast[6] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
        esp_now_send(kBroadcast, frame, kPeerHelloSize);
    }

    // Send every duel frame the engine has queued (Game::takePvpOut). UNICAST, which is
    // where the ESP-NOW peer table finally binds: broadcast needs no addressee but a
    // directed frame does.
    //
    // The addressee STAYS registered. esp_now_send() is asynchronous: it queues the
    // frame and returns long before the radio has actually transmitted it, so removing
    // the peer straight after the call can pull the entry out from under the pending
    // TX. A duel talks to exactly one operator, and stopEspNow()'s deinit drops the
    // whole table anyway, so holding one slot for the length of a session costs nothing
    // and is the only version that reliably transmits.
    void drainDuelFrames() {
        if (!espNowUp_ || !game_) return;
        uint8_t mac[6];
        uint8_t buf[kPvpFrameCap];
        size_t len = 0;
        while (game_->takePvpOut(mac, buf, sizeof(buf), &len)) {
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

    // Hand the engine every frame the radio buffered since the last loop.
    //
    // THE DEFERRAL IS THE POINT. onRecv runs in the WiFi task, and what a frame leads to
    // belongs to the main loop: a beacon can grow the roster the PEERS screen is walking
    // and write it to the card, and a duel frame allocates combatants, switches the nav
    // state and fills the outbox the main loop is draining. So the callback only copies
    // bytes, and every decision happens here, exactly like button input.
    void drainInbox() {
        if (!game_) return;
        HelloInbox::Frame hello;
        while (takeFrame(hellos_, &hello)) game_->registerPeer(hello.mac, hello.buf, hello.len);
        DuelInbox::Frame r;
        while (takeFrame(duels_, &r)) {
            Serial.printf("[pvp] rx type=%u len=%u from %02X:%02X\n",
                          static_cast<unsigned>(r.len > 5 ? r.buf[5] : 0),
                          static_cast<unsigned>(r.len), r.mac[4], r.mac[5]);
            game_->onPvpFrame(r.mac, r.buf, r.len);
        }
        // One line per transition, so a stalled handshake says which stage it died at
        // rather than going quiet.
        const uint8_t phase = static_cast<uint8_t>(game_->pvpPhase());
        if (phase != lastPhase_) {
            static const char* kNames[] = {"idle", "inviting", "invited",
                                           "arming", "caught", "fighting", "result"};
            static_assert(sizeof(kNames) / sizeof(kNames[0]) ==
                              static_cast<size_t>(PvpPhase::Result) + 1,
                          "one name per PvpPhase");
            Serial.printf("[pvp] phase %s -> %s (host=%d)\n", kNames[lastPhase_],
                          kNames[phase], game_->pvpLocalIsHost() ? 1 : 0);
            lastPhase_ = phase;
        }
    }

    // ESP-NOW hands frames to a plain C callback with no user pointer, so the single
    // live instance is routed through here. Runs in the WiFi task and only copies the
    // frame for the main loop to deal with (drainInbox).
    //
    // The two formats wait in two inboxes: beacons vastly outnumber duel frames, and a
    // handshake must not be crowded out by them. Only our own duel magic or a beacon's
    // exact size is worth a slot; the engine's decoders decide what a frame really is.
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

    // Deep enough for a whole handshake arriving inside one loop (a retrying peer can
    // land an ACCEPT and a START back to back), and for a table of operators beaconing
    // while one frame is painted.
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
    uint32_t burstStartMs_ = 0;   // 0 = no window opened yet this power-up
#endif
    Game* game_ = nullptr;
};

#if LINK_ENABLED
inline NetLink* NetLink::instance_ = nullptr;
#endif

}  // namespace mal
