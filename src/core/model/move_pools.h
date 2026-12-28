// move_pools.h: what a PLACE can teach: every move carried by anything fought in it, once each. It
// knows no pet; what a given one could still learn is move_learning.h's.
// Built on first use and kept, since the kits are fixed.
#pragma once

#include <vector>

namespace mal {

// The rung's wilds, its boss and the area's guardian, which is met anywhere on the walk.
const std::vector<const char*>& subAreaMovePool(int area, int sub);
// The five sub-area bosses at their own rungs, and the area boss's move.
const std::vector<const char*>& areaGauntletMovePool(int area);
// Every sub-area's and the gauntlet's.
const std::vector<const char*>& areaMovePool(int area);
// By an index into kEndlessZones: every depth rung its kits climb through, the deep pool, and its
// wilds' signatures.
const std::vector<const char*>& endlessMovePool(int zone);

} // namespace mal
