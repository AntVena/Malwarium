#include "core/ui/expl_rows.h"

namespace mal {

// explSectorTier/explSectorName/sectorTitle/explSubAreaName all return an EMPTY
// default ("" / tier 1) for an out-of-range index: no
// place is not area 0. So these bounds-check explicitly rather than relying on mal::area()'s
// clamp.
int explSectorTier(int idx) {
    return (idx >= 0 && idx < kExplSectors) ? areaTier(idx) : 1;
}
const char* explSectorName(int idx) {
    return (idx >= 0 && idx < kExplSectors) ? area(idx).name : "";
}
const char* explSectorBadge(int idx) {
    if (idx < 0 || idx >= kExplSectors) return "";
    const AreaDef& a = area(idx);
    return a.badge ? a.badge : a.name;   // no short name authored: the display name, whole
}
const char* sectorTitle(int idx) {
    return (idx >= 0 && idx < kExplSectors) ? area(idx).title : "";
}
const char* explSubAreaName(int sector, int idx) {
    if (sector < 0 || sector >= kExplSectors) return "";
    if (idx < 0 || idx >= kExplSubAreas) return "";
    return area(sector).subAreas[idx];
}

namespace {
// Row-major flag lookup into a [kExplSectors * kExplSubAreas] block (may be null).
bool subFlag(const bool* block, int area, int sub) {
    return block && area >= 0 && area < kExplSectors && sub >= 0 &&
           sub < kExplSubAreas && block[area * kExplSubAreas + sub];
}
} // namespace

int explClearedSubs(const bool* subCleared, int area) {
    int n = 0;
    for (int s = 0; s < kExplSubAreas; ++s) if (subFlag(subCleared, area, s)) ++n;
    return n;
}

ExplRowState explRowState(int row, const ExplProgress& at) {
    const auto [areaCleared, subCleared, subBossUnlocked, exploringSector, exploringSub] = at;
    if (const int zone = explRowZone(row); zone >= 0) {
        if (!ladderZoneOpen(*kEndlessZones[zone], areaCleared)) return ExplRowState::EndlessLocked;
        return exploringSector == kAreaCount + zone ? ExplRowState::EndlessRunning
                                                    : ExplRowState::EndlessOpen;
    }
    const int area = explRowArea(row);
    const int sub = explRowSub(row);
    const bool areaOpen = ladderAreaOpen(area, areaCleared);
    if (sub < 0) {                                        // AREA header row
        if (!areaOpen) return ExplRowState::AreaLocked;
        if (areaCleared && areaCleared[area]) return ExplRowState::AreaCleared;
        if (explClearedSubs(subCleared, area) >= kExplSubAreas)
            return ExplRowState::AreaBossReady;           // all 5 cleared → area boss
        return ExplRowState::AreaProgress;
    }
    // SUB-AREA row. A sub-area is LOCKED only when its AREA is locked; every sub-area
    // of an OPEN area is reachable (you explore them in any order, one at a time).
    if (!areaOpen) return ExplRowState::SubLocked;
    // A CLEARED sub-area stays re-farmable: its boss is done, so it never
    // shows > BOSS again (cleared wins over boss-unlocked), but the row is still
    // selectable to re-arm. While it's the armed sub it reads EXPLORING (so "which one
    // am I farming" shows); otherwise CLEARED.
    if (subFlag(subCleared, area, sub)) {
        if (area == exploringSector && sub == exploringSub)
            return ExplRowState::SubExploring;
        return ExplRowState::SubCleared;
    }
    // Boss-ready takes priority over exploring so the > BOSS action stays reachable even on the
    // armed sub-area (the idle badge separately shows both). So SubExploring only shows before
    // the streak unlocks the boss.
    if (subFlag(subBossUnlocked, area, sub)) return ExplRowState::SubBossReady;
    if (area == exploringSector && sub == exploringSub)
        return ExplRowState::SubExploring;
    return ExplRowState::SubOpen;
}

bool explRowSelectable(ExplRowState s) {
    switch (s) {
        case ExplRowState::AreaBossReady:                 // area-boss trigger
        case ExplRowState::AreaCleared:                   // re-run the gauntlet
        case ExplRowState::SubOpen:                       // arm explore
        case ExplRowState::SubExploring:                  // re-arm the running sub
        case ExplRowState::SubBossReady:                  // fight the sub-area boss
        case ExplRowState::SubCleared:                    // re-arm to FARM
        case ExplRowState::EndlessOpen:                   // arm the zone
        case ExplRowState::EndlessRunning:                // re-arm the running one
            return true;
        default:
            return false;                                 // headers / locked
    }
}

}  // namespace mal
