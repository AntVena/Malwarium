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
// matches the digest can challenge for it in a LINK duel (game_pvp.cpp). The holder is
// running with it, so it does not get to refuse: a chaser pulls it off whatever screen it is
// on (or takes the turn after it, where the screen cannot be cut into), and the screen
// comes back after the fight. A winning challenger takes the flag and goes Hot on a fresh window; the loser is locked out of
// that network for kFlagLockoutMs. The SHAKE is paid when the flag BANKS:
//   - the window runs out uncontested: the SHAKE and a Sealed Cache (the hold bonus);
//   - the holder seals early, or loses sight of the network for
//     kFlagLostSightSweeps sweeps: the SHAKE alone.
// A flag duel in progress holds the bank until it settles, so a window that runs out
// mid-fight still goes to whoever wins it.

namespace mal {

void Game::openFlag(uint64_t bssid, bool inLedger) {
    if (flag_) bankFlag(false);
    lcgAdvance(rng_);
    flag_ = FlagRun::opened(bssid, rng_, inLedger);
    flag_->lastSweepAskMs = nowMs_;
    markSaveDirty();
    dirty_ = true;
}

void Game::bankFlag(bool bonus) {
    if (!flag_) return;
    ++op_.cant.handshakesSeen;
    if (!flag_->inLedger) handshakeLedger_.insert(flag_->bssid);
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
    bankFlag(auditCapture_.lastSealWasExpiry());
}

uint32_t Game::heldFlagSecs() const {
    if (!flag_ || !auditCapture_.broadcasting()) return 0;
    return (auditCapture_.hotRemainingMs(nowMs_) + 999) / 1000;
}

bool Game::peerFlagOpen(uint64_t key, uint64_t* bssid) const {
    if (flag_ || !auditCapture_.enabled()) return false;
    const PeerHello* h = peerSightings_.find(key, nowMs_);
    if (!h || !h->hasFlag()) return false;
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
// into, however long that takes, then for CAUGHT! to be read. The chaser is not waiting on
// any of it.
void Game::caughtTick() {
    if (nav_ == Nav::ModalCSF) {   // the pet that would have fought is gone
        settleFlagDuel();
        endPvpSession("DUEL INTERRUPTED", PvpNotice::Silent);
        return;
    }
    if (caughtFrom_ && linkScreenOpen()) {
        if (nowMs_ - pvp_->phaseStartMs >= kFlagCaughtHoldMs) startPvpBattle();
        return;
    }
    caughtFrom_.reset();           // a modal cut across CAUGHT!: queue behind it again
    if (screenRow(nav_).caught == Caught::Interrupts) catchHolder();
}

void Game::catchHolder() {
    caughtFrom_.reset(new CaughtFrom{face_, nav_, cursor_, fight_});
    face_ = Face::Hacker;
    cursor_ = 0;
    while (enteredHackerId() != HackerSlotId::Link) ++cursor_;
    nav_ = Nav::Submenu;
    link_.enter();
    pvp_->enter(PvpPhase::Caught, nowMs_);
    lastInputMs_ = nowMs_;
    char line[28];
    std::snprintf(line, sizeof(line), "CAUGHT BY %s", pvp_->peerTag);
    log_.push(LogEventType::ItemUsed, line);
    playSound(Sound::Caught);
    dirty_ = true;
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
        openFlag(p.flagBssid, false);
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
