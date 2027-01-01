// content_tables.h: the embedded content tables, one content_*.cpp each. A new type is its own
// unit, an extern pair here (sizeof only works in the defining unit) and an accessor in
// embedded_content.cpp, which assembles them for the registry.
#pragma once

#include "core/content/defs.h"

namespace mal {

// Creatures are listed by family in creatures/creature_lines.h (kCreatureLines;
// creatures/CREATURE_CONTENT_STANDARD.md).
extern const EggLineDef      kEggLines[];      extern const int kEggLinesCount;
// Items are listed by family in items/item_families.h (kItemFamilies), and what the walk drops in
// items/pools.h (kLootPool). These are the ids code reaches for by name.
inline constexpr const char* kDefragToolId = "disk_scrubber";
inline constexpr const char* kBackupDriveId = "backup_drive";
extern const ModDef          kMods[];          extern const int kModsCount;
// How many ModDef::wire numbers the save has room for, a nibble of count each. A bound on the
// NUMBER and not on how many mods exist. Raise it in twos (a whole byte) with a save-version note:
// the array is length-prefixed, so a longer or shorter one loads.
inline constexpr int kModWireCap = 128;
extern const MoveDef         kOpeningTrap, kOpeningCopy;   // what a mod sets down at the bell
extern const MoveDef         kMoves[];         extern const int kMovesCount;
// Chained-move FOLLOW-UP steps (MoveDef::chainNextId), reached only by casting the move that names
// one. Out of kMoves so they are never equipped, granted, dropped or rolled into an arena kit.
extern const MoveDef         kChainSteps[];    extern const int kChainStepsCount;

}  // namespace mal
