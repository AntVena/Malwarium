// creature_lines.h: the roster, one entry per creature FAMILY. The ONE place the families and their
// order are declared: adding one is its line.h and a line here
// (CREATURE_CONTENT_STANDARD.md).
//
// Order is presentation only, the 'Pedia's list. The registry and the save address creatures by id,
// so a family may go in anywhere.
#pragma once

#include "core/content/creatures/metamorphic/line.h"
#include "core/content/creatures/phishing/line.h"
#include "core/content/creatures/ransomware/line.h"
#include "core/content/creatures/trojan/line.h"
#include "core/content/creatures/worm/line.h"
#include "core/content/content_achievements.h"
#include "core/content/defs.h"

namespace mal {

inline constexpr CreatureLine kCreatureLines[] = {
    {"ransomware", kRansomwareCreatures, kRansomwareCreatureCount,
     linePassives(LinePassive::RansomNote), /*raisedAchievement=*/nullptr,
     /*wearsBorrowedColours=*/false, RestingTrick::Harvest, "Ransom Note",
     "Holds a hit 3 turns and locks one of the rival's trick moves. Then BOTH pets take the hit "
     "through their own DEF, and what yours turns away the rival pays too. Power thickens your "
     "braces, and unused ones harden."},
    {"phishing", kPhishingCreatures, kPhishingCreatureCount, linePassives(LinePassive::Lure),
     /*raisedAchievement=*/nullptr, /*wearsBorrowedColours=*/false, RestingTrick::Skim, "On the Hook",
     "A bubble that grows back. Each Phishing attack landed from behind it adds Trust, to 3, and "
     "every turn the rival takes it hands you Power times that. Power you win makes you take more."},
    // The only line a pet can ARRIVE on mid-raise (the cross-line divert), so it is the
    // only one with an achievement for reaching it.
    {"trojan", kTrojanCreatures, kTrojanCreatureCount,
     linePassives(LinePassive::Backdoor), ach::kTrojanUnleashed,
     /*wearsBorrowedColours=*/false, RestingTrick::Disguise, "Backdoor",
     "Each trap a hit springs is a mark, and so is a strip once their armor is gone. At 3, the "
     "rival's next attack hits itself instead."},
    {"worm", kWormCreatures, kWormCreatureCount, linePassives(LinePassive::Replication),
     /*raisedAchievement=*/nullptr, /*wearsBorrowedColours=*/false, RestingTrick::None,
     "Shared Resources",
     "A swarm still alive at your turn makes one more copy, of the kind you cast last. Each one on "
     "the rival slows it 8%."},
    // No passive FLAG: Polymorph gates on combat state the line's own rows populate (a
    // slot holding a wildcard row), rather than on an id. The turn engine never learns this line's name.
    //
    // It is the one family that WEARS BORROWED COLOURS, which is the same sentence its
    // wildcard slots are: declared here because a screen outside combat has no cast to
    // read it off (CreatureLine::wearsBorrowedColours).
    {"metamorphic", kMetamorphicCreatures, kMetamorphicCreatureCount,
     /*passives=*/0, /*raisedAchievement=*/nullptr, /*wearsBorrowedColours=*/true,
     RestingTrick::Shapeshift, "Polymorph",
     "Each new move in a fight makes it grow. One it already knows may come out as Chimera Splice: "
     "all it has learned, in one hit."},
};
inline constexpr int kCreatureLineCount =
    sizeof(kCreatureLines) / sizeof(kCreatureLines[0]);

// Every creature in the build, across all families. Derived, never authored: a
// family's rows are counted where they are defined.
inline constexpr int totalCreatureCount() {
    int n = 0;
    for (const CreatureLine& l : kCreatureLines) n += l.count;
    return n;
}
inline constexpr int kCreatureCount = totalCreatureCount();

// The family carrying `lineId` (CreatureDef::line), or nullptr if none does. This
// is what asking "how many creatures are on this line" costs now: a family lookup
// rather than a scan of the whole roster comparing strings.
inline const CreatureLine* creatureLine(const char* lineId) {
    if (!lineId) return nullptr;
    for (const CreatureLine& l : kCreatureLines)
        if (std::strcmp(l.id, lineId) == 0) return &l;
    return nullptr;
}

}  // namespace mal
