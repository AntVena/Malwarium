// peer_ledger.h: the operators this device has met, keyed by radio MAC (packPeerKey). File-backed
// as NetworkLedger is, and RAM-only with no card.
//
// The DEVICE's and not a pet's, so no hatch, death or rack swap clears it. record() refreshes the
// pet, crew and rank to the latest broadcast, while the key, the first-met marker and the tally
// accumulate.
//
// UNAUTHENTICATED: everything but `key` and `timesMet` is what a device in range claimed about
// itself (peer_link.h), printable but never verified.
#pragma once

#include <cstdint>
#include <cstdio>
#include <vector>

#include "core/net/peer_link.h"

namespace mal {

class PeerLedger {
public:
    struct Entry {
        uint64_t key = 0;                   // packed 48-bit radio MAC (packPeerKey)
        char tag[kPeerTagCap] = {0};        // their HackerTag
        char petName[kPeerPetCap] = {0};    // species displayName as of the last sighting
        char crewName[kPeerCrewCap] = {0};  // empty = they were not enlisted
        uint8_t stage = 0;                  // their pet's Stage, last sighting
        uint8_t rank = 0;                   // their Hacker Rank, last sighting
        CrewTeam team = CrewTeam::Blue;     // their crew's team, last sighting
        uint32_t timesMet = 0;              // distinct meetings (>=1)
    };

    // Bring the roster file into the in-RAM index, beside anyone this session has already
    // met (ledger_file.h), remembering `path` for later write-throughs. Returns false for a
    // missing/unset file, not an error; the mutators below work in-RAM regardless of whether this
    // ever succeeds.
    bool load(const char* path);

    bool lookup(uint64_t key, Entry* out) const;

    // Record a sighting. A new key is appended at timesMet 1, and a known one has its tally bumped
    // and the rest overwritten from `hello`: the roster shows who someone is NOW. True only for a
    // new operator.
    //
    // Callers rate-limit, since a beacon repeats for as long as two devices sit together. Game
    // holds the live set that makes a continuous encounter one meeting.
    bool record(uint64_t key, const PeerHello& hello);

    // Every known operator, in first-met order. The PEERS screen enumerates this,
    // sorting for display without disturbing the stored order.
    const std::vector<Entry>& entries() const { return entries_; }

    size_t size() const { return entries_.size(); }

private:
    void writeThrough() const;

    std::vector<Entry> entries_;
    char path_[64] = {0};
};

}  // namespace mal
