// content_evolution.cpp: the egg lines (EggLineDef). A row with an achievement is hidden until that
// is earned (Operator::eggLines), and a fresh save is offered exactly ONE, so the choice is
// skipped.
#include "core/content/content_achievements.h"
#include "core/content/content_tables.h"

namespace mal {

const EggLineDef kEggLines[] = {
    {"ransomware", "Ransomware", "cryptoshell", HatchGame::Decrypt},
    // Diving. Laid into a clutch of decoys, so its hatch is played once, as it is laid.
    {"phishing", "Phishing", "phrogspawn", HatchGame::Clutch, ach::kDeepWebDepth8},
    // Replicating: two of a species held at once. A worm loose in a quarantine buffer, eating the
    // incubation clock a minute at a time.
    {"worm", "Worm", "vermicell", HatchGame::Isolation, ach::kSecondInstance},
    // The mirror: the pet facing its own species. The line about being indistinguishable is earned
    // at the one moment you cannot tell two creatures apart. Its hatch is the CHROMATOPHORE
    // (game_chroma.cpp), where the player becomes something in time and not finds it.
    {"metamorphic", "Metamorphic", "polystaria", HatchGame::Chroma, ach::kHashCollision},
};
const int kEggLinesCount = sizeof(kEggLines) / sizeof(kEggLines[0]);

}  // namespace mal
