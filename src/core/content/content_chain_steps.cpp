// content_chain_steps.cpp: the second halves of chained moves. One content table (see
// content_tables.h).
//
// A step is reached only by casting the move that names it (`chainsTo`, content_moves.cpp). Kept
// out of kMoves, it cannot be owned, equipped, taught or rolled, and nothing that walks the
// roster has to know chains exist.
//
// Price the two halves together, against a plain move cast twice. The first half is small and
// carries the riders; the damage is here.
#include "core/content/content_passives.h"
#include "core/content/content_tables.h"

namespace mal {

const MoveDef kChainSteps[] = {
    // --- A wild's or a stray's
    attackMove("trial_expired", "Trial Expired", 14, Stage::Script,
               "The free period is over."),
    attackMove("drag_under", "Drag Under", 14, Stage::Script,
               "Whatever it caught at the gate, it takes down with it."),
    attackMove("use_after_free", "Use After Free", 14, Stage::Script,
               "There was never anything on the line."),
    attackMove("no_exit", "No Exit", 14, Stage::Script,
               "Every turning led here."),
    attackMove("core_dump", "Core Dump", 14, Stage::Script,
               "All of it, on the sea floor."),
    attackMove("highest_bidder", "Highest Bidder", 14, Stage::Script,
               "Sold, and they came to collect."),
    attackMove("cornered", "Cornered", 14, Stage::Script,
               "The trail ends where you are standing."),
    attackMove("rug_pull", "Rug Pull", 14, Stage::Script,
               "It was never your floor."),

    // --- A boss's, and the fork every wild carries
    attackMove("process_flood", "Process-Flood", 20, Stage::Process,
               "Nothing left to fork with."),
    attackMove("scene_nuke", "Scene-Nuke", 24, Stage::Process,
               "NUKED: bad rip. The rot was already spreading."),

    // --- Metamorphic's own, reached through a move it has practised (Combat::pickCast)
    // The Power it starts from. What it carries is added as the fight teaches it.
    attackMove(kChimeraId, "Chimera Splice", 8, Stage::Process,
               "Everything it has learned, sewn into one body."),
};
const int kChainStepsCount = sizeof(kChainSteps) / sizeof(kChainSteps[0]);

}  // namespace mal
