// egg_pick.h: one Clutch Pick, a run (CONTRIBUTING, "Where state lives"). The live egg hides among
// decoys, and the player halves the raft `rounds` times. Ending with it still in the span wins.
//
// Game holds it while the pick is on screen, reveal included. Never saved: a reboot mid-pick
// forfeits the bonus and leaves a normal egg. The raft's drawing is egg_pick_screen's.
#pragma once

#include <cstdint>

namespace mal {

constexpr int kEggPickRounds = 3;   // the hatch's halvings; a cabinet's dial picks its own
constexpr int kEggPickCols = 8;     // the clutch grid BG_EGG_CLUTCH bakes
constexpr int kEggPickRows = 4;
constexpr int kEggPickMaxRounds = 5;   // halvings that bring that grid down to one egg

// A aims the first, C the second.
enum class EggHalf : uint8_t { First, Second };

struct EggPick {
    uint8_t target = 0;       // slot 0..kEggPickCols*kEggPickRows-1 holding the live egg
    uint8_t rounds = kEggPickRounds;   // halvings this pick asks for
    uint8_t round = 0;        // halvings committed so far
    uint8_t col = 0;          // surviving column span [col, col + colSpan)
    uint8_t colSpan = kEggPickCols;
    uint8_t row = 0;          // surviving row span [row, row + rowSpan)
    uint8_t rowSpan = kEggPickRows;
    bool secondHalf = false;  // the C half (right / bottom) is aimed at, vs the A half
    bool resolved = false;    // rounds done: the reveal, waiting on B
    bool won = false;

    // `rounds` is 1..kEggPickMaxRounds.
    static EggPick started(int target, int rounds) {
        EggPick p;
        p.target = static_cast<uint8_t>(target);
        p.rounds = static_cast<uint8_t>(rounds);
        return p;
    }

    bool targetInSpan() const {
        const int c = target % kEggPickCols, r = target / kEggPickCols;
        return c >= col && c < col + colSpan && r >= row && r < row + rowSpan;
    }

    // Alternating, so the surviving span stays as square as it can.
    bool splitsColumns() const { return round % 2 == 0; }

    // False when nothing changed: the same half again, or a reveal, which only B leaves.
    bool aim(EggHalf half) {
        const bool second = half == EggHalf::Second;
        if (resolved || secondHalf == second) return false;
        secondHalf = second;
        return true;
    }

    // Keep the aimed half. It resolves on the turn the live egg falls outside the span, and not
    // after the rounds it has left.
    void commit() {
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
};

}  // namespace mal
