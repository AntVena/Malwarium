// airwaves.h: everything the radio has told this device about what is around it, which is
// networks, captured handshakes and other operators.
//
// Each is held twice: what is in range now, in RAM, and everything ever met, in a ledger on
// the SD card. This keeps the two in step and answers from both. What a find is worth is
// Game's business, as is every opt-in to listen at all.
#pragma once

#include <cstdint>

#include "core/net/audit_capture.h"
#include "core/net/handshake_ledger.h"
#include "core/net/link_watch.h"
#include "core/net/network_ledger.h"
#include "core/net/network_sightings.h"
#include "core/net/peer_ledger.h"
#include "core/net/peer_sightings.h"

namespace mal {

// A network in range, and the ledger's evidence of how familiar it is.
struct CrewNetRow {
    uint64_t key = 0;
    const char* name = "";
    uint32_t count = 0;   // times a walk has resolved it; 0 = never yet
};

// An operator, live or remembered. A live one shows what they are raising now, from their
// last HELLO; a remembered one shows the roster's copy of the last meeting.
struct PeerRow {
    uint64_t key = 0;
    const char* tag = "";
    const char* petName = "";
    const char* crewName = "";
    uint8_t stage = 0;
    uint8_t rank = 0;
    CrewTeam team = CrewTeam::Blue;
    bool live = false;      // in range right now (vs. remembered from before)
    bool flag = false;      // live and advertising a held handshake flag
    uint32_t timesMet = 0;
};

// What a walk makes of the next network it was owed: nothing left to find, one it has never
// met, one it meets now and then, or one of the few it meets most.
enum class NetDiscovery : uint8_t { None, New, Fond, HomeTurf };

struct NetworkFound {
    NetDiscovery kind = NetDiscovery::None;
    NetworkSightings::Sighting network;
};

struct NetworkHeard {
    bool arrived = false;   // came into range, rather than being heard again
    bool queued = false;    // newly owed to a walk
};

enum class PeerHeard : uint8_t {
    NotAPeer,     // a frame that isn't a HELLO this build can read
    StillHere,
    MetAgain,     // back in range
    MetNew,
};

// A 6-byte BSSID as the 48-bit key every network is held under.
uint64_t packBssid(const uint8_t* bssid);

class Airwaves {
public:
    // --- Networks -----------------------------------------------------------------
    // One network heard by a sweep, repeats included. An empty `ssid` (a hidden network) is
    // labelled from its BSSID.
    NetworkHeard hearNetwork(const uint8_t* bssid, const char* ssid, uint32_t nowMs);
    // Take the oldest network a walk is owed and enter it in the ledger.
    NetworkFound takeNextNetwork();
    // The networks in range, most familiar first. Returns the count.
    int networkRows(CrewNetRow* rows, int max, uint32_t nowMs) const;
    // Put `count` past meetings of a network in the ledger, for a demo or a gate.
    void rememberNetwork(uint64_t key, const char* name, int count);
    NetworkSightings& networks() { return networks_; }
    const NetworkSightings& networks() const { return networks_; }

    // --- Handshakes ---------------------------------------------------------------
    AuditCapture& capture() { return capture_; }
    const AuditCapture& capture() const { return capture_; }
    // Which networks' handshakes have been credited. A capture checks it before opening a
    // file, so walking past a known network again costs the card nothing.
    HandshakeLedger& handshakes() { return handshakes_; }
    const HandshakeLedger& handshakes() const { return handshakes_; }
    bool handshakeHeld(const uint8_t* bssid) const {
        return handshakes_.contains(packBssid(bssid));
    }

    // --- Operators ----------------------------------------------------------------
    // One frame heard from `mac`. Only an arrival counts as a meeting, so a device parked
    // beside this one, beaconing every second, is one encounter. `*hello` is filled for
    // anything but NotAPeer.
    PeerHeard hearPeer(const uint8_t* mac, const uint8_t* payload, size_t len, uint32_t nowMs,
                       PeerHello* hello);
    // `key` is in range and has been met. Returns true the first time ever.
    bool meetPeer(uint64_t key, const PeerHello& hello, uint32_t nowMs);
    // Everyone known: live ones first, then the newest met, up to `max`. Returns the count.
    int peerRows(PeerRow* rows, int max, uint32_t nowMs) const;
    const PeerSightings& peers() const { return peers_; }
    const PeerLedger& roster() const { return roster_; }
    // When a RESPONSIVE device listens for a flag on its home network.
    LinkWatch& watch() { return watch_; }
    const LinkWatch& watch() const { return watch_; }

    // --- The card -----------------------------------------------------------------
    // Read the ledgers beside what is already in RAM, each time a card mounts. A missing
    // file starts that ledger empty, and with no card they last for the boot.
    struct LedgerFiles {
        const char* networks;
        const char* handshakes;
        const char* peers;
    };
    void loadLedgers(const LedgerFiles& files);

private:
    NetworkSightings networks_;
    NetworkLedger walked_;
    AuditCapture capture_;
    HandshakeLedger handshakes_;
    PeerSightings peers_;
    PeerLedger roster_;
    LinkWatch watch_;
};

}  // namespace mal
