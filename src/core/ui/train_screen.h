// train_screen.h: the MOVES and PRACTISE halves of the LOADOUT hub
// (mods_screen.h). MOVES is the slot list: the innate default move (read-only) +
// the evolution-gated equip slots + a Sim-Battle launch row; selecting a slot opens
// the move picker (mirrors MODS). PRACTISE is the same Sim-Battle, reached from the
// hub instead: a dummy-tier pick, then the combat activity at safe stakes.
#pragma once

#include <vector>

#include "core/content/defs.h"
#include "core/ui/ui_state.h"   // MoveListScope

namespace mal {

class Framebuffer;
class ContentRegistry;
class MoveLoadout;
struct SpriteData;

// A move's glyph: its own ICON_MOVE_<ID> when one is drawn, else its line's ICON_LINE_*,
// else its family's (moveFamily, move_defs.h). Null only for an id the registry does not know.
const SpriteData* moveIcon(const ContentRegistry& reg, const char* id);

// Owned moves of `requiredKind` in registry order (excludes the innate default:
// it isn't slottable). Every slot is type-locked to one
// MoveDef::Kind, so the picker/pool never even lists a wrong-kind move. `Fitting` also
// drops every move the pet can't equip into `slot` right now: not yet unlocked at
// `petStage`, wrong-line (defensive; owned() is already line-scoped), or already
// occupying a DIFFERENT slot on this pet. `AllOwned` (the picker's hold-B toggle) keeps
// them, so a move can still be moved between slots or previewed ahead of its unlock.
struct MoveListQuery {
    MoveDef::Kind requiredKind;
    Stage petStage;
    const char* petLine;
    int slot;
    MoveListScope scope;
};
std::vector<const MoveDef*> ownedMoveList(const ContentRegistry& reg,
                                          const MoveLoadout& load, const MoveListQuery& q);

// MOVES slot list. Its cursor rows are the unlocked slots (MoveLoadout::slotsForStage); the
// EQUIPPED divider and the locked slots are shown but skipped.
struct LoadoutView {
    Stage stage = Stage::BootSector; // gates which slots are unlocked
    int cursor = 0;                  // the selectable-row index: an unlocked slot
    // A kMaxMoveSlots array of each slot's stamped required kind (only entries below the
    // unlocked count are drawn): each unlocked slot row shows its ATK/DEF tag alongside
    // the slot number.
    const MoveDef::Kind* slotKinds = nullptr;
    int beat = 0;
};
void drawLoadout(Framebuffer& fb, const ContentRegistry& reg, const MoveLoadout& load,
                 const LoadoutView& v);

// The moves the pet can equip in `slot` right now (ownedMoveList), led by "Empty", with the focused
// one's spec panel (spec_sheet.h) and the overwrite confirm. `showAll` (hold B) adds the rest,
// dimmed and not selectable: one above `petStage` tagged EVO, one in another slot tagged SLOT n.
//
// It draws only the rows it has (to kMovePickerMaxRows), so a short roster leaves its room to the
// spec panel. B opens drawMoveDetail and never equips from here.
struct MovePickerView {
    int slot = 0;
    MoveDef::Kind requiredKind = MoveDef::Kind::Attack;   // the slot's stamped type-lock
    Stage petStage = Stage::BootSector;
    const char* petLine = nullptr;
    int pick = 0;                    // row 0 is the unequip row
    bool showAll = false;
    // The inline overwrite confirm, up only when replacing a DIFFERENT move.
    bool confirmActive = false;
    int confirmChoice = 0;           // 0 CANCEL, 1 CONFIRM
    const char* pendingId = nullptr; // the move the confirm would equip
    int beat = 0;
};
void drawMovePicker(Framebuffer& fb, const ContentRegistry& reg, const MoveLoadout& load,
                    const MovePickerView& v);

// L4 move detail: the whole screen for one move, drilled into with B from the picker
// (the same list -> detail -> act shape as ITEMS). The full readout plus prose that
// pages on A instead of being truncated, and the EQUIP action itself, so the picker
// never has to be both a chooser and a reader.
struct MoveDetailView {
    Stage petStage = Stage::BootSector;
    bool equippedHere = false;       // the move already in the slot: no EQUIP action
    const MoveDef* replaces = nullptr;   // the move EQUIP would take out of the slot
    int beat = 0;
};
void drawMoveDetail(Framebuffer& fb, const ContentRegistry& reg, const MoveDef& m,
                    const MoveDetailView& v);

// The lines of description the page has room for under `m`'s readout. It does not page, so
// every move's prose is held to this (test_effect_text_fits_its_screen_budget).
int moveDetailProseLines(const MoveDef& m);

// L3 Sim-Battle tier pick: cycle the dummy tier, Start launches combat.
void drawSimTier(Framebuffer& fb, int tier, int tierCount);

} // namespace mal
