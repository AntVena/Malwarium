// move_loadout.h: the pet's equipped combat moves (MOVES).
//
// Two things ModSlots does not have: an innate move OUTSIDE the slots, so a fresh pet is never
// without one, and slots that unlock as it evolves. A move sits in one slot at a time, so
// equipping it elsewhere MOVES it. Ids are borrowed from the content source, never copied.
#pragma once

#include <vector>

#include "core/content/defs.h"  // Stage
#include "core/model/id_slots.h"
#include "tunables.h"

namespace mal {

class ContentRegistry;

class MoveLoadout {
public:
    // The innate move. A pet OWNS it like any other, so anything reading ownership (the 'Pedia,
    // the move drops) counts it; what it never does is occupy a slot, since every empty slot
    // already falls back to it.
    const char* defaultMove() const { return defaultId_; }
    bool isInnate(const char* id) const;

    // Equipped move id in `slot` (0..kMaxMoveSlots-1), or nullptr if empty.
    const char* equipped(int slot) const { return slots_.at(slot); }
    // How many of the first `slots` slots hold a move.
    int equippedCount(int slots) const { return slots_.count(slots); }
    // The slot holding `id`, or -1 if it isn't equipped.
    int slotOf(const char* id) const { return slots_.find(id); }

    bool owns(const char* id) const;
    const std::vector<const char*>& owned() const { return owned_; }

    // Add `id` to the owned set if not already owned (save restore / future earn
    // source). `id` is a stable content-id pointer (borrowed, never copied).
    void grant(const char* id);

    // Equip `id` into `slot`, moving it out of any other. Inert for a move the pet does not own,
    // and for the innate one.
    void equip(int slot, const char* id);
    void unequip(int slot) { slots_.put(slot, nullptr); }

    // How many slots a pet at `stage` has unlocked.
    static int slotsForStage(Stage stage);
    // The Stage at which `slot` first becomes available (the "unlocks at" label).
    static Stage stageUnlockingSlot(int slot);

    // What a pet of `line` hatches with: the innate and every move of its own line, the first
    // Attack of them equipped. Moves of a later stage are owned but locked. The generic pool is in
    // no starter kit: it is earned only by beating something that knows it.
    static MoveLoadout startingForLine(const ContentRegistry& registry, const char* line);

private:
    const char* defaultId_ = "quick_jab";
    std::vector<const char*> owned_;
    IdSlots<kMaxMoveSlots> slots_;
};

} // namespace mal
