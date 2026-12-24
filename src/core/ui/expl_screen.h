// expl_screen.h: the EXPL submenu. The list is the NESTED area/sub-area ladder: a linear
// ladder of AREAS (Citrus Circuit → The Pirate Bayou), each holding 5 numbered
// SUB-AREAS. Area gating is LINEAR complete-to-advance: area N
// unlocks once area N-1's 5-stage gauntlet is cleared (`sectorCleared[]`); area 0 is
// always open. Within an open area every sub-area is reachable: you arm one (→
// explore-mode on the idle habitat) and clear it via a 10-win streak → its
// boss; clearing all 5 unlocks the AREA boss. Hacker Rank gates nothing (reward-only,
// ). Selecting a row hands off to explore-mode or the shared combat core.
#pragma once

#include "core/content/areas/area_defs.h"
#include "core/render/canvas.h"   // kActiveW: the category row's own text budget
#include "core/ui/layout.h"     // kMargin / kRowIcon: ...and its two insets
#include "core/ui/ui_state.h"   // ExplCat: the activity the list is showing

namespace mal {

class ContentRegistry;
class Framebuffer;
struct SpriteData;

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
inline int explRowZone(int row) { return row >= 0 && row < kExplLeadRows ? row : -1; }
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
    AreaProgress,   // area open, boss not yet reachable → "n/5" cleared-sub count
    AreaBossReady,  // all 5 sub-areas cleared, area not → "> AREA BOSS" (selectable)
    AreaCleared,    // area's gauntlet beaten → BEAT, or DONE once the area has nothing
                    // left to teach this pet (the tag is settled with the "?n" count:
                    // see ExplListView's move-to-learn blocks)
    SubLocked,      // its AREA is locked → "??????" + LOCKED (open areas' subs never lock)
    SubOpen,        // armable, not yet won → OPEN (selectable → arm explore)
    SubExploring,   // the armed/running sub, boss not yet unlocked → EXPLORING (selectable)
    SubBossReady,   // 10-win streak unlocked its boss → "> FIGHT BOSS" (selectable;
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
ExplRowState explRowState(int row, const ExplProgress& at);
// A-cycle lands / B acts only on selectable rows (skips headers-that-aren't-boss and
// locked rows). Pure function of the state.
bool explRowSelectable(ExplRowState s);

// The word in a row's right-anchored state tag. It carries the meaning, because colour
// on this screen is only emphasis. `movesToLearn` is that row's "?n" count (see
// ExplListView), which is the whole of what separates BEAT from DONE on a beaten row.
// Public so a gate can assert what a row SAYS rather than read it out of pixels.
const char* explRowTagWord(ExplRowState s, int movesToLearn);

// The width a category row's own two dim lines are held to: the gap from the glyph
// column to the right margin. Public because the blurb below is AUTHORED copy and a
// native gate measures it against this: a line that overruns travels (drawTextMarquee)
// rather than being cut, which costs the reader a still line for nothing.
constexpr int kExplCatTextW = kActiveW - kMargin - (kMargin + kRowIcon + 2);

// What each category is CALLED and what it is FOR, in the two lines its row draws. The
// id itself is ui_state.h's (Game holds it as a member); these are the words this
// screen puts on it. Public so a gate can assert what the picker says rather than read
// it out of pixels.
const char* explCatName(ExplCat c);
const char* explCatBlurb(ExplCat c);

// THE LEVEL IS THE LIST: which rows are drawn inside category `cat` at nav level
// `navArea` (-1 = the category's own top). ENDLESS is its two zone rows; STORY is one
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

// The widest the "?n" move-to-learn lead ever draws, as the string a row budget is
// measured against. Two digits is the ceiling, because a zone's pool is the kits of a
// handful of enemies. The gate that budgets every EXPL name against this asserts no
// shipped zone outgrows it (test_expl_names_stay_scrollable). Public because the budget
// has two readers and they must not each guess.
constexpr const char* kExplLearnLeadMax = "?99";

// Everything drawExplList renders. A view struct rather than a parameter list because
// the screen reads a dozen unrelated facts and a positional call of that length is
// unreadable at both ends (same reason as ShopRowView, below).
struct ExplListView {
    int cursor = 0;                  // focused row, 0..explRowCount()-1
    // The durable flag blocks: see the contract above. Any may be null (all-false).
    ExplProgress progress;
    ExplCat cat = ExplCat::None;     // which activity is open: None draws the picker
    int navArea = -1;                // the nav level: see explRowInLevel above
    // How many STORY chapters the walk has written so far. The CHAPTERS row's own
    // readout, and what locks it: an archive with nothing in it is not a place to go.
    int storyChapters = 0;
    // The armed sub-area's win streak and the count that unlocks its boss, so the
    // frontier row answers "how close am I" where the choice is made, instead of only
    // on the habitat badge (drawExploreBadge).
    int streakWins = 0;
    int winsToBoss = 0;
    int bestDepth[kEndlessZoneCount] = {};   // each endless row's own progress (0 = none)
    // The ARENA category's own readout: whether a bracket is part-fought, how many entrants
    // are still standing in it and which round it is on.
    bool tourneyRunning = false;
    int tourneyAlive = 0;
    int tourneyRound = 0;
    // HOW MANY MOVES ARE LEFT HERE, per row: the count of moves the current pet could
    // still learn in each zone (Game::areaMovesToLearn and friends). Drawn as a "?n"
    // lead just left of the state tag: n things in this place the pet does not know yet.
    // A question mark marks it, because locked rows already draw as "??????" and the
    // glyph means "not seen yet" across the list. A plus would read as a modifier, which
    // is what it is on every other number the device draws.
    //
    // It is the one thing a ladder of CLEARED rows could not say. A cleared area is
    // still the only place some of its moves are findable, so without this a player
    // re-farming for a kit has no way to tell the zone that still owes them something
    // from the one they have learned out.
    //
    // These also settle the STATE TAG on a beaten row: a zone with a count left reads
    // BEAT and one with none reads DONE, so the screen never claims a place is finished
    // while it is still holding something (ExplRowState::AreaCleared/SubCleared).
    //
    // Blocks are row-major and may be null (nothing marked, the honest default for a
    // caller that has no pet to ask about). A locked row is never marked, so the count
    // cannot spoil a zone the player cannot reach yet.
    const int* areaMovesToLearn = nullptr;      // [kExplSectors]:   the top-level zone row
    const int* gauntletMovesToLearn = nullptr;  // [kExplSectors]:   the AREA GAUNTLET row
    const int* subMovesToLearn = nullptr;       // [kExplSectors * kExplSubAreas]
    int endlessMovesToLearn[kEndlessZoneCount] = {};   // ...and each endless row's own
    // `beat` drives one thing: a focused ZONE title (an area, the area-boss row, the
    // DeepWeb row) pulses, so a heading-shaped row still reads as the armed selection.
    int beat = 0;
};

// EXPL's list, at whichever of its three levels `v` describes: the ACTIVITY PICKER
// when v.cat is None, else the open category's rows one LEVEL at a time
// (explRowInLevel). Areas carry their own sector glyph (ICON_SECTOR_<AREA_ID>,
// resolved through `reg`: a missing one draws as an empty frame so the row keeps its
// layout).
void drawExplList(Framebuffer& fb, const ContentRegistry& reg, const ExplListView& v);

// Is category `c` reachable at all? LOCKED categories still draw (as a "??????" row,
// the same promise a locked zone makes) but the cursor skips them. STORY is never
// locked (area 0 is always open), and CHAPTERS opens the moment the walk has written
// its first chapter. Derived from the same flag blocks a row state is, so the picker
// and the level behind it can never disagree about whether there is anything there.
bool explCatOpen(ExplCat c, const ExplListView& v);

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
