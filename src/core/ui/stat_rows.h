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

// Build the LOADOUT page's rows (ProseRow, core/ui/prose_page.h. The shared
// name+prose flow this page, BUFFS, and ROCK THE DOCK's opponent sheet all use): a
// MOVES section (the innate default move, tagged, followed by each equipped;
// unlocked-slot. Move) then a MODS section (each equipped mod, or a single
// "- NONE -" row when nothing's equipped). EMPTY slots are skipped entirely:
// nothing to describe.
//
// Pure over its two loadouts, which is what lets the ARENA render a rolled opponent's
// kit through the identical builder the player reads their own kit through
// (game_tourney.cpp): an opponent sheet that laid its own page out would be a second
// answer to "what does this move do".
std::vector<ProseRow> buildLoadoutRows(const ContentRegistry& reg,
                                       const MoveLoadout& moveLoad,
                                       const ModSlots& modLoad,
                                       Stage stage);
// The page for an egg, which has no combat loadout: it can't train, and MODS is inert for it
// (Game::slotLocked).
std::vector<ProseRow> eggLoadoutRows();

// STAT TIERS row model: the investment ladder, as the same flowed prose rows
// LOADOUT and BUFFS use (ProseRow). One `header` row per combat stat carrying that stat's
// point total, then one row per rung: its name, what it does (straight off the shared
// table, core/model/stat_tiers.h) and a tag saying where the player stands on it.
//
// The TAG is the only channel that
// reports state: "HELD" on a rung already earned, "N TO GO" on the one being climbed,
// and the bare threshold on the rest. Text rather than colour, because the status pages
// have to stay readable in grayscale, and because "how far to the next one" is a NUMBER,
// which no amount of tinting can say.
//
// `statPoints` is TOTAL points per stat (Pet::totalStatPoint: earned plus an Epic
// dish's off-level grant), the same count the fight resolves tiers from, so the page can
// never promise a rung the engine will not honour.
std::vector<ProseRow> buildTierRows(const int statPoints[kLevelStatCount]);

// Rows sit under two headings, ARMED and PERMANENT, because they answer different
// questions (what is running out, and what this pet simply has now). The timed buff
// carries its countdown as the row's suffix.
//
// Build the BUFFS page's rows from what is armed on `pet` (PetGrants, PetArmed, UsbPatch)
// and its standing upgrades. Each armed effect becomes one row naming the ITEM that armed
// it, resolved by scanning the registry for the item whose effect matches the raw state,
// so the display and the item's own 'Pedia/detail text never drift apart even if the
// item roster is renamed or rebalanced later. The USB hold earns its row more than any of
// them: it is the reason STAT's own EVOLVE readout says MAX, and this page is where that
// gets explained. `now` carries what the pet alone cannot say: the timed buffs' time left,
// whose deadlines are on the device's uptime clock, and the dive arming a dive in progress
// has taken over from the pet.
//
// The PERMANENT entries are one row per grant an Epic dish has made this pet
// (core/model/pet_upgrades.h). They arm nothing and never lapse, so they carry no timer
// and no home-screen icon (the idle status row is for states the operator has to act
// on); the BUFFS page is where a pet's standing upgrades are readable, which is the only
// place they belong.
std::vector<ProseRow> buildBuffRows(const ContentRegistry& reg, const Pet& pet,
                                    const BuffReadings& now);

}  // namespace mal
