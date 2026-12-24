// inventory.h: the player's consumable stacks, keyed by item id.
//
// Runtime state (quantities), distinct from the static ItemDef content. The
// ITEMS submenu reads this against the ContentRegistry to build its grouped
// list; feeding/buffs/Lockout resolution decrement through it. Ids are the
// stable content ids (string literals owned by the content source), so this
// holds borrowed `const char*` pointers and never copies the id text.
#pragma once

#include <cstdint>
#include <vector>

namespace mal {

class Inventory {
public:
    struct Stack {
        const char* id;  // stable content id (borrowed)
        int qty;
    };

    int count(const char* id) const;
    bool has(const char* id) const { return count(id) > 0; }

    void add(const char* id, int n = 1);
    // Take exactly `n`, or nothing: false when fewer are held. The last one takes its stack
    // with it, so an id from stacks() is always one that is held.
    bool remove(const char* id, int n = 1);

    const std::vector<Stack>& stacks() const { return stacks_; }

    // Changes on every add or remove, and no two bags built separately share one, so a
    // view built from a bag can tell it is stale by comparing stamps. A copy keeps its
    // source's stamp, which is right: it holds the same stacks.
    uint32_t stamp() const { return stamp_; }

    // Starting inventory (matches the sample shelf).
    static Inventory starting();

private:
    static uint32_t freshStamp();
    Stack* find(const char* id);
    const Stack* find(const char* id) const;
    std::vector<Stack> stacks_;
    uint32_t stamp_ = freshStamp();
};

} // namespace mal
