// maint_run.h: one MAINT process, a run (CONTRIBUTING, "Where state lives"), from B on the page
// until its outcome is dismissed. QUICK and TOOL fill the bar and resolve their roll or guarantee;
// PLAYED goes to the process's minigame and settles from its score. Never saved: a power cycle
// forfeits the entry.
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
