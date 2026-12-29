#include "core/net/airwaves.h"

#include <algorithm>
#include <cstdio>
#include <cstring>

namespace mal {

namespace {

// Short enough that every line a discovery is told in fits WifiEvent::discoveryLine, even
// around a network with the longest name it could have.
constexpr size_t kDisplayNameCap = 18;

void nameNetwork(const uint8_t* bssid, const char* ssid, char (&out)[kDisplayNameCap]) {
    if (ssid && ssid[0] != '\0')
        std::snprintf(out, sizeof(out), "%s", ssid);
    else
        std::snprintf(out, sizeof(out), "NET-%02X%02X%02X", bssid[3], bssid[4], bssid[5]);
}

}  // namespace

uint64_t packBssid(const uint8_t* bssid) {
    uint64_t key = 0;
    for (int i = 0; i < 6; ++i) key = (key << 8) | bssid[i];
    return key;
}

// --- Networks ----------------------------------------------------------------

NetworkHeard Airwaves::hearNetwork(const uint8_t* bssid, const char* ssid, uint32_t nowMs) {
    const uint64_t key = packBssid(bssid);
    char name[kDisplayNameCap];
    nameNetwork(bssid, ssid, name);
    NetworkHeard heard;
    // In range whatever the queue is doing: a network the radio keeps hearing must keep
    // reading as in range when it is already owed, or when the queue is full.
    heard.arrived = networks_.noteInRange(key, name, nowMs);
    heard.queued = networks_.queue(key, name);
    return heard;
}

NetworkFound Airwaves::takeNextNetwork() {
    NetworkFound found;
    if (!networks_.popPending(&found.network)) return found;
    const uint64_t key = found.network.key;
    NetworkLedger::Entry known;
    if (!walked_.lookup(key, &known)) {
        walked_.recordNew(key, found.network.name);
        found.kind = NetDiscovery::New;
        return found;
    }
    // Before this visit is counted: whether it was one of the favourites until now is the
    // question, and a network at the boundary would answer it differently afterwards.
    found.kind = walked_.inTopN(key, kNetDiscoveryTopFavoritesCount) ? NetDiscovery::HomeTurf
                                                                    : NetDiscovery::Fond;
    walked_.recordSeenAgain(key, found.network.name);
    return found;
}

int Airwaves::networkRows(CrewNetRow* rows, int max, uint32_t nowMs) const {
    // Only what the radio hears now. A ledger row would offer a network that is not here,
    // and the queue of owed ones says nothing about range.
    const NetworkSightings::Sighting* near[kNetVisibleCap];
    const int n = networks_.inRange(near, std::min(max, kNetVisibleCap), nowMs);
    for (int i = 0; i < n; ++i) {
        NetworkLedger::Entry known;
        rows[i] = {near[i]->key, near[i]->name,
                   walked_.lookup(near[i]->key, &known) ? known.count : 0};
    }
    // The most walked is the best guess at which one is yours. Stable within a tie, so rows
    // do not shuffle under the cursor between repaints.
    std::stable_sort(rows, rows + n, [](const CrewNetRow& a, const CrewNetRow& b) {
        return a.count > b.count;
    });
    return n;
}

void Airwaves::rememberNetwork(uint64_t key, const char* name, int count) {
    walked_.recordNew(key, name);
    for (int i = 1; i < count; ++i) walked_.recordSeenAgain(key, name);
}

// --- Operators ---------------------------------------------------------------

PeerHeard Airwaves::hearPeer(const uint8_t* mac, const uint8_t* payload, size_t len,
                             uint32_t nowMs, PeerHello* hello) {
    // Anything in range can transmit, so a bad frame is noise and is dropped silently.
    if (!mac || !decodePeerHello(payload, len, hello)) return PeerHeard::NotAPeer;
    const uint64_t key = packPeerKey(mac);
    if (key == 0) return PeerHeard::NotAPeer;
    if (!peers_.note(key, *hello, nowMs)) return PeerHeard::StillHere;
    return roster_.record(key, *hello) ? PeerHeard::MetNew : PeerHeard::MetAgain;
}

bool Airwaves::meetPeer(uint64_t key, const PeerHello& hello, uint32_t nowMs) {
    peers_.note(key, hello, nowMs);
    return roster_.record(key, hello);
}

int Airwaves::peerRows(PeerRow* rows, int max, uint32_t nowMs) const {
    if (!rows || max <= 0) return 0;
    const PeerSightings::Sighting* live[kPeerVisibleCap];
    const int liveN = peers_.inRange(live, std::min(max, kPeerVisibleCap), nowMs);
    int n = 0;
    for (; n < liveN; ++n) {
        const PeerHello& h = live[n]->hello;
        PeerLedger::Entry known;
        const uint32_t met = roster_.lookup(live[n]->key, &known) ? known.timesMet : 1;
        rows[n] = {live[n]->key, h.tag, h.petName, h.crewName, h.stage, h.rank, h.team,
                   /*live=*/true, h.hasFlag(), met};
    }
    // Newest-met first, so a full list drops whoever was met longest ago.
    const std::vector<PeerLedger::Entry>& known = roster_.entries();
    for (auto it = known.rbegin(); it != known.rend() && n < max; ++it) {
        const PeerLedger::Entry& e = *it;
        // One row each: a live operator's roster entry is only an older copy of them.
        const bool shown = std::any_of(rows, rows + liveN,
                                       [&e](const PeerRow& r) { return r.key == e.key; });
        if (shown) continue;
        rows[n++] = {e.key, e.tag, e.petName, e.crewName, e.stage, e.rank, e.team,
                     /*live=*/false, /*flag=*/false, e.timesMet};
    }
    return n;
}

// --- The card ----------------------------------------------------------------

void Airwaves::loadLedgers(const LedgerFiles& files) {
    walked_.load(files.networks);
    handshakes_.load(files.handshakes);
    roster_.load(files.peers);
}

}  // namespace mal
