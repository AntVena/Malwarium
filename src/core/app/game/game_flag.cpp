#include "core/app/game.h"

#include <cstdio>

#include "tunables.h"
#include "core/app/game_internal.h"
#include "core/model/lcg.h"
#include "core/net/flag_wire.h"

// game_flag.cpp: the handshake CTF (ORIENTATION, "Radio, sensing and pet-to-pet").
//
// A new capture opens a FLAG on its BSSID and goes Hot. While Hot the flag rides the
// HELLO beacon as a digest (flag_wire.h), and any operator in capture mode whose own scan
// matches the digest can challenge for it in a LINK duel (game_pvp.cpp). A winning
// challenger takes the flag and goes Hot on a fresh window; the loser is locked out of
// that network for kFlagLockoutMs. The SHAKE is paid when the flag BANKS:
//   - the window runs out uncontested: the SHAKE and a Sealed Cache (the hold bonus);
//   - the holder seals early, refuses a challenge, or loses sight of the network for
//     kFlagLostSightSweeps sweeps: the SHAKE alone.
// A flag duel in progress holds the bank until it settles, so a window that runs out
// mid-fight still goes to whoever wins it.

namespace mal {

void Game::openFlag(uint64_t bssid, bool inLedger) {
    if (flag_) bankFlag(false);
    lcgAdvance(rng_);
    flag_ = FlagRun::opened(bssid, rng_, inLedger);
    markSaveDirty();
    dirty_ = true;
}

void Game::bankFlag(bool bonus) {
    if (!flag_) return;
    ++op_.cant.handshakesSeen;
    if (!flag_->inLedger) handshakeLedger_.insert(flag_->bssid);
    log_.push(LogEventType::ItemGained, bonus ? "FLAG HELD" : "FLAG BANKED");
    if (bonus) {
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
    if (!flag_ || auditCapture_.broadcasting()) return;
    if (pvp_ && pvp_->staked() && !pvp_->challenger && pvpSessionLive()) return;
    bankFlag(auditCapture_.lastSealWasExpiry() && !flag_->contested);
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

void Game::settleFlagDuel() {
    const PvpSession& p = *pvp_;
    const uint32_t now = lifetimeUptimeMs();
    if (p.challenger) {
        if (p.won) {
            auditCapture_.takeHot(nowMs_);
            openFlag(p.flagBssid, false);
            log_.push(LogEventType::ItemGained, "TOOK THE FLAG");
        } else {
            op_.cant.lockFlag(p.flagBssid, now + kFlagLockoutMs, now);
        }
    } else if (!p.won && !p.drawn && flag_) {   // a draw keeps the flag where it was
        flag_.reset();
        auditCapture_.sealActive(nowMs_);
        op_.cant.lockFlag(p.flagBssid, now + kFlagLockoutMs, now);
        log_.push(LogEventType::ItemUsed, "LOST THE FLAG");
    }
    markSaveDirty();
}

}  // namespace mal
