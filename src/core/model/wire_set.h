// wire_set.h: a persisted set of small numbers, one bit each: which achievements, chapters,
// tips or recipes this device has. A member is a WIRE number, which is appended to and never
// renumbered, so the content behind it can be regrouped and still load an old save.
#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

#include "core/is_index.h"

namespace mal {

template <int Cap>
class WireSet {
    static_assert(Cap > 0 && Cap % 8 == 0, "a save writes whole bytes");

public:
    // A number the set has no bit for is never a member and never becomes one.
    bool has(int wire) const {
        return isIndex(wire, Cap) && (bytes_[wire / 8] & (1u << (wire % 8))) != 0;
    }
    void add(int wire) {
        if (isIndex(wire, Cap)) bytes_[wire / 8] |= static_cast<uint8_t>(1u << (wire % 8));
    }
    void addAll(const WireSet& other) {
        for (size_t i = 0; i < kBytes; ++i) bytes_[i] |= other.bytes_[i];
    }
    int size() const {
        int n = 0;
        for (int wire = 0; wire < Cap; ++wire) n += has(wire);
        return n;
    }

    // The save's form: every byte, so a catalogue that grows into spare numbers needs no
    // change to it. Bytes a shorter save never wrote are empty, and a longer one's are dropped.
    std::vector<uint8_t> saved() const { return {bytes_, bytes_ + kBytes}; }
    void load(const std::vector<uint8_t>& from) {
        for (size_t i = 0; i < kBytes; ++i) bytes_[i] = i < from.size() ? from[i] : uint8_t{0};
    }

private:
    static constexpr size_t kBytes = Cap / 8;
    uint8_t bytes_[kBytes] = {};
};

}  // namespace mal
