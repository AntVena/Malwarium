// expl_screen.h: the EXPL submenu's rows (core/ui/expl_rows.h) drawn one level at a time: the
// story's areas, one area's gauntlet and sub-areas, or the endless zones. core/ui/expl_picker.h
// is the level above them.
#pragma once

#include "core/ui/expl_rows.h"

namespace mal {

class ContentRegistry;
class Framebuffer;

// The word in a row's right-anchored state tag. It carries the meaning, because colour
// on this screen is only emphasis. `movesToLearn` is that row's "?n" count (see
// ExplListView), which is the whole of what separates BEAT from DONE on a beaten row.
// Public so a gate can assert what a row SAYS rather than read it out of pixels.
const char* explRowTagWord(ExplRowState s, int movesToLearn);

// The widest the "?n" move-to-learn lead ever draws, as the string a row budget is
// measured against. Two digits is the ceiling, because a zone's pool is the kits of a
// handful of enemies. The gate that budgets every EXPL name against this asserts no
// shipped zone outgrows it (test_expl_names_stay_scrollable). Public because the budget
// has two readers and they must not each guess.
constexpr const char* kExplLearnLeadMax = "?99";

// Everything drawExplList renders. A view struct rather than a parameter list because
// the screen reads a dozen unrelated facts and a positional call of that length is
// unreadable at both ends.
struct ExplListView {
    int cursor = 0;                  // focused row, 0..explRowCount()-1
    // The durable flag blocks: see the contract in expl_rows.h. Any may be null (all-false).
    ExplProgress progress;
    ExplCat cat = ExplCat::Story;    // which activity is open: STORY or ENDLESS
    int navArea = -1;                // the nav level: see explRowInLevel
    // The armed sub-area's win streak and the count that unlocks its boss, so the
    // frontier row answers "how close am I" where the choice is made, instead of only
    // on the habitat badge (drawExploreBadge).
    int streakWins = 0;
    int winsToBoss = 0;
    int bestDepth[kEndlessZoneCount] = {};   // each endless row's own progress (0 = none)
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

// The open category's rows, one LEVEL at a time (explRowInLevel). Areas carry their own sector
// glyph (ICON_SECTOR_<AREA_ID>, resolved through `reg`: a missing one draws as an empty frame
// so the row keeps its layout).
void drawExplList(Framebuffer& fb, const ContentRegistry& reg, const ExplListView& v);

} // namespace mal
