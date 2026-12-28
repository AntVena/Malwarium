// level_stat.h: the four combat stats a level pays a point into.
#pragma once

#include <cstdint>

#include "tunables.h"  // kLevelStatCount

namespace mal {

// The order of every array of kLevelStatCount. The numbers are on the wire (a save, a PvP fighter),
// so a row never moves.
enum class LevelStat : uint8_t { Power = 0, Defense = 1, Speed = 2, Health = 3 };
constexpr int statIndex(LevelStat s) { return static_cast<int>(s); }
static_assert(statIndex(LevelStat::Health) + 1 == kLevelStatCount, "LevelStat names every stat");

constexpr const char* levelStatWord(int i) {
    switch (i) {
        case statIndex(LevelStat::Power): return "POWER";
        case statIndex(LevelStat::Defense): return "DEFENSE";
        case statIndex(LevelStat::Speed): return "SPEED";
        case statIndex(LevelStat::Health): return "MAX-HP";
        default: return "?";
    }
}

}  // namespace mal
