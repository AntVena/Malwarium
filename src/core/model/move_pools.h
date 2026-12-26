// move_pools.h: what a PLACE can teach, as opposed to what one fight can.
#pragma once

#include <vector>

namespace mal {

// Every move id carried by anything that can be fought in it,
// deduplicated. A win teaches out of the beaten enemy's own kit
// (Game::rollEnemyMoveDrop), so this is that same question asked of a place instead of a
// fight: the union of the wild roster at that rung, the boss(es) standing there, and the
// area's guardian, which is met on the walk and so belongs to every stretch of it.
//
// Content only: it says nothing about any pet. Which of these a given pet could still
// LEARN is Game's filter (moveIsTeachable) applied over the returned list, and keeping
// the two apart is what lets the pools be built once and the answer change per pet.
//
// Each returns a reference to a list built on first use and kept: the ladder's kits are
// fixed data, so re-deriving them per repaint would be the same answer rebuilt at 4fps.
const std::vector<const char*>& subAreaMovePool(int area, int sub);
// The AREA GAUNTLET's own pool: the five sub-area bosses at their own rungs plus the
// area boss's move, which rides the last round and nowhere else (areaBoss).
const std::vector<const char*>& areaGauntletMovePool(int area);
// The whole area: every sub-area's pool and the gauntlet's, as one list.
const std::vector<const char*>& areaMovePool(int area);
// An endless zone (an index into kEndlessZones): every depth rung its kits climb through
// and the deep pool past kDeepWebBossMoveDepth, plus its own wilds' signatures. A zone that
// starts at the deep pool carries that smaller list.
const std::vector<const char*>& endlessMovePool(int zone);

} // namespace mal
