#include "core/model/move_learning.h"

#include <algorithm>

#include "core/content/registry.h"
#include "core/model/pet.h"

namespace mal {

bool canLearn(const Pet& pet, const MoveDef& m) {
    return !pet.moves.owns(m.id) &&
           moveAllowedForLine(m, pet.creature ? pet.creature->line : nullptr);
}

std::vector<const MoveDef*> movesTaughtBy(const std::vector<const MoveDef*>& kit, const Pet& pet,
                                          const ContentRegistry& reg) {
    std::vector<const MoveDef*> out;
    for (const MoveDef* m : kit)
        if (m && canLearn(pet, *m) && std::find(out.begin(), out.end(), m) == out.end())
            out.push_back(m);
    if (!out.empty()) return out;
    for (const MoveDef* m : reg.allMoves())
        if (m->line && canLearn(pet, *m)) out.push_back(m);
    return out;
}

int movesLeftToLearn(const std::vector<const char*>& pool, const Pet& pet,
                     const ContentRegistry& reg) {
    if (!pet.creature) return 0;
    return static_cast<int>(std::count_if(pool.begin(), pool.end(), [&](const char* id) {
        const MoveDef* m = reg.move(id);
        return m && canLearn(pet, *m);
    }));
}

}  // namespace mal
