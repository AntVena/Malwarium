// mod_fit.h: whether a mod can go in one of a pet's slots, and what stops it.
//
// The game installs by this answer and the MODS pages draw it, so a mod never sorts,
// dims or offers EQUIP by a different rule from the one that decides.
#pragma once

namespace mal {

struct ModDef;
class ModSlots;

// Every reason at once, because the detail page lights each gate row that fails.
struct ModFit {
    bool underLevel = false;   // the mod's equip level is above the pet's
    bool wrongLine = false;    // it wants a line the pet doesn't carry (ModDef::requiresLine)
    int otherSlot = -1;        // the pet already wears it here: a mod holds one slot per pet

    bool locked() const { return underLevel || wrongLine || otherSlot >= 0; }
};

// `mod` against `slot` on a pet of `petLevel` and `petLine` (null with none, which meets no
// line gate). The gates are on going IN: a mod already in `slot` fits it, even on a pet a
// Rollback has since taken below its level.
ModFit modFit(const ModDef& mod, int petLevel, const char* petLine, const ModSlots& slots,
              int slot);

}  // namespace mal
