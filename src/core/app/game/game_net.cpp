#include "core/app/game.h"

#include <cstdio>
#include <cstring>

#include "tunables.h"
#include "core/app/game_internal.h"
#include "core/ui/expl_rows.h"
#include "core/model/lcg.h"

namespace mal {

namespace {
// `roll` is 0 to 99, here and below.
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

void Game::startWifiEvent() {
    // What was found decides the rest, so the screen never tells two stories at once.
    WifiEvent ev;
    resolveNetworkDiscovery(ev);

    // Nothing found, every so often, brings the area's guardian out. Arming a walk starts the
    // count over (armWalk), so re-arming cannot farm them.
    const EndlessZoneDef* z = walk_.zone();
    const int guardianEvery = z ? z->guardianEvery : kNetDiscoveryEmptyGuardianStrikes;
    if (ev.discovery == NetDiscovery::None &&
        air_.networks().emptyStreak() % guardianEvery == 0) {
        startShiboleet();
        return;
    }

    // Only a captured handshake can wake a sleeping one.
    ev.rollOutcome(rollD100(), air_.capture().broadcasting());
    wifi_ = ev;
    show(Nav::Wifi);
}

const char* Game::walkSectorName() const {
    const EndlessZoneDef* z = endlessZone(walk_.sector);
    return z ? z->name : explSectorName(walk_.sector);
}

void Game::resolveWifiOutcome() {
    const WifiOutcome outcome = wifi_ ? wifi_->outcome : WifiOutcome::SleepingGuardian;
    wifi_.reset();
    switch (outcome) {
        case WifiOutcome::SleepingGuardian:
        case WifiOutcome::OpenCache:
            grantLootReward();
            returnToExplore();
            break;
        case WifiOutcome::AwakenedGuardian:
            startWildCombat(rollWild());
            break;
        case WifiOutcome::FriendlyVisit:
            walk_.escortBattles = kAllyBuffBattles;
            walk_.say("ALLY BUFF X%d", kAllyBuffBattles);
            markSaveDirty();
            returnToExplore();
            break;
    }
}

void Game::checkHackerRankUp() {
    const int newRank = hackerRankForNetworksSeen(player_.op.networksSeen);
    if (newRank <= player_.op.hackerRank) return;
    // It pays and gates nothing, and is one of the few things the Hacker Log leaves out.
    player_.op.hackerRank = newRank;
    player_.op.bits += kHackerRankUpBitsReward;
    rankUp_.hold(player_.op.hackerRank, kHackerRankUpBitsReward);
}

void Game::applyPendingRankUp() {
    rankUp_.take(walk_.flavor, sizeof(walk_.flavor));
}

void Game::setAuditMode(AuditMode m) {
    // One dial over the two opt-ins, so capture is never on without the scan it feeds off.
    const bool capture = m == AuditMode::ScanCapture;
    const bool scanMoved = settings_.setNetScan(m != AuditMode::Off);
    if (!scanMoved && air_.capture().enabled() == capture) return;
    air_.capture().setEnabled(capture, nowMs_);
    markSaveDirty();
}

void Game::setApEnabled(bool on) {
    if (!settings_.setAp(on)) return;
    markSaveDirty();
}

bool Game::registerNetwork(const uint8_t* bssid, const char* ssid) {
    const NetworkHeard heard = air_.hearNetwork(bssid, ssid, nowMs_);
    linkPlay_.networkHeard(packBssid(bssid));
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
    // Every capture opens the hot window. The credit is once per network, by the ledger, whose
    // oldest entry rotates out (handshake_ledger.h).
    const bool opensFlag = air_.capture().armed() && !linkPlay_.flag();
    air_.capture().noteHandshake(nowMs_);
    const uint64_t key = packBssid(bssid);
    if (!air_.handshakes().insert(key)) return false;
    // The SHAKE waits for the flag to bank (LinkPlay). The ledger entry does not,
    // so a flag lost in a duel can never be captured again for credit.
    if (opensFlag) linkPlay_.openFlag(*this, key, FlagSource::Capture);
    else ++player_.op.cant.handshakesSeen;
    takeFoundCache(rollHandshakeCaptureCacheId(rollD100()));
    return true;
}

}  // namespace mal
