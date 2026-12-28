// isolation.h: the rules of the ISOLATION PROTOCOL, the Worm egg's hatch minigame, with no
// rendering and no Game.
//
// Snake: the worm never stops, one button turns it left and the other right, and each byte it
// swallows grows it. A wall or its own body ends the run. The caller prices the bytes
// (Game::finishIsolation).
//
// Seeded, since a fixed run of bytes would be memorised into a route. A test can still pin one.
#pragma once

#include <cstdint>

#include "core/model/run_clock.h"

namespace mal {

// At 12 logical px a cell this leaves the title and the hint band their rows. Under 256 cells, so
// an index is a byte.
constexpr int kIsolationCols = 16;
constexpr int kIsolationRows = 11;
constexpr int kIsolationCells = kIsolationCols * kIsolationRows;
constexpr int kIsolationStartLength = 3;
// A board rule. What a byte is worth to the player is the caller's, in tunables.h.
constexpr int kIsolationGrowth = 2;

class Isolation {
  public:
    enum class State : uint8_t {
        Running,
        Crashed,   // hit a wall or its own body: banks whatever it had already eaten
        Clean,     // swallowed the goal: the protocol completed
    };

    Isolation() { reset(0, 1); }

    // `goal` bytes finish it clean. 0 or less is ENDLESS, the arcade's: only a crash ends it, or a
    // buffer with no room for another byte, which is clean.
    void reset(uint32_t seed, int goal);

    // Banked until the next step, and never past a quarter turn, so a double-press is not a U-turn
    // into its own neck. A left and a right cancel.
    void turnLeft() { if (pendingTurn_ > -1) --pendingTurn_; }
    void turnRight() { if (pendingTurn_ < 1) ++pendingTurn_; }

    void step();

    State state() const { return state_; }
    bool running() const { return state_ == State::Running; }
    bool clean() const { return state_ == State::Clean; }
    int dots() const { return dots_; }            // bytes swallowed so far
    // 0 for an endless run.
    int goal() const { return goal_; }
    bool endless() const { return goal_ <= 0; }
    int length() const { return len_; }
    int dot() const { return dot_; }              // cell index of the live byte
    int head() const { return ring_[0]; }
    int dir() const { return dir_; }              // 0 right, 1 down, 2 left, 3 up
    // Counting back from the head, as a cell index.
    int segment(int i) const { return ring_[i]; }
    bool bodyAt(int cell) const { return body_[cell] != 0; }

    RunClock& clock() { return clock_; }
    const RunClock& clock() const { return clock_; }

  private:
    // -1 for the buffer wall.
    int cellAhead() const;
    void pushHead(uint8_t cell);
    // On a uniformly drawn FREE cell. False when the worm has filled the buffer.
    bool placeDot();

    uint8_t ring_[kIsolationCells] = {0};   // ring_[0] = head, ring_[len_-1] = tail
    uint8_t body_[kIsolationCells] = {0};   // occupancy, so a collision is one lookup
    uint8_t dot_ = 0;
    int16_t len_ = 0;
    int16_t dots_ = 0;
    int16_t goal_ = 1;
    int16_t grow_ = 0;
    uint8_t dir_ = 0;
    int8_t pendingTurn_ = 0;
    State state_ = State::Running;
    uint32_t rng_ = 1;
    RunClock clock_;
};

}  // namespace mal
