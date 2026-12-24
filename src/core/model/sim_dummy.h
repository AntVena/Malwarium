// sim_dummy.h: Sim-Battle's practice targets.
#pragma once

#include "core/model/combat_enemy.h"

namespace mal {

// A tougher tier = a better test + more
// growth, still zero risk. Tier count + stats are content/balance.
constexpr int kSimDummyTiers = 2;
const char* simDummyName(int tier);
CombatEnemy simDummy(int tier);

// Scales a dummy to the pet's current level (the DeepWeb "match the pet" trick at a gentler
// rate), so the Basic/Hardened tiers stay a fair practice target as the pet grows. Mutates
// `e`; stamps `level`/`hasLevel` so the combat screen shows a number instead of "???".
void applySimDummyLevelScale(CombatEnemy& e, int petLevel);

} // namespace mal
