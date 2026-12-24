// ledger_file.h: how a ledger keeps its list on the card. The network, handshake and peer
// ledgers each bring a record's own fields; the file's life is the same for all three.
//
// A write goes to `<path>.tmp` and takes the old file's place once it is whole, so a power
// cut leaves a readable list behind at every moment. FatFS refuses to rename onto a file
// that exists, so the old one is removed first. A cut between those two steps leaves the
// list in the .tmp alone, which is why a load reads both.
#pragma once

#include <cstdio>
#include <cstring>
#include <string>
#include <utility>
#include <vector>

namespace mal {

// Keep `path` in a ledger's own `dst`. False, and nowhere to write, when there is no path.
template <size_t kCap>
bool keepLedgerPath(char (&dst)[kCap], const char* path) {
    std::strncpy(dst, path ? path : "", kCap - 1);
    dst[kCap - 1] = '\0';
    return dst[0] != '\0';
}

inline std::string ledgerTmpPath(const char* path) { return std::string(path) + ".tmp"; }

// `writeOne(FILE*, const T&)` is false when the card would not take the record. An empty
// path is a device with no card, where the list lives in RAM.
template <typename T, typename WriteOne>
void writeLedgerFile(const char* path, const std::vector<T>& entries, WriteOne writeOne) {
    if (!path || path[0] == '\0') return;
    const std::string tmp = ledgerTmpPath(path);
    FILE* f = std::fopen(tmp.c_str(), "wb");
    if (!f) return;
    bool ok = true;
    for (const T& e : entries)
        if (!writeOne(f, e)) { ok = false; break; }
    // The last of the list reaches the card on the close, which can fail for want of room.
    if (std::fclose(f) != 0) ok = false;
    if (!ok) { std::remove(tmp.c_str()); return; }
    std::remove(path);
    std::rename(tmp.c_str(), path);
}

// Adds the records in the file at `path` to `out`, up to the first that is cut short.
template <typename T, typename ReadOne>
bool readLedgerRecords(const char* path, std::vector<T>& out, ReadOne readOne) {
    FILE* f = std::fopen(path, "rb");
    if (!f) return false;
    for (T e{}; readOne(f, e); e = T{}) out.push_back(e);
    std::fclose(f);
    return true;
}

// Brings what the card at `path` holds together with `entries`, what this session has met
// without it: a card can go in after boot. `merge(std::vector<T>&, const T&)` folds one
// record into a list that may already hold its key. The card's own come first, in its
// order. True when the card held a list.
template <typename T, typename ReadOne, typename WriteOne, typename Merge>
bool loadLedgerFile(const char* path, std::vector<T>& entries, ReadOne readOne,
                    WriteOne writeOne, Merge merge) {
    std::vector<T> all, rest;
    const bool main = readLedgerRecords(path, all, readOne);
    const bool tmp = readLedgerRecords(ledgerTmpPath(path).c_str(), rest, readOne);
    rest.insert(rest.end(), entries.begin(), entries.end());
    for (const T& e : rest) merge(all, e);
    entries = std::move(all);
    if (!rest.empty()) writeLedgerFile(path, entries, writeOne);
    return main || tmp;
}

}  // namespace mal
