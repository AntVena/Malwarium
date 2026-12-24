#include "core/app/game/link_play.h"

#include <algorithm>
#include <cstdio>

#include "core/app/player.h"
#include "core/app/settings.h"
#include "core/net/flag_wire.h"
#include "tunables.h"

// The handshake flag: holding one, hearing one on the home network, and what a duel for one
// moves (link_play.h).

namespace mal {

namespace {
bool homeFlagHeldBy(const LinkPlayHost& host, const PeerHello& h) {
    const Operator& op = host.operatorRecord();
    return op.hasHomeNetwork() && h.hasFlag() &&
           flagDigest(op.homeNetworkKey, h.flagNonce) == h.flagDigest;
}

bool lockedOut(const LinkPlayHost& host, uint64_t bssid) {
    return host.operatorRecord().cant.flagLocked(bssid, host.lifetimeUptimeMs());
}
}  // namespace

// --- Holding one ---------------------------------------------------------------

void LinkPlay::openFlag(LinkPlayHost& host, uint64_t bssid, FlagSource source) {
    bankFlag(host, Held::CutShort);
    flag_ = FlagRun::opened(bssid, host.drawRandom(), source);
    flag_->lastSweepAskMs = host.nowMs();
    host.markSaveDirty();
    host.markDirty();
}

void LinkPlay::bankFlag(LinkPlayHost& host, Held held) {
    if (!flag_) return;
    Operator& op = host.player().op;
    ++op.cant.handshakesSeen;
    if (flag_->source == FlagSource::Elsewhere)
        host.airwaves().handshakes().insert(flag_->bssid);
    flag_.reset();
    const bool bonus = held == Held::WholeWindow;
    host.note(LogEventType::ItemGained, bonus ? "FLAG HELD" : "FLAG BANKED");
    if (bonus) {
        ++op.tallies.flagsHeld;
        host.payHeldFlag();
    }
    host.markSaveDirty();
    host.markDirty();
}

void LinkPlay::restoreFlag(uint64_t bssid) {
    flag_.reset();
    if (bssid) flag_ = FlagRun::opened(bssid, 1u, FlagSource::Elsewhere);
}

void LinkPlay::forgetFlags() {
    flag_.reset();
    homeFlag_.reset();
}

void LinkPlay::tickFlags(LinkPlayHost& host) {
    tickHomeWatch(host);
    tickHeldFlag(host);
}

void LinkPlay::tickHeldFlag(LinkPlayHost& host) {
    if (!flag_) return;
    // A duel is deciding it: a window that runs out mid-fight still goes to whoever wins.
    if (live() && session_->caught()) return;
    const AuditCapture& capture = host.airwaves().capture();
    if (!capture.broadcasting()) {
        bankFlag(host, capture.lastSealWasExpiry() ? Held::WholeWindow : Held::CutShort);
        return;
    }
    // LINK holds the radio for the chasers, so the scan only runs when asked.
    if (catchable(host) && host.nowMs() - flag_->lastSweepAskMs >= kFlagSweepMs) {
        flag_->lastSweepAskMs = host.nowMs();
        host.airwaves().networks().askSweep();
    }
}

void LinkPlay::networkHeard(uint64_t bssid) {
    if (flag_ && flag_->bssid == bssid) flag_->seenThisSweep = true;
}

void LinkPlay::sweepDone(LinkPlayHost& host) {
    AuditCapture& capture = host.airwaves().capture();
    if (!flag_ || !capture.broadcasting()) return;
    // The next tick banks it, without the bonus: the window did not run out.
    if (flag_->sweepDone()) capture.sealActive(host.nowMs());
}

uint32_t LinkPlay::heldFlagSecs(const LinkPlayHost& host) const {
    const AuditCapture& capture = host.airwaves().capture();
    if (!flag_ || !capture.broadcasting()) return 0;
    return (capture.hotRemainingMs(host.nowMs()) + 999) / 1000;
}

bool LinkPlay::catchable(const LinkPlayHost& host) const {
    return host.settingsRecord().link != LinkMode::Off && flag_ &&
           host.airwaves().capture().broadcasting();
}

void LinkPlay::advertise(const LinkPlayHost& host, PeerHello* hello) const {
    if (!flag_ || !host.airwaves().capture().broadcasting()) return;
    hello->flagNonce = flag_->nonce;
    hello->flagDigest = flagDigest(flag_->bssid, flag_->nonce);
    hello->flagSecs = static_cast<uint8_t>(std::min<uint32_t>(heldFlagSecs(host), 255));
}

// --- Somebody else's -----------------------------------------------------------

bool LinkPlay::peerFlagOpen(const LinkPlayHost& host, uint64_t key, uint64_t* bssid) const {
    if (flag_) return false;
    const Airwaves& air = host.airwaves();
    const PeerHello* h = air.peers().find(key, host.nowMs());
    if (!h || !h->hasFlag()) return false;
    const auto openFor = [&](uint64_t network) {
        if (lockedOut(host, network)) return false;
        if (bssid) *bssid = network;
        return true;
    };
    // Home needs neither capture mode nor a scan: anyone may defend their own network.
    if (homeFlagHeldBy(host, *h)) return openFor(host.operatorRecord().homeNetworkKey);
    if (!air.capture().enabled()) return false;
    const NetworkSightings::Sighting* nets[kNetVisibleCap];
    const int n = air.networks().inRange(nets, kNetVisibleCap, host.nowMs());
    for (int i = 0; i < n; ++i)
        if (flagDigest(nets[i]->key, h->flagNonce) == h->flagDigest) return openFor(nets[i]->key);
    return false;
}

void LinkPlay::tickHomeWatch(LinkPlayHost& host) {
    const Operator& op = host.operatorRecord();
    LinkWatch& watch = host.airwaves().watch();
    const LinkMode mode = host.settingsRecord().link;
    if (mode == LinkMode::Off || !op.hasHomeNetwork()) {
        watch = LinkWatch{};
        homeFlag_.reset();
        return;
    }
    // Each listen would tear an armed capture's radio down mid-handshake.
    if (mode != LinkMode::Responsive || host.airwaves().capture().armed()) watch.pause();
    else watch.tick(host.nowMs());
    if (live() || catchable(host)) watch.notePlay(host.nowMs());

    const uint32_t shown = homeFlag_ ? homeFlag_->nonce : 0;
    dropStaleHomeFlag(host);
    hearHomeFlag(host);
    if (homeFlag_ && homeFlag_->nonce != shown) announceHomeFlag(host);
    // Taken back, or lost trying: either way there is nothing left to call the operator to.
    if (homeFlag_ && (flag_ || lockedOut(host, op.homeNetworkKey))) homeFlag_.reset();
    if ((homeFlag_ ? homeFlag_->nonce : 0) != shown) host.markDirty();
}

// Its holder has moved on to another flag, or its window has run out.
void LinkPlay::dropStaleHomeFlag(LinkPlayHost& host) {
    if (!homeFlag_) return;
    const PeerHello* h = host.airwaves().peers().find(homeFlag_->holder, host.nowMs());
    if ((h && h->flagNonce != homeFlag_->nonce) || !homeFlag_->ends.pending(host.nowMs()))
        homeFlag_.reset();
}

void LinkPlay::hearHomeFlag(LinkPlayHost& host) {
    const PeerSightings::Sighting* near[kPeerVisibleCap];
    const int n = host.airwaves().peers().inRange(near, kPeerVisibleCap, host.nowMs());
    for (int i = 0; i < n; ++i) {
        const PeerHello& h = near[i]->hello;
        const Deadline ends = Deadline::in(near[i]->lastSeenMs, h.flagSecs * 1000u);
        if (!homeFlagHeldBy(host, h) || !ends.pending(host.nowMs())) continue;
        host.airwaves().watch().notePlay(host.nowMs());
        if (!peerFlagOpen(host, near[i]->key, nullptr) || !host.petRecord().hatched()) continue;
        HomeFlag f;
        f.holder = near[i]->key;
        f.nonce = h.flagNonce;
        f.ends = ends;
        std::snprintf(f.tag, sizeof(f.tag), "%s", h.tag[0] ? h.tag : "UNKNOWN OP");
        homeFlag_ = f;
        return;
    }
}

void LinkPlay::announceHomeFlag(LinkPlayHost& host) {
    char line[28];
    std::snprintf(line, sizeof(line), "%s HAS YOUR NET", homeFlag_->tag);
    host.note(LogEventType::ItemUsed, line);
    host.playSound(Sound::HomeFlag);
    screenWake_ = true;
}

// --- A duel for one ------------------------------------------------------------

// A staked INVITE names the flag this device holds and proves the same network.
bool LinkPlay::inviteProvesFlag(const LinkPlayHost& host, const PvpFrame& f) const {
    return flag_ && host.airwaves().capture().broadcasting() && flag_->nonce == f.stake.nonce &&
           flagProof(flag_->bssid, f.stake.nonce, f.session) == f.stake.proof;
}

// Decided and waiting to be shown (PvpPhase::Caught): first for a screen it can cut into,
// however long that takes. The chaser is not waiting on it.
void LinkPlay::tickCaught(LinkPlayHost& host) {
    switch (host.duelRoom()) {
        case DuelRoom::Waits: return;
        case DuelRoom::NoPet:
            settleFlagDuel(host);
            end(host, "DUEL INTERRUPTED", Notice::Silent);
            return;
        case DuelRoom::Open: break;
    }
    host.cutInForDuel();
    screenWake_ = true;
    char line[28];
    std::snprintf(line, sizeof(line), "CAUGHT BY %s", session_->peerTag);
    host.note(LogEventType::ItemUsed, line);
    startFight(host);
}

// Paid when the seed is agreed, before a blow is shown: switching off to dodge the verdict
// finds it already saved.
void LinkPlay::payFlagLoss(LinkPlayHost& host) {
    PvpSession& s = *session_;
    host.player().op.cant.lockFlag(s.flagBssid, kFlagLockoutMs, host.lifetimeUptimeMs());
    if (!s.challenger && flag_) {
        flag_.reset();
        host.airwaves().capture().sealActive(host.nowMs());
    }
    s.lossSaved = host.saveNow();
}

void LinkPlay::settleFlagDuel(LinkPlayHost& host) {
    const PvpSession& s = *session_;
    OperatorTallies& tallies = host.player().op.tallies;
    if (s.challenger && s.won) {
        host.airwaves().capture().takeHot(host.nowMs());
        openFlag(host, s.flagBssid, FlagSource::Elsewhere);
        ++tallies.flagsTaken;
        host.note(LogEventType::ItemGained, "TOOK THE FLAG");
    } else if (!s.challenger && (s.won || s.drawn)) {   // a draw left it where it was
        ++tallies.flagsDefended;
    } else if (!s.challenger) {
        host.note(LogEventType::ItemUsed, "LOST THE FLAG");
    }
    host.markSaveDirty();
}

}  // namespace mal
