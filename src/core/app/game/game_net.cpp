#include "core/app/game.h"

#include <cstdio>
#include <cstring>

#include "tunables.h"
#include "core/app/game_internal.h"
#include "core/ui/expl_screen.h"
#include "core/model/lcg.h"

namespace mal {

namespace {
// Weighted Sealed-Cache rarity picks for the real-radio discovery rewards
// (pcap-blowup fix follow-on). `roll` is 0..99 from the shared LCG,
// matching every other weighted roll. Local to this unit,
// only resolveNetworkDiscovery()/registerHandshake() below use them.
const char* rollNetworkDiscoveryCacheId(int roll) {
    return roll < kNetDiscoveryCacheCommonPct ? "sealed_cache_common"
                                               : "sealed_cache_uncommon";
}
}  // namespace

const char* rollHandshakeCaptureCacheId(int roll) {
    if (roll < kHandshakeCaptureCacheUncommonPct) return "sealed_cache_uncommon";
    if (roll < kHandshakeCaptureCacheUncommonPct + kHandshakeCaptureCacheRarePct)
        return "sealed_cache_rare";
    return "sealed_cache_epic";
}

// Wi-Fi network event ------------------------------------------

void Game::startWifiEvent() {
    // Real-network discovery resolves FIRST, and what it found is what ROUTES the rest of
    // this event. The two halves of this screen come from one roll. Separate rolls could
    // announce a new network, say the pet wanted one, and then have a friend stop by.
    // Three sentences about three different things. The sighting queue decides instead:
    // something to resolve makes this the discovery beat, and an empty queue is what puts
    // the area's GUARDIAN in front of the pet.
    WifiEvent ev;
    resolveNetworkDiscovery(ev);

    // A dry queue on the cadence beat: the guardian is standing there
    // (game_shiboleet.cpp). Every Nth dry event, never the first: arming a walk resets
    // the streak (game_explore.cpp's startExplore), so summoning on the first miss would
    // put a guardian at the head of every fresh walk and let re-arming farm them.
    // Counting to N first also means a walk has to actually BE somewhere dry for a while
    // before anything comes out to look at it, which is the fiction. The dry events
    // between fall through to the ordinary sub-outcome below, so the walk's event
    // density is the same either way.
    if (ev.discovery == NetDiscovery::None &&
        air_.networks().emptyStreak() % kNetDiscoveryEmptyGuardianStrikes == 0) {
        startShiboleet();
        return;
    }

    // broadcasting() is the only path into AuditPhase::Hot (registerHandshake →
    // noteHandshake), so a pcap is the sole thing that can wake a guardian.
    ev.rollOutcome(rollD100(), air_.capture().broadcasting());
    wifi_ = ev;
    show(Nav::Wifi);
}

const char* Game::walkSectorName() const {
    const EndlessZoneDef* z = endlessZone(walk_.sector);
    return z ? z->name : explSectorName(walk_.sector);
}

void Game::resolveWifiOutcome() {
    // Playing the outcome out is the event's end, whatever comes after it.
    const WifiOutcome outcome = wifi_ ? wifi_->outcome : WifiOutcome::SleepingGuardian;
    wifi_.reset();
    switch (outcome) {
        case WifiOutcome::SleepingGuardian:
        case WifiOutcome::OpenCache:
            // Sneak the cache / it's just sitting open: same reward pool as a
            // loot cache ("no new ones").
            grantLootReward(walk_.flavor, sizeof(walk_.flavor));
            returnToExplore();
            break;
        case WifiOutcome::AwakenedGuardian:
            // Straight into the shared wild-combat path ("reuse
            // startWildCombat/Nav::Combat"): no separate Fight/Flee/Sinkhole
            // intro; the guardian is already awake. Any rank-up celebration
            // waits for finishCombat to return here.
            startWildCombat(rollWild(), Combat::Opener::BySpeed);
            break;
        case WifiOutcome::FriendlyVisit:
            // v1 substitute for the doc-07 Met-Pets Roster (out of scope):
            // a generic ally buff rather than a named remembered pet.
            walk_.escortBattles = kAllyBuffBattles;
            std::snprintf(walk_.flavor, sizeof(walk_.flavor), "ALLY BUFF X%d",
                         kAllyBuffBattles);
            markSaveDirty();
            returnToExplore();
            break;
    }
}

// Hacker Rank -----------------------------------------

void Game::checkHackerRankUp() {
    const int newRank = hackerRankForNetworksSeen(player_.op.networksSeen);
    if (newRank <= player_.op.hackerRank) return;
    // A single scan can hear several new APs at once and cross more than one rank
    // (XP model): pay the flat Bits lump per rank gained. Reward-only: this
    // gates nothing, it's just a celebration. Deliberately NOT logged (
    // rank-up is one of the few beats the closed Hacker-Log vocabulary excludes).
    const int gained = newRank - player_.op.hackerRank;
    player_.op.hackerRank = newRank;
    player_.op.bits += kHackerRankUpBitsReward * gained;
    rankUp_.hold(player_.op.hackerRank, kHackerRankUpBitsReward * gained);
    markSaveDirty();
}

void Game::applyPendingRankUp() {
    rankUp_.take(walk_.flavor, sizeof(walk_.flavor));
}

// Audit-mode passive discovery scan ----------------------

void Game::setNetScanEnabled(bool on) {
    // Capture depends on the discovery scan, so turning scan OFF also seals/disarms
    // capture: the escalating Off<Scan<Capture ladder can never sit in a
    // scan-off/capture-on state (see AuditMode).
    const bool disarmCapture = !on && air_.capture().enabled();
    if (!settings_.setNetScan(on) && !disarmCapture) return;
    if (disarmCapture) air_.capture().setEnabled(false, nowMs_);
    markSaveDirty();   // an authorized-use choice: persist it (save v5/v6)
}

void Game::setAuditCaptureEnabled(bool on) {
    // Capture implies scan: arming capture also arms the scan it feeds off (needed
    // for the SSID names + the NETS breadth the capture rides on).
    const bool armScan = on && !settings_.netScan;
    if (air_.capture().enabled() == on && !armScan) return;
    if (armScan) settings_.setNetScan(true);
    air_.capture().setEnabled(on, nowMs_);
    markSaveDirty();   // authorized-use opt-in: persist the toggle (save v5/v6)
}

void Game::setAuditMode(AuditMode m) {
    // Order matters so the intermediate state is always valid: raise scan before
    // arming capture; drop capture-implied scan after capture is off. Both low-level
    // setters enforce the invariant, so any transition lands consistently.
    setNetScanEnabled(m != AuditMode::Off);
    setAuditCaptureEnabled(m == AuditMode::ScanCapture);
}

void Game::setApEnabled(bool on) {
    if (!settings_.setAp(on)) return;
    markSaveDirty();   // a persisted CFG opt-in: survives a reboot (save v20)
}

bool Game::registerNetwork(const uint8_t* bssid, const char* ssid) {
    const NetworkHeard heard = air_.hearNetwork(bssid, ssid, nowMs_);
    if (flag_ && flag_->bssid == packBssid(bssid)) flag_->seenThisSweep = true;
    // An egg can't explore, so a network coming into range is the only thing it hears that
    // speeds its hatch. Once per arrival, not once per sweep.
    if (heard.arrived) accelerateEggHatch(kBootHatchNetworkAccelMs);
    return heard.queued;
}

void Game::resolveNetworkDiscovery(WifiEvent& ev) {
    const NetworkFound found = air_.takeNextNetwork();
    const char* name = found.network.name;
    const auto say = [&ev](const char* line, const char* network) {
        std::snprintf(ev.discoveryLine, sizeof(ev.discoveryLine), line, network);
    };
    ev.discovery = found.kind;
    switch (found.kind) {
        // An empty area is not the pet's fault, so it costs nothing: a Happiness tax would
        // drain a long unattended walk. startWifiEvent reads the streak of these.
        case NetDiscovery::None: return;
        // Its home turf: no reward, which nudges the walk toward somewhere else.
        case NetDiscovery::HomeTurf: say("TIRED OF %s...", name); return;
        case NetDiscovery::New:
            // The only source of Hacker Rank XP and of the discovery cache.
            ++player_.op.networksSeen;
            checkHackerRankUp();
            takeFoundCache(rollNetworkDiscoveryCacheId(rollD100()));
            lcgAdvance(rng_);
            say((rng_ >> 16) % 2 == 0 ? "ADMIRING %s" : "ENVIES %s'S BANDWIDTH", name);
            cueEmote(Emote::Question);
            break;
        case NetDiscovery::Fond:
            addCombatXp(kNetDiscoveryFondXpAmount);
            say("FONDLY REMEMBERS %s", name);
            break;
    }
    player_.pet.model.setHappiness(player_.pet.model.happiness() + kNetDiscoveryFoundHappyBonus);
    markSaveDirty();
}

bool Game::registerHandshake(const uint8_t* bssid) {
    // A capture DID occur, so drive the policy SM hot/broadcast regardless of
    // whether it's a new network (noteHandshake self-guards on phase). Then dedup
    // the *credit* by BSSID: SHAKES counts distinct handshakes, so re-capturing a
    // known network (walking home past the same AP) never re-credits. At the ledger
    // cap the oldest BSSID rotates out (handshake_ledger.h), so a long walk keeps
    // crediting fresh captures instead of going dead.
    const bool opensFlag = air_.capture().armed() && !flag_;
    air_.capture().noteHandshake(nowMs_);
    const uint64_t key = packBssid(bssid);
    if (!air_.handshakes().insert(key)) return false;  // already credited this AP
    // The SHAKE waits for the flag to bank (game_flag.cpp). The ledger entry does not,
    // so a flag lost in a duel can never be captured again for credit.
    if (opensFlag) openFlag(key, FlagSource::Capture);
    else ++player_.op.cant.handshakesSeen;
    // A new captured handshake is rarer and harder to earn, so it pays a richer
    // Sealed Cache than the plain-discovery reward above (no Common tier).
    takeFoundCache(rollHandshakeCaptureCacheId(rollD100()));
    markSaveDirty();
    return true;
}

}  // namespace mal
