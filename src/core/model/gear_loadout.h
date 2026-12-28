// gear_loadout.h: what an endless run arms as it starts, and how a pick becomes an item.
#pragma once

#include <cstdint>
#include <vector>

namespace mal {

struct ItemDef;

enum class GearPickKind : uint8_t { None, Best, Item };
struct GearPick {
    GearPickKind kind = GearPickKind::None;
    const ItemDef* item = nullptr;   // set only for Item
};

// The two things a run arms ahead of its first fight, one of each at most: a start depth (a bell,
// a spool) and a depth multiplier (a Deep-Learning device, a harness).
enum class GearSlot : uint8_t { Start, Device };

// One endless zone's loadout: how this player likes to run it, whichever pet goes.
struct GearLoadout {
    GearPick start;
    GearPick device;
    bool autoRestart = false;   // a lost run starts the next by itself
    GearPick& pick(GearSlot s) { return s == GearSlot::Start ? start : device; }
    const GearPick& pick(GearSlot s) const { return s == GearSlot::Start ? start : device; }
};

// What a bag offers one slot of one zone. Built fresh for each question, since a use or a find
// changes the answer.
class GearChoices {
public:
    struct For {
        int zone;
        GearSlot slot;
        int bestDepth;   // the pet's own record in `zone`, which some start gear goes to
    };
    // `usable` is what the bag would let the pet use now, in bag order.
    GearChoices(const std::vector<const ItemDef*>& usable, const For& f);

    // The deepest start or the strongest multiplier, or null with none held.
    const ItemDef* best() const;
    // What `p` would arm. An Item pick whose item has run out arms nothing.
    const ItemDef* resolve(const GearPick& p) const;
    // The pick after `p`: NONE, BEST, then each item. One that has run out goes back to NONE.
    GearPick after(const GearPick& p) const;

private:
    struct Choice {
        const ItemDef* item;
        int worth;   // a start depth or a multiplier, and never 0
    };
    std::vector<Choice> choices_;
};

}  // namespace mal
