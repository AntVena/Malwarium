// radio_arbiter.h: the single owner of the Wi-Fi radio (RF arbitration).
//
// AUDIT SCAN (net_sniff.h, passive discovery), AUDIT CAPTURE (net_capture.h,
// promiscuous EAPOL sniff), pet-to-pet LINK (net_link.h, ESP-NOW broadcast), the
// 'Pedia AP (ap_server.h) and the home-network association (net_sta.h) all want the
// radio and CANNOT run at once: they variously drive the Arduino WiFi scan stack,
// raw esp_wifi promiscuous mode, a channel-parked ESP-NOW session, a SoftAP, and a
// station association. This is the arbiter that guarantees they never both power it:
// each loop it picks ONE owner (or none), forces every non-owner fully down
// (WIFI_OFF), then services the owner. Nobody wanting the radio ⇒ fully powered down.
//
// Priority: UPDATE > AP > LINK > CAPTURE > SCAN.
//
// UPDATE (the STA association) sits ABOVE the AP, which is the one place a lower
// layer outranks a user-facing service, and it is deliberate: an association is only
// ever wanted while an update job the operator just started is running
// (Game::netConnectWanted), and a job somebody is waiting on outranks a toggle
// somebody left on. It also cannot become a standing claim: there is no permission
// to leave switched on, so the job ending is the radio coming back, and whichever
// toggle was already on takes it again with no bookkeeping. The visible consequence:
// checking for updates while the 'Pedia AP is up drops the AP, so a phone browsing
// the 'Pedia loses its connection until the check finishes.
//
// AP and STA want the Wi-Fi stack in incompatible modes, so they can never be
// co-resident: the stand-down-then-service ordering below is what enforces that.
// Provisioning has the opposite requirement (the AP must be up before there are any
// credentials to use), which is why the setup portal scans in WIFI_AP_STA inside the
// AP owner and never associates: storing credentials and using them are two separate
// flows, and only the second one comes through here as the Update owner.
//
// Below the AP: LINK only asks while PEERS or LINK is open, a duel is live, a flag is
// held, or RESPONSIVE takes one of its listens (Game::linkForegroundWanted). The screens are
// live, seconds-long, user-present acts, a held flag lasts one hot window, during which no
// capture is armed, and a listen is never taken while one is. Below that, CAPTURE outranks
// SCAN (a live/armed handshake session is the
// higher-intent, time-sensitive activity; discovery resumes when it seals).
//
// AMBIENT LINK IS NOT AN OWNER. Leaving the LINK toggle on never claims the radio:
// an unassociated ESP-NOW listener cannot use modem sleep, so an always-on ambient
// mode would simply hold the receiver open. Instead the arbiter lends it the SCAN
// owner's hot radio the instant a sweep harvests (piggyback below) and keeps the scan its
// owner until the window closes (NetLink::windowOpen, PEER_BURST_MS), which costs that
// window rather than a whole power cycle. Then the radio powers down until the next sweep
// (net_sniff.h duty-cycling), so the SoC sleeps through the rest of the gap.
//
// A low-battery guard sits in front of capture: below kAuditMinBatteryPct SoC on
// battery, capture is refused and any live session is sealed (SM sealActive keeps
// the toggle intent, so it re-arms once charged): the radio is the dominant
// draw, so we don't let a headless capture flatten the pack.
//
// Device-only (references the esp32 net_sniff / net_capture tiers); compiled only
// into the esp32 build, so no native stub is needed.
#pragma once

#include <algorithm>
#include <cstdint>

#include "config.h"
#include "core/app/game.h"
#include "core/device/radio_status.h"
#include "platform/esp32/ap_server.h"
#include "platform/esp32/net_capture.h"
#include "platform/esp32/net_link.h"
#include "platform/esp32/net_sniff.h"
#include "platform/esp32/net_sta.h"
#include "tunables.h"

#if MAL_NET_CAPTURE
#  include <Arduino.h>  // Serial (one-line owner-change trace)
#endif

namespace mal {

class RadioArbiter {
public:
    using Owner = RadioOwner;   // reported to the engine as it stands

    void begin(Game* game, NetSniff* sniff, NetCapture* capture, ApServer* ap,
               NetLink* link, NetSta* sta) {
        game_ = game;
        sniff_ = sniff;
        capture_ = capture;
        ap_ = ap;
        link_ = link;
        sta_ = sta;
    }

    // Call every loop(). Enforces the battery guard, resolves the single owner,
    // stands the others down, and services the owner. Non-blocking.
    void poll(uint32_t nowMs) {
        if (!game_ || !sniff_ || !capture_ || !ap_ || !link_ || !sta_) return;

        guardBattery(nowMs);
        const Owner want = desired(nowMs);
        if (want != owner_) handOver(want);
        standDownOthers(want);
        service(want, nowMs);
    }

    Owner owner() const { return owner_; }

    // ms until a dormant consumer next needs the radio, for sizing the main loop's idle
    // light-sleep (platform/esp32/main.cpp). Two keep a schedule and power the radio down
    // between turns: the passive scan's sweeps (net_sniff.h) and LINK's RESPONSIVE listens
    // (core/net/link_watch.h). Every other consumer either wants the radio continuously (and
    // is then the owner, so the loop never light-sleeps) or not at all. UINT32_MAX means
    // "nothing scheduled, use the default fallback".
    uint32_t msUntilRadioWake(uint32_t nowMs) const {
        if (!sniff_ || !game_) return UINT32_MAX;
        return std::min(sniff_->msUntilNextSweep(nowMs), game_->msUntilLinkListen(nowMs));
    }

    // Take the radio off the air regardless of what any consumer wants, sealing a
    // live capture so its .pcap sink is flushed and closed rather than truncated.
    // poll() would put straight back whatever the persisted opt-ins ask for, so this
    // is for the one caller that is about to stop calling poll() at all: travel sleep
    // (platform/esp32/main.cpp), on its way into a deep sleep the association would
    // not survive anyway. The opt-ins are untouched: a wake resolves them afresh.
    void standDown(uint32_t nowMs) {
        if (!game_ || !sniff_ || !capture_ || !ap_ || !link_ || !sta_) return;
        game_->auditCapture().sealActive(nowMs);
        sta_->ensureDown();
        ap_->ensureDown();
        link_->ensureDown();
        capture_->ensureDown();
        sniff_->ensureDown();
        owner_ = Owner::None;
        game_->setRadioOwner(Owner::None);
    }

private:
    // Low-battery guard (event-driven read of the last PowerStatus, no new
    // timer). Seal a live/armed capture before it drains the pack; keeps the
    // toggle intent so it re-arms when charged.
    void guardBattery(uint32_t nowMs) {
        if (!batteryOkForCapture() && game_->auditCapture().capturing()) {
            game_->auditCapture().sealActive(nowMs);
#if MAL_NET_CAPTURE
            if (!loggedBattSeal_) {
                Serial.println("[cap] battery low -> capture sealed");
                loggedBattSeal_ = true;
            }
        } else if (batteryOkForCapture()) {
            loggedBattSeal_ = false;
#endif
        }
    }

    void handOver(Owner want) {
#if MAL_NET_CAPTURE
        Serial.printf("[radio] owner %s -> %s free=%u largest=%u\n",
                      name(owner_), name(want),
                      (unsigned)ESP.getFreeHeap(), (unsigned)ESP.getMaxAllocHeap());
#endif
        owner_ = want;
        // Report the hand-off up to the engine, so the CFG RADIO group and
        // System Info can say which of the contenders is actually live
        // rather than each screen claiming its own toggle is running.
        game_->setRadioOwner(want);
    }

    // Every non-owner fully down BEFORE the owner is serviced, so the radio is never
    // double-owned across the hand-off. This ordering is what makes the mutually-exclusive
    // AP/STA modes safe: the AP is torn all the way down (WIFI_OFF) before the association
    // is ever attempted, and vice versa.
    void standDownOthers(Owner want) {
        if (want != Owner::Update) sta_->ensureDown();
        if (want != Owner::Ap) ap_->ensureDown();
        // LINK also speaks on the scan's radio, but never mid-sweep: parking the channel
        // would corrupt the results the scan is in the middle of collecting.
        const bool lent = want == Owner::Scan && sniff_->idleBetweenSweeps();
        if (want != Owner::Link && !lent) link_->ensureDown();
        if (want != Owner::Capture) capture_->ensureDown();
        if (want != Owner::Scan) sniff_->ensureDown();
    }

    void service(Owner owner, uint32_t nowMs) {
        switch (owner) {
            case Owner::Update: sta_->service(nowMs); break;
            case Owner::Ap: ap_->service(nowMs); break;
            case Owner::Link: link_->service(nowMs); break;
            case Owner::Capture: capture_->service(nowMs); break;
            case Owner::Scan:
                sniff_->service(nowMs);
                if (sniff_->idleBetweenSweeps()) link_->piggyback(nowMs);
                break;
            case Owner::None: break;
        }
    }

    Owner desired(uint32_t nowMs) const {
        // The association is the TOP owner: see the file banner. It can only want
        // the radio while an update job is actually running, so this never becomes a
        // standing claim that starves everything below.
        if (sta_->wants()) return Owner::Update;
        // AP is the next owner: a user-facing service the player explicitly turned
        // on preempts the audit radio. When the player switches it off, ap_->wants()
        // goes false and the radio falls through to whichever audit toggle is still
        // on, so audit resumes automatically (no extra bookkeeping needed).
        if (ap_->wants()) return Owner::Ap;
        // LINK's claims are all bounded (see the file banner), so it preempts a capture
        // the same way the AP does. One asked-for sweep goes first (Game::scanSweepAsked): a flag
        // challenge is matched against the scan, and a held flag is checked against it, and LINK
        // holding the radio would keep it stale.
        if (link_->wants())
            return game_->scanSweepAsked() && sniff_->wants(nowMs) ? Owner::Scan : Owner::Link;
        if (capture_->wants() && batteryOkForCapture()) return Owner::Capture;
        if (sniff_->wants(nowMs) || link_->windowOpen(nowMs)) return Owner::Scan;
        return Owner::None;
    }

    // Capture is only power-gated on battery; unknown/absent readings and external
    // power never block it (host/no-monitor builds, or plugged in to charge).
    bool batteryOkForCapture() const {
        const PowerStatus& p = game_->deviceStatus().powerStatus();
        if (!p.present || p.charging || p.percent < 0) return true;
        return p.percent >= kAuditMinBatteryPct;
    }

#if MAL_NET_CAPTURE
    static const char* name(Owner o) {
        switch (o) {
            case Owner::Update: return "UPDATE";
            case Owner::Ap: return "AP";
            case Owner::Link: return "LINK";
            case Owner::Capture: return "CAPTURE";
            case Owner::Scan: return "SCAN";
            default: return "none";
        }
    }
    bool loggedBattSeal_ = false;
#endif

    Game* game_ = nullptr;
    NetSniff* sniff_ = nullptr;
    NetCapture* capture_ = nullptr;
    ApServer* ap_ = nullptr;
    NetLink* link_ = nullptr;
    NetSta* sta_ = nullptr;
    Owner owner_ = Owner::None;
};

} // namespace mal
