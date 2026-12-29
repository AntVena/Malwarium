// mods_screen.h (MODS submenu): the LOADOUT hub, the equip-slot list, and the mod picker and
// detail. The hub's other two rows open screens that live elsewhere: MOVES in train_screen.h, and
// PRACTISE, the Sim-Battle tiers.
#pragma once

#include <vector>

#include "core/content/defs.h"

namespace mal {

class Framebuffer;
class ContentRegistry;
struct ModHoldings;
class MoveLoadout;

// LoadoutTab's non-Hub values, offset by one.
inline constexpr int kLoadoutHubRows = 3;

// Each row counts what is filled, and PRACTISE states its stakes.
struct LoadoutHubView {
    Stage stage = Stage::BootSector;
    int cursor = 0;                  // the focused row, in hub order
    int beat = 0;
};
void drawLoadoutHub(Framebuffer& fb, const ModHoldings& load, const MoveLoadout& moves,
                    const LoadoutHubView& v);

// Those that fit `slot` RIGHT NOW first, then the rest, each in registry order. A mod the pet has
// not levelled into stays listed: it is a reason to keep levelling. The picker's cursor indexes
// THIS list, so whoever draws it and whoever acts on it must pass the same arguments.
std::vector<const ModDef*> ownedModList(const ContentRegistry& reg, const ModHoldings& load,
                                        int petLevel, const char* petLine, int slot);

// `beat` scrolls the focused name when it is too long for its room.
void drawModsList(Framebuffer& fb, const ContentRegistry& reg,
                  const ModHoldings& load, int cursor, int beat);

// The held mods that are not equipped, the focused one's effect below, and a confirm when the slot
// is taken: equipping DISCARDS what was there, for good.
struct ModPickerView {
    int slot = 0;
    int pick = 0;                    // 0-based into the available mods
    // Above it a mod shows LOCKED, NEEDS LVL n.
    int petLevel = 0;
    // CreatureDef::line or null. A mod for another (ModDef::requiresLine) shows LOCKED, WRONG LINE.
    const char* petLine = nullptr;
    bool confirmActive = false;      // the Cancel/Confirm prompt is up
    int confirmChoice = 0;           // 0 CANCEL, 1 CONFIRM
    const char* pendingId = nullptr; // the mod being equipped
    int beat = 0;
};
void drawModPicker(Framebuffer& fb, const ContentRegistry& reg, const ModHoldings& load,
                   const ModPickerView& v);

// Prose lines the detail panel holds, whatever its readout costs. The content tests hold a mod's
// description to it.
int modDetailProseLines();

// One mod in full: the held count against its cap, the readout, the prose, whether it is ONE-SHOT,
// and EQUIP or why not. A mod holds one slot per pet, so one already in another is LOCKED.
struct ModDetailView {
    int slot = 0;
    int petLevel = 0;
    const char* petLine = nullptr;   // gates ModDef::requiresLine the same way
    // RigAccount::modStorageCap, so a full pool reads as full.
    int storageCap = 0;
    int beat = 0;
};
void drawModDetail(Framebuffer& fb, const ContentRegistry& reg, const ModHoldings& load,
                   const ModDef& mod, const ModDetailView& v);

} // namespace mal
