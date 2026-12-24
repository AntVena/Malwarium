// maint_run.h: one MAINT process, a run (CONTRIBUTING, "Where state lives"). From B on
// the MAINT action page until its outcome is dismissed. A QUICK or TOOL run fills the
// process bar and then resolves its roll (or its guarantee); a PLAYED run hands off to the
// process's minigame board and settles from what the board was worth. Runtime-only and
// never saved: a run interrupted by a power cycle forfeits its entry, board and all.
//
// Game holds it only while the board or the process screen is up. The action page's
// selection (which process, which method, the dial) is the page's, and a run copies what
// it needs when it starts.
#pragma once

#include "core/content/content_arcade.h"

namespace mal {

// The two MAINT processes.
enum class MaintKind { Defrag, Av };

struct MaintRun {
    MaintKind kind = MaintKind::Defrag;
    bool played = false;      // the PLAYED method: a board, not a roll or a purchase
    // The dial a played run's board paces and pays by (Game::runDifficulty).
    ArcadeDifficulty difficulty = ArcadeDifficulty::Easy;
    int beat = 0;             // heartbeats the process bar has run (kProcessBeats fills it)
    bool resolved = false;    // the outcome is showing
    bool success = false;     // cleaned, against a failed roll or a run that came up short
    int fragRemoved = 0;      // what the run took off the disk, which the outcome prints
    int bitsEarned = 0;       // ...and what a played one paid on top

    // A QUICK or TOOL run, which fills the process bar.
    static MaintRun onBar(MaintKind kind) {
        MaintRun r;
        r.kind = kind;
        return r;
    }
    // A PLAYED run, whose board paces and pays by `difficulty`.
    static MaintRun onBoard(MaintKind kind, ArcadeDifficulty difficulty) {
        MaintRun r;
        r.kind = kind;
        r.played = true;
        r.difficulty = difficulty;
        return r;
    }
    // A played run's board is on screen: it has not settled yet.
    bool boardLive() const { return played && !resolved; }
};

}  // namespace mal
