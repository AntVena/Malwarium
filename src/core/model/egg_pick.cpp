#include "core/model/egg_pick.h"

namespace mal {

bool EggPick::targetInSpan() const {
    const int c = target % kEggPickCols, r = target / kEggPickCols;
    return c >= col && c < col + colSpan && r >= row && r < row + rowSpan;
}

void EggPick::commit() {
    if (splitsColumns()) {
        const uint8_t half = colSpan / 2;
        if (secondHalf) col = static_cast<uint8_t>(col + half);
        colSpan = half;
    } else {
        const uint8_t half = rowSpan / 2;
        if (secondHalf) row = static_cast<uint8_t>(row + half);
        rowSpan = half;
    }
    ++round;
    secondHalf = false;   // every round re-opens aimed at its first half
    won = targetInSpan() && round >= rounds;
    resolved = won || !targetInSpan();
}

}  // namespace mal
