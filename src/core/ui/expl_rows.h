// expl_rows.h: the EXPL ladder as rows, before anything is drawn: which row stands for which
// area, sub-area or endless zone, what state it is in, whether the cursor stops on it, and what
// each place is called. Area gating is LINEAR complete-to-advance: area N opens once area N-1's
// gauntlet is cleared, and area 0 is always open. Within an open area every sub-area is
// reachable: one is armed, a win streak brings out its boss, and all five down opens the area's
// own gauntlet. Hacker Rank gates nothing. core/ui/expl_screen.h draws it.
#pragma once

#include "core/content/areas/area_defs.h"
#include "core/is_index.h"
#include "core/ui/ui_state.h"   // ExplCat: the activity the list is showing

namespace mal {

// Aliases of the canonical area-ladder constants (area_defs.h): kAreaCount there
// is derived from the area-folder list itself, so this is the only place the
// ladder's size is named; adding an area (see that header) grows both without a
// second count to keep in sync. kExplSubAreas is the per-area sub-area count (5,
// the named stretches now the unit of progress rather than flavour).
constexpr int kExplSectors = kAreaCount;
constexpr int kExplSubAreas = kSubAreasPerArea;

// Nested EXPL list --------------------------------------------
// The list is a fixed sequence of rows: for each area, one AREA header row followed
// by its kExplSubAreas numbered SUB-AREA rows. Row `row` decodes to an (area, sub)
// pair via the helpers below (sub == -1 → the area header / area-boss row). The
// count is `explRowCount()`. State/selectability is derived from three durable flag
// blocks the caller owns:
//   areaCleared:      [kExplSectors]                    (area's 5-stage gauntlet beaten)
//   subCleared:       [kExplSectors * kExplSubAreas]    (sub-area's boss beaten)
//   subBossUnlocked:  [kExplSectors * kExplSubAreas]    (10-win streak unlocked its boss)
// Any block may be null (treated as all-false). Row-major index = area*kExplSubAreas+sub.
constexpr int kExplRowsPerArea = 1 + kExplSubAreas;      // header + 5 sub rows
// The endless zones LEAD the ladder (kEndlessZones, in order), one row each with no
// sub-areas; a locked one shows as an inert "??????" teaser, so the player knows it is
// coming. The row space is an address and not what the player sees: the screen is the
// ACTIVITY PICKER over it (ExplCat, below), which reaches these rows through ENDLESS and
// the ladder through STORY.
constexpr int kExplLeadRows = kEndlessZoneCount;
inline int explRowCount() { return kExplLeadRows + kExplSectors * kExplRowsPerArea; }
// The endless zone a row stands for, as an index into kEndlessZones, or -1.
inline int explRowZone(int row) { return isIndex(row, kExplLeadRows) ? row : -1; }
// Area/sub decode is offset by the leading row. Only meaningful for a LADDER row
// (callers gate on explRowZone first); a zone row returns a harmless sentinel.
inline int explRowArea(int row) { return (row - kExplLeadRows) / kExplRowsPerArea; }
// -1 for a header row, else the sub-area index (0..kExplSubAreas-1).
inline int explRowSub(int row) {
    return ((row - kExplLeadRows) % kExplRowsPerArea) - 1;
}

// The rendered/navigable state of a row. The WORD carries the meaning
// (dual-coded, grayscale-safe); colour is only emphasis. Selectable states are the
// ones A-cycle lands on and B acts upon (explRowSelectable).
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
// How many of an area's sub-areas are cleared. A null block is none.
int explClearedSubs(const bool* subCleared, int area);
ExplRowState explRowState(int row, const ExplProgress& at);
// A-cycle lands / B acts only on selectable rows (skips headers-that-aren't-boss and
// locked rows). Pure function of the state.
bool explRowSelectable(ExplRowState s);

// THE LEVEL IS THE LIST: which rows are drawn inside category `cat` at nav level
// `navArea` (-1 = the category's own top). ENDLESS is its zone rows; STORY is one
// row per AREA at its top and that area's own block (the area-boss row + its
// sub-areas) inside one. So the drawn list is never longer than kExplSectors or
// 1+kExplSubAreas rows, whatever explRowCount() grows to.
//
// `explRowLandable` (Game) is the further "does the cursor stop here" filter on top of
// this: every landable row is in-level, but not the reverse (a locked area is shown as
// "??????" and skipped by the cursor).
inline bool explRowInLevel(int row, ExplCat cat, int navArea) {
    if (cat == ExplCat::Endless) return explRowZone(row) >= 0;
    if (cat != ExplCat::Story || explRowZone(row) >= 0) return false;
    if (navArea < 0) return explRowSub(row) < 0;      // area headers only
    return explRowArea(row) == navArea;               // that area's header + subs
}

// Sector accessors ("difficulty-scaled by sector tier"): sector identity
// is data owned by this file; Game reads it through these rather than duplicating
// the roster.
// `explSubAreaName` returns sector `sector`'s sub-area `idx` (0..kExplSubAreas-1).
int explSectorTier(int idx);
const char* explSectorName(int idx);
// The area's SHORT name for the walk badge (AreaDef::badge): the display name whole when
// a row names none, which the badge-fit gate then measures like any other.
const char* explSectorBadge(int idx);
const char* explSubAreaName(int sector, int idx);

// Zone-completion Title: clearing sector `idx`'s boss/gauntlet grants
// this equippable, player-level Title (Citrus Circuit → "CERTIFIED DOWNLOADER",
// The Pirate Bayou → "LEECH LORD"). One Title per sector: the unlock/equip state
// lives in Game (persisted); the name string is sector-owned data. Out-of-range
// returns "".
const char* sectorTitle(int idx);

} // namespace mal
