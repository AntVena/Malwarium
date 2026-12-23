#include "core/app/game.h"

#include <cstdio>
#include <memory>
#include <utility>

#include "tunables.h"
#include "core/app/game_internal.h"
#include "core/model/lcg.h"
#include "core/net/flag_wire.h"

// game_flag.cpp: the handshake CTF (ORIENTATION, "Radio, sensing and pet-to-pet").
//
// A new capture opens a FLAG on its BSSID and goes Hot. While Hot the flag rides the
// HELLO beacon as a digest (flag_wire.h), and any operator in capture mode whose own scan
// matches the digest, or whose home network it is, can challenge for it in a LINK duel
// (game_pvp.cpp). The holder is running with it, so it does not get to refuse: a chaser
// pulls it off whatever screen it is on (or takes the turn after it, where the screen cannot
// be cut into), and the screen comes back after the fight. A winning challenger takes the
// flag and goes Hot on a fresh window; the loser is locked out of that network for
// kFlagLockoutMs. The SHAKE is paid when the flag BANKS:
//   - the window runs out uncontested: the SHAKE and a Sealed Cache (the hold bonus);
//   - the holder seals early, or loses sight of the network for
//     kFlagLostSightSweeps sweeps: the SHAKE alone.
// A flag duel in progress holds the bank until it settles, so a window that runs out
// mid-fight still goes to whoever wins it.

namespace mal {

void Game::openFlag(uint64_t bssid, FlagSource source) {
    if (flag_) bankFlag(FlagHeld::CutShort);
    lcgAdvance(rng_);
    flag_ = FlagRun::opened(bssid, rng_, source);
    flag_->lastSweepAskMs = nowMs_;
    markSaveDirty();
    dirty_ = true;
}

void Game::bankFlag(FlagHeld held) {
    if (!flag_) return;
    const bool bonus = held == FlagHeld::WholeWindow;
    ++op_.cant.handshakesSeen;
    if (flag_->source == FlagSource::Elsewhere) handshakeLedger_.insert(flag_->bssid);
    log_.push(LogEventType::ItemGained, bonus ? "FLAG HELD" : "FLAG BANKED");
    if (bonus) {
        ++op_.tallies.flagsHeld;
        const char* id = rollHandshakeCaptureCacheId(rollD100());
        inventory_.add(id, 1);
        const ItemDef* got = registry_.item(id);
        char buf[32];
        std::snprintf(buf, sizeof(buf), "FOUND %s", got ? got->displayName : id);
        log_.push(LogEventType::ItemGained, buf);
    }
    flag_.reset();
    markSaveDirty();
    dirty_ = true;
}

void Game::flagTick() {
    if (!flag_) return;
    if (pvp_ && pvp_->staked() && !pvp_->challenger && pvpSessionLive()) return;
    if (auditCapture_.broadcasting()) {
        // LINK holds the radio for the chasers, so the scan only runs when asked.
        if (flagCatchable() && nowMs_ - flag_->lastSweepAskMs >= kFlagSweepMs) {
            flag_->lastSweepAskMs = nowMs_;
            networkSightings_.askSweep();
        }
        return;
    }
    bankFlag(auditCapture_.lastSealWasExpiry() ? FlagHeld::WholeWindow : FlagHeld::CutShort);
}

uint32_t Game::heldFlagSecs() const {
    if (!flag_ || !auditCapture_.broadcasting()) return 0;
    return (auditCapture_.hotRemainingMs(nowMs_) + 999) / 1000;
}

bool Game::peerFlagOpen(uint64_t key, uint64_t* bssid) const {
    if (flag_) return false;
    const PeerHello* h = peerSightings_.find(key, nowMs_);
    if (!h || !h->hasFlag()) return false;
    // Home needs neither capture mode nor a scan: anyone may defend their own network.
    if (homeFlagHeld(*h)) {
        if (op_.cant.flagLocked(op_.homeNetworkKey, lifetimeUptimeMs())) return false;
        if (bssid) *bssid = op_.homeNetworkKey;
        return true;
    }
    if (!auditCapture_.enabled()) return false;
    const NetworkSightings::Sighting* nets[kNetVisibleCap];
    const int n = networkSightings_.inRange(nets, kNetVisibleCap, nowMs_);
    for (int i = 0; i < n; ++i) {
        if (flagDigest(nets[i]->key, h->flagNonce) != h->flagDigest) continue;
        if (op_.cant.flagLocked(nets[i]->key, lifetimeUptimeMs())) return false;
        if (bssid) *bssid = nets[i]->key;
        return true;
    }
    return false;
}

bool Game::homeFlagHeld(const PeerHello& h) const {
    return hasHomeNetwork() && h.hasFlag() &&
           flagDigest(op_.homeNetworkKey, h.flagNonce) == h.flagDigest;
}

void Game::homeWatchTick() {
    if (settings_.link == LinkMode::Off || !hasHomeNetwork()) {
        linkWatch_ = LinkWatch{};
        homeFlag_.reset();
        return;
    }
    // Each listen would tear an armed capture's radio down mid-handshake.
    if (settings_.link != LinkMode::Responsive || auditCapture_.armed()) linkWatch_.pause();
    else linkWatch_.tick(nowMs_);
    if (pvpSessionLive() || flagCatchable()) linkWatch_.notePlay(nowMs_);

    const uint32_t shown = homeFlag_ ? homeFlag_->nonce : 0;
    dropStaleHomeFlag();
    hearHomeFlag();
    if (homeFlag_ && homeFlag_->nonce != shown) announceHomeFlag();
    // Taken back, or lost trying: either way there is nothing left to call the operator to.
    if (homeFlag_ && (flag_ || op_.cant.flagLocked(op_.homeNetworkKey, lifetimeUptimeMs())))
        homeFlag_.reset();
    if ((homeFlag_ ? homeFlag_->nonce : 0) != shown) dirty_ = true;
}

// Its holder has moved on to another flag, or its window has run out.
void Game::dropStaleHomeFlag() {
    if (!homeFlag_) return;
    const PeerHello* h = peerSightings_.find(homeFlag_->holder, nowMs_);
    if ((h && h->flagNonce != homeFlag_->nonce) ||
        static_cast<int32_t>(nowMs_ - homeFlag_->endsMs) >= 0)
        homeFlag_.reset();
}

void Game::hearHomeFlag() {
    const PeerSightings::Sighting* near[kPeerVisibleCap];
    const int n = peerSightings_.inRange(near, kPeerVisibleCap, nowMs_);
    for (int i = 0; i < n; ++i) {
        const PeerHello& h = near[i]->hello;
        const uint32_t endsMs = near[i]->lastSeenMs + h.flagSecs * 1000u;
        if (!homeFlagHeld(h) || static_cast<int32_t>(nowMs_ - endsMs) >= 0) continue;
        linkWatch_.notePlay(nowMs_);
        if (!peerFlagOpen(near[i]->key, nullptr) || !pet_.creature || inEggPhase()) continue;
        HomeFlag f;
        f.holder = near[i]->key;
        f.nonce = h.flagNonce;
        f.endsMs = endsMs;
        std::snprintf(f.tag, sizeof(f.tag), "%s", h.tag[0] ? h.tag : "UNKNOWN OP");
        homeFlag_ = f;
        return;
    }
}

void Game::announceHomeFlag() {
    char line[28];
    std::snprintf(line, sizeof(line), "%s HAS YOUR NET", homeFlag_->tag);
    log_.push(LogEventType::ItemUsed, line);
    playSound(Sound::HomeFlag);
    screenWake_ = true;
}

void Game::noteScanSweepDone(bool harvested) {
    networkSightings_.clearSweepAsk();
    if (!harvested || !flag_ || !auditCapture_.broadcasting()) return;
    // flagTick banks it on the next tick, without the bonus: the seal was not the window
    // running out.
    if (flag_->sweepDone()) auditCapture_.sealActive(nowMs_);
}

bool Game::flagInviteValid(const PvpFrame& f) const {
    return flag_ && auditCapture_.broadcasting() && flag_->nonce == f.flagNonce &&
           flagProof(flag_->bssid, f.flagNonce, f.session) == f.flagProof;
}

// A decided flag fight waiting to be shown (PvpPhase::Caught): first for a screen it can cut
// into, however long that takes. The chaser is not waiting on it.
void Game::caughtTick() {
    if (nav_ == Nav::ModalCSF) {   // the pet that would have fought is gone
        settleFlagDuel();
        endPvpSession("DUEL INTERRUPTED", PvpNotice::Silent);
        return;
    }
    if (screenRow(nav_).caught == Caught::Interrupts) catchHolder();
}

void Game::openLinkScreen(uint64_t focus) {
    face_ = Face::Hacker;
    cursor_ = 0;
    while (enteredHackerId() != HackerSlotId::Link) ++cursor_;
    nav_ = Nav::Submenu;
    const PeerSightings::Sighting* near[kPeerVisibleCap];
    int row = peerSightings_.inRange(near, kPeerVisibleCap, nowMs_);   // the list's own order
    while (row > 0 && near[row - 1]->key != focus) --row;
    link_.enter(row > 0 ? row - 1 : 0);
    dirty_ = true;
}

void Game::catchHolder() {
    caughtFrom_.reset(new CaughtFrom{face_, nav_, cursor_, fight_});
    openLinkScreen();
    screenWake_ = true;
    lastInputMs_ = nowMs_;
    char line[28];
    std::snprintf(line, sizeof(line), "CAUGHT BY %s", pvp_->peerTag);
    log_.push(LogEventType::ItemUsed, line);
    startPvpBattle();
}

void Game::resumeCaught() {
    if (!caughtFrom_) return;
    const std::unique_ptr<CaughtFrom> from = std::move(caughtFrom_);
    // Off the LINK screen, something else owns the device now, as it would have done had it
    // cut into the held screen directly.
    if (!linkScreenOpen()) return;
    face_ = from->face;
    nav_ = from->nav;
    cursor_ = from->cursor;
    fight_ = std::move(from->fight);
    lastInputMs_ = nowMs_;
    dirty_ = true;
}

// Paid when the seed is agreed, before a blow is shown: switching off to dodge the verdict
// finds it already saved.
void Game::payFlagLoss() {
    PvpSession& p = *pvp_;
    const uint32_t now = lifetimeUptimeMs();
    op_.cant.lockFlag(p.flagBssid, now + kFlagLockoutMs, now);
    if (!p.challenger && flag_) {
        flag_.reset();
        auditCapture_.sealActive(nowMs_);
    }
    p.lossSaved = saveNow();
}

void Game::settleFlagDuel() {
    const PvpSession& p = *pvp_;
    if (p.challenger && p.won) {
        auditCapture_.takeHot(nowMs_);
        openFlag(p.flagBssid, FlagSource::Elsewhere);
        ++op_.tallies.flagsTaken;
        log_.push(LogEventType::ItemGained, "TOOK THE FLAG");
    } else if (!p.challenger && (p.won || p.drawn)) {
        ++op_.tallies.flagsDefended;
    } else if (!p.challenger) {   // a draw left it where it was
        log_.push(LogEventType::ItemUsed, "LOST THE FLAG");
    }
    markSaveDirty();
}

}  // namespace mal
