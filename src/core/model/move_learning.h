// move_learning.h: which moves a pet could still learn, off a beaten enemy or in a place. The
// drop roll, the KIT page's marks and the zone lists' counts all ask here, so none of them can
// promise a move that a win would not teach.
#pragma once

#include <vector>

namespace mal {

class ContentRegistry;
struct MoveDef;
struct Pet;

// `m` is one its line may use and it does not own.
bool canLearn(const Pet& pet, const MoveDef& m);

// What beating an enemy with `kit` could teach, each once. When the kit has nothing new, the moves
// of the pet's own line it lacks: a pet can be older than some of them.
std::vector<const MoveDef*> movesTaughtBy(const std::vector<const MoveDef*>& kit, const Pet& pet,
                                          const ContentRegistry& reg);

// How many of `pool` (move_pools.h) are left for `pet` to learn. None for an egg.
int movesLeftToLearn(const std::vector<const char*>& pool, const Pet& pet,
                     const ContentRegistry& reg);

}  // namespace mal
