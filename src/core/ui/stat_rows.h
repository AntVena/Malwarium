// stat_rows.h: the row models of STAT's flowed pages (stat_pages.h). Apart from the pages
// because the ARENA's opponent sheet builds a loadout through them too.
#pragma once

#include <vector>

#include "core/content/defs.h"
#include "core/ui/prose_page.h"
#include "core/ui/stat_pages.h"   // BuffReadings

namespace mal {

class ContentRegistry;
class ModSlots;
class MoveLoadout;

// The LOADOUT page: a MOVES section, the innate move first, then a MODS one. Empty slots are left
// out, and no mods at all reads "- NONE -". It takes the loadouts and not the pet, so the arena
// shows an opponent's kit through the page the player reads their own on.
std::vector<ProseRow> buildLoadoutRows(const ContentRegistry& reg,
                                       const MoveLoadout& moveLoad,
                                       const ModSlots& modLoad,
                                       Stage stage);
// The line's fighting trick under a LINE heading, on the end of the two above. Nothing for a pet
// with no line.
void addLineTrait(std::vector<ProseRow>& rows, const char* lineId);
// An egg can neither train nor wear mods.
std::vector<ProseRow> eggLoadoutRows();

// The STAT TIERS page: a header per stat with its points, then a row per rung (stat_tiers.h). The
// tag is HELD, "N TO GO" on the rung being climbed, or the bare threshold. `statPoints` is
// Pet::totalStatPoint, the count a fight reads.
std::vector<ProseRow> buildTierRows(const int statPoints[kLevelStatCount]);

// The BUFFS page, under ARMED for what will run out and PERMANENT for what an Epic dish gave this
// pet. Each row names the ITEM that did it, found by its effect, so a renamed one stays right.
// `now` is what the pet cannot say: the time left, and an arming the dive in progress has taken
// over.
std::vector<ProseRow> buildBuffRows(const ContentRegistry& reg, const Pet& pet,
                                    const BuffReadings& now);

}  // namespace mal
