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
     /*wearsBorrowedColours=*/false, RestingTrick::Harvest},
    {"phishing", kPhishingCreatures, kPhishingCreatureCount, linePassives(LinePassive::Lure),
     /*raisedAchievement=*/nullptr, /*wearsBorrowedColours=*/false, RestingTrick::Skim},
    // The only line a pet can ARRIVE on mid-raise (the cross-line divert), so it is the
    // only one with an achievement for reaching it.
    {"trojan", kTrojanCreatures, kTrojanCreatureCount,
     linePassives(LinePassive::ExecOverride), ach::kTrojanUnleashed,
     /*wearsBorrowedColours=*/false, RestingTrick::Disguise},
    {"worm", kWormCreatures, kWormCreatureCount, linePassives(LinePassive::Replication)},
    // No passive FLAG: Polymorph gates on combat state the line's own rows populate (a
    // slot holding a wildcard row), the way Perfect Bite gates on a live bubble rather
    // than on an id. The turn engine never learns this line's name.
    //
    // It is the one family that WEARS BORROWED COLOURS, which is the same sentence its
    // wildcard slots are: declared here because a screen outside combat has no cast to
    // read it off (CreatureLine::wearsBorrowedColours).
    {"metamorphic", kMetamorphicCreatures, kMetamorphicCreatureCount,
     /*passives=*/0, /*raisedAchievement=*/nullptr, /*wearsBorrowedColours=*/true,
     RestingTrick::Shapeshift},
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
