// id_slots.h: a fixed row of slots, each empty or holding one content id (borrowed from the
// content source, never copied). The pet's installed mods and equipped moves are both one.
#pragma once

#include <array>
#include <cstring>

#include "core/is_index.h"

namespace mal {

template <int N>
class IdSlots {
public:
    static bool has(int slot) { return isIndex(slot, N); }

    // The id in `slot`, or nullptr: empty, or no such slot.
    const char* at(int slot) const { return has(slot) ? ids_[slot] : nullptr; }

    // nullptr empties it. A slot that is not there is ignored: a save or a peer names them.
    void put(int slot, const char* id) {
        if (has(slot)) ids_[slot] = id;
    }

    // The slot holding `id`, or -1.
    int find(const char* id) const {
        for (int i = 0; i < N; ++i)
            if (id && ids_[i] && std::strcmp(ids_[i], id) == 0) return i;
        return -1;
    }

    // How many of the first `slots` hold something.
    int count(int slots = N) const {
        int n = 0;
        for (int i = 0; i < slots; ++i) n += at(i) ? 1 : 0;
        return n;
    }

private:
    std::array<const char*, N> ids_{};
};

}  // namespace mal
