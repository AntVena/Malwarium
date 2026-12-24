#include "core/net/handshake_ledger.h"

#include <cstdio>
#include <cstring>

#include "core/net/ledger_file.h"

namespace mal {

namespace {

bool writeKey(FILE* f, uint64_t key) { return std::fwrite(&key, sizeof(key), 1, f) == 1; }
bool readKey(FILE* f, uint64_t& key) { return std::fread(&key, sizeof(key), 1, f) == 1; }

void mergeKey(std::vector<uint64_t>& all, uint64_t key) {
    for (uint64_t k : all)
        if (k == key) return;
    all.push_back(key);
}

}  // namespace

bool HandshakeLedger::load(const char* path) {
    if (!path || path[0] == '\0') { path_[0] = '\0'; return false; }
    std::strncpy(path_, path, sizeof(path_) - 1);
    path_[sizeof(path_) - 1] = '\0';

    const bool found = loadLedgerFile(path_, keys_, readKey, writeKey, mergeKey);
    keepNewest();
    return found;
}

bool HandshakeLedger::contains(uint64_t key) const {
    for (uint64_t k : keys_)
        if (k == key) return true;
    return false;
}

bool HandshakeLedger::insert(uint64_t key) {
    if (contains(key)) return false;
    if (static_cast<int>(keys_.size()) >= kHandshakeDedupCap)
        keys_.erase(keys_.begin());   // evict the oldest rather than refuse the new
    keys_.push_back(key);
    writeThrough();
    return true;
}

void HandshakeLedger::seed(const std::vector<uint64_t>& keys) {
    keys_ = keys;
    keepNewest();
}

void HandshakeLedger::keepNewest() {
    const int over = static_cast<int>(keys_.size()) - kHandshakeDedupCap;
    if (over > 0) keys_.erase(keys_.begin(), keys_.begin() + over);
}

void HandshakeLedger::clear() {
    keys_.clear();
    writeThrough();   // truncate the file so a reboot does not resurrect the set
}

void HandshakeLedger::writeThrough() const { writeLedgerFile(path_, keys_, writeKey); }

}  // namespace mal
