// arcade_screen.h (GAMES): the cabinet list (L2), one cabinet's page (L3), and the payout. The MENU
// around a minigame only: every run hands off to the screen that owns the game, so there is no
// second copy of its drawing to drift.
#pragma once

#include "core/content/content_arcade.h"
#include "core/model/arcade_run.h"   // ArcadeTally

namespace mal {

class Framebuffer;
class ContentRegistry;

// L2 cabinet list.
struct ArcadeListView {
    // The roster indices actually OFFERED right now (ArcadeUnlock: a locked cabinet is
    // absent, never greyed), in the order they draw.
    const int* rows = nullptr;
    int n = 0;
    // Parallel to the full roster and indexed through `rows`.
    const ArcadeTally* tallies = nullptr;
    int cursor = 0;                  // a roster index, not a row position
    int hot = -1;                    // ...as is the HOT one
    int favourite = -1;              // ...and the pet's, once found
    int beat = 0;
};
void drawArcadeList(Framebuffer& fb, const ContentRegistry& reg, const ArcadeListView& v);

// L3 cabinet page: what the game asks, what the dial moves and what a run pays.
// The tally's `best` is drawn only where a run HAS a score to keep, which is
// what makes the two endless cabinets legible as endless: their page shows a number to
// beat rather than a finish to reach.
struct ArcadeCabinetView {
    ArcadeDifficulty difficulty = ArcadeDifficulty::Medium;
    ArcadeTally tally;
    // What a win pays on top while this is the HOT cabinet, or null.
    const char* hotCache = nullptr;
    int happy = 0;                   // what a run gives this pet here
};
void drawArcadeCabinet(Framebuffer& fb, const ContentRegistry& reg, const ArcadeGameDef& def,
                       const ArcadeCabinetView& v);

// The payout screen a finished run lands on.
struct ArcadeResultView {
    bool won = false;
    // The run's own numbers, both 0 for a win-or-lose cabinet, which has nothing to show
    // but the verdict.
    int score = 0;
    int scoreMax = 0;
    int best = 0;                    // the cabinet's high score after this run
    bool newBest = false;            // this run is what set it
    int bits = 0;                    // what was actually banked
    int happy = 0;
    bool favourite = false;          // this run is on the pet's favourite cabinet
    const char* treat = nullptr;     // what a win found for its bowl, by name, or null
    // The HOT cabinet's cache by name, and the cabinet that is HOT now. Both null when the run did
    // not win one.
    const char* cache = nullptr;
    const char* nowHot = nullptr;
};
void drawArcadeResult(Framebuffer& fb, const ArcadeGameDef& def, const ArcadeResultView& v);

}  // namespace mal
