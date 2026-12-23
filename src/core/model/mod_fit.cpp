#include "core/model/mod_fit.h"

#include <cstring>

#include "core/content/defs.h"
#include "core/model/loadout.h"

namespace mal {

ModFit modFit(const ModDef& mod, int petLevel, const char* petLine, const ModSlots& slots,
              int slot) {
    ModFit fit;
    const int worn = slots.slotOf(mod.id);
    if (worn >= 0 && worn == slot) return fit;
    fit.otherSlot = worn;
    fit.underLevel = modEquipLevel(mod) > petLevel;
    fit.wrongLine = mod.requiresLine &&
                    (!petLine || std::strcmp(mod.requiresLine, petLine) != 0);
    return fit;
}

}  // namespace mal
