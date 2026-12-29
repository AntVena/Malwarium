// handshake_ledger.h: the networks a handshake has been credited for, so a repeat capture pays
// nothing (Game::registerHandshake). File-backed as network_ledger.h is, and RAM-only with no card.
//
// At the cap the OLDEST key goes and the new one is still credited. The card holds
// kHandshakeDedupCap of them, and the save a smaller mirror (kHandshakeDedupSaveCap) for a device
// with no card.
#pragma once

#include <cstdint>
#include <vector>

namespace mal {

// RAM/SD working-set size. The save fallback below is deliberately smaller so the
// in-save vector stays light while the card holds the longer history.
constexpr int kHandshakeDedupCap = 1024;
// Most-recent keys mirrored into the save blob when no card backs the ledger (and
// as a floor when one does). Sized to the NVS save budget, not the SD file.
constexpr int kHandshakeDedupSaveCap = 256;

class HandshakeLedger {
public:
    // Bring the file into the in-RAM set, remembering `path` for later write-throughs.
    // What was seeded or captured without the card joins the card's own as its newest keys
    // (ledger_file.h), so an AP credited either way is never credited again. A missing or
    // unopenable file returns false.
    bool load(const char* path);

    bool contains(uint64_t key) const;

    // Insert `key` if absent, evicting the oldest key first when at kHandshakeDedupCap.
    // Returns true when newly inserted (the caller credits SHAKES), false when it was
    // already present. Writes through to the file when a path is set.
    bool insert(uint64_t key);

    // Prime the set from the save-blob fallback, before load() runs at boot. Clamps
    // to kHandshakeDedupCap and does not write through (no path is set yet).
    void seed(const std::vector<uint64_t>& keys);

    // Forget every key and truncate the backing file. A WIPE EVERYTHING reset replaces
    // the Operator record and its SHAKES count with it, so the dedup set resets too,
    // unlike the device-level NetworkLedger which a wipe leaves alone.
    void clear();

    const std::vector<uint64_t>& keys() const { return keys_; }   // oldest first
    size_t size() const { return keys_.size(); }

private:
    void keepNewest();   // down to kHandshakeDedupCap, the oldest going first
    void writeThrough() const;

    std::vector<uint64_t> keys_;   // FIFO: oldest at front, newest at back
    char path_[64] = {0};
};

}  // namespace mal
