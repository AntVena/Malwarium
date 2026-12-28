// radio_arbiter.h: the single owner of the Wi-Fi radio. The scan, the capture, LINK, the 'Pedia AP
// and the home-network association need it in modes that CANNOT run at once. Each loop this picks
// ONE owner or none, forces every other fully down, and only then services it.
//
// Priority: UPDATE > AP > LINK > CAPTURE > SCAN (core/net/radio_choice.h).
// UPDATE outranks the AP because somebody is waiting on it, and it has no toggle to leave on: the
// job ends and the radio comes back. So checking for updates drops a phone browsing the 'Pedia
// until it finishes.
// LINK's claims are short, and never made while a capture is armed. CAPTURE outranks SCAN because a
// handshake will not wait.
//
// AMBIENT LINK IS NOT AN OWNER. The scan lends it a radio that is already hot (NetLink::piggyback),
// and stays the owner until that window closes.
//
// A capture is refused on a low battery, and a live one sealed: the radio is the dominant draw.
#pragma once

#include <algorithm>
#include <cstdint>

#include "config.h"
#include "core/app/game.h"
#include "core/device/radio_status.h"
#include "core/net/radio_choice.h"
#include "platform/esp32/ap_server.h"
#include "platform/esp32/net_capture.h"
#include "platform/esp32/net_link.h"
#include "platform/esp32/net_sniff.h"
#include "platform/esp32/net_sta.h"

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

    // Call every loop(). Non-blocking.
    void poll(uint32_t nowMs) {
        if (!game_ || !sniff_ || !capture_ || !ap_ || !link_ || !sta_) return;

        guardBattery(nowMs);
        const Owner want = desired(nowMs);
        if (want != owner_) handOver(want);
        standDownOthers(want);
        service(want, nowMs);
    }

    Owner owner() const { return owner_; }

    // For sizing the main loop's light-sleep. Only the scan's sweeps and LINK's RESPONSIVE listens
    // power down between turns; any other consumer owns the radio or wants nothing. UINT32_MAX:
    // nothing is scheduled.
    uint32_t msUntilRadioWake(uint32_t nowMs) const {
        if (!sniff_ || !game_) return UINT32_MAX;
        return std::min(sniff_->msUntilNextSweep(nowMs),
                        game_->airwaves().watch().msUntilListen(nowMs));
    }

    // Off the air whatever is wanted, sealing a live capture so its .pcap is closed whole. For the
    // caller about to stop calling poll() (travel sleep): poll() would put it straight back.
    void standDown(uint32_t nowMs) {
        if (!game_ || !sniff_ || !capture_ || !ap_ || !link_ || !sta_) return;
        game_->airwaves().capture().sealActive(nowMs);
        sta_->ensureDown();
        ap_->ensureDown();
        link_->ensureDown();
        capture_->ensureDown();
        sniff_->ensureDown();
        owner_ = Owner::None;
        game_->setRadioOwner(Owner::None);
    }

private:
    // The toggle's intent is kept, so a capture re-arms once charged.
    void guardBattery(uint32_t nowMs) {
        if (!batteryOkForCapture() && game_->airwaves().capture().capturing()) {
            game_->airwaves().capture().sealActive(nowMs);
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
        // So a screen can say which contender is live, and not that its own toggle is.
        game_->setRadioOwner(want);
    }

    // BEFORE the owner is serviced: AP and STA are only safe because the other is fully down first.
    void standDownOthers(Owner want) {
        if (want != Owner::Update) sta_->ensureDown();
        if (want != Owner::Ap) ap_->ensureDown();
        // Never mid-sweep: parking the channel would corrupt the results being collected.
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
        RadioClaims claims;
        claims.update = sta_->wants();
        claims.ap = ap_->wants();
        claims.link = link_->wants();
        claims.capture = capture_->wants();
        claims.scan = sniff_->wants(nowMs);
        claims.sweepAsked = game_->airwaves().networks().sweepAsked();
        claims.linkWindow = link_->windowOpen(nowMs);
        return chooseRadioOwner(claims, game_->deviceStatus().powerStatus());
    }

    bool batteryOkForCapture() const {
        return batteryAllowsCapture(game_->deviceStatus().powerStatus());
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
