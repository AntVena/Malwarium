// expl_rows.h: the EXPL ladder as rows, before anything is drawn (core/ui/expl_screen.h draws it).
// Area N opens once area N-1's gauntlet is beaten. Every sub-area of an open area is reachable: one
// is armed, a win streak brings out its boss, and all five down opens the area's own gauntlet.
// Hacker Rank gates nothing.
#pragma once

#include "core/content/areas/area_defs.h"
#include "core/is_index.h"
#include "core/ui/ui_state.h"   // ExplCat: the activity the list is showing

namespace mal {

constexpr int kExplSectors = kAreaCount;
constexpr int kExplSubAreas = kSubAreasPerArea;

// --- The rows ---
// Per area one header (its boss) then its sub-areas; explRowSub is -1 on the header. The flag
// blocks are the caller's, row-major (area*kExplSubAreas+sub), and a null one is all false.
constexpr int kExplRowsPerArea = 1 + kExplSubAreas;      // header + 5 sub rows
// The endless zones LEAD, in kEndlessZones order, a locked one a "??????" teaser. An address and
// not what the player sees: the screen picks an activity first (ExplCat).
constexpr int kExplLeadRows = kEndlessZoneCount;
inline int explRowCount() { return kExplLeadRows + kExplSectors * kExplRowsPerArea; }
// An index into kEndlessZones, or -1.
inline int explRowZone(int row) { return isIndex(row, kExplLeadRows) ? row : -1; }
// Meaningful for a LADDER row only: ask explRowZone first.
inline int explRowArea(int row) { return (row - kExplLeadRows) / kExplRowsPerArea; }
inline int explRowSub(int row) {
    return ((row - kExplLeadRows) % kExplRowsPerArea) - 1;
}

// What a row is, and so its tag. The WORD carries it and the colour only emphasises. The cursor
// stops on the selectable ones (explRowSelectable).
enum class ExplRowState {
    AreaLocked,     // area's predecessor not cleared → "??????" + LOCKED
    AreaProgress,   // area open, boss not yet reachable → no tag, the count says it
    AreaBossReady,  // all 5 sub-areas cleared, area not → "> BOSS" (selectable)
    AreaCleared,    // area's gauntlet beaten → BEAT, or DONE once the area has nothing
                    // left to teach this pet (the tag is settled with the "?n" count:
                    // see ExplListView's move-to-learn blocks)
    SubLocked,      // its AREA is locked → "??????" + LOCKED (open areas' subs never lock)
    SubOpen,        // armable, not yet won → OPEN (selectable → arm explore)
    SubExploring,   // the armed/running sub, boss not yet unlocked → EXPLORING (selectable)
    SubBossReady,   // 10-win streak unlocked its boss → "> BOSS" (selectable;
                    // takes priority over EXPLORING so the action stays reachable)
    SubCleared,     // its boss beaten → BEAT (DONE once learned out, as above), but
                    // still RE-FARMABLE: selectable to re-arm explore for full
                    // rewards, so a beaten rung stays a training ground for a
                    // fresh pet that has learned none of its moves.
    EndlessLocked,  // an endless zone the ladder has not opened → "??????" + LOCKED
    EndlessOpen,    // open → the zone's own `enter` word (selectable → arm it)
    EndlessRunning, // the walk is in it → its `running` word (selectable → re-arm)
};
struct ExplProgress {
    const bool* areaCleared = nullptr;
    const bool* subCleared = nullptr;
    const bool* subBossUnlocked = nullptr;
    int exploringSector = -1;        // the armed/running sub-area (or -1) → EXPLORING
    int exploringSub = -1;
};
int explClearedSubs(const bool* subCleared, int area);
ExplRowState explRowState(int row, const ExplProgress& at);
bool explRowSelectable(ExplRowState s);

// THE LEVEL IS THE LIST: which rows are drawn in category `cat` at `navArea` (-1 = its top).
// ENDLESS is its zones; STORY is the areas, and inside one that area's block. A drawn row can still
// be one the cursor skips (Game's explRowLandable), such as a locked area.
inline bool explRowInLevel(int row, ExplCat cat, int navArea) {
    if (cat == ExplCat::Endless) return explRowZone(row) >= 0;
    if (cat != ExplCat::Story || explRowZone(row) >= 0) return false;
    if (navArea < 0) return explRowSub(row) < 0;      // area headers only
    return explRowArea(row) == navArea;               // that area's header + subs
}

// A sector's name and place, off its AreaDef.
int explSectorTier(int idx);
const char* explSectorName(int idx);
// The short name an area or an endless zone goes by, on the walk and in the archive.
const char* zoneBadge(int sector);
const char* explSubAreaName(int sector, int idx);

// The equippable Title for beating an area's gauntlet, "" out of range. Game keeps which are
// unlocked.
const char* sectorTitle(int idx);

} // namespace mal
