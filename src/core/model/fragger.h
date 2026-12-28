// fragger.h: the rules of FRAGGER, with no rendering and no Game.
//
// Blocks fall down the lanes toward the scan head. A FRAGMENT has to be shot before it lands, or it
// ends the run. A FILE lands harmlessly but stops the shot, so a fragment behind one can only be
// shot once it has. A file that lands in the head's lane is CAUGHT and scores as a fragment shot
// does, so every moment asks which to go for.
//
// ENDLESS, and quickening with each shot. What the score buys is the caller's
// (Game::settlePlayedRun).
//
// Seeded, and a test can pin a run.
#pragma once

#include <cstdint>

#include "core/model/run_clock.h"
#include "core/model/lcg.h"

namespace mal {

// The lane count IS the difficulty: the same blocks fall into more lanes for the head to cover.
constexpr int kFraggerMinLanes = 3;
constexpr int kFraggerMaxLanes = 5;
constexpr int kFraggerRows = 10;   // row 0 enters at the top; the last row is over the head

constexpr int kFraggerSpawnPct = 50;
constexpr int kFraggerFilePct = 35;

// In ms per row, less kFraggerRampMs for every fragment shot. The floor is well above the 110ms the
// panel is known to sustain, so no row of the fall is skipped on screen.
constexpr int kFraggerStartStepMs = 500;
constexpr int kFraggerMinStepMs = 180;
constexpr int kFraggerRampMs = 8;
// The score a run counts as WON at: where shots alone bring the fall to its floor, and it stops
// getting harder.
constexpr int kFraggerWinScore = (kFraggerStartStepMs - kFraggerMinStepMs) / kFraggerRampMs;

class Fragger {
  public:
    enum class Cell : uint8_t { Empty, Fragment, File };
    enum class State : uint8_t { Running, Crashed };
    enum class Shot : uint8_t { Nothing, Hit, Blocked };

    Fragger() { reset(1, kFraggerMinLanes); }

    void reset(uint32_t seed, int lanes) {
        lanes_ = lanes < kFraggerMinLanes ? kFraggerMinLanes
               : lanes > kFraggerMaxLanes ? kFraggerMaxLanes : lanes;
        for (int r = 0; r < kFraggerRows; ++r)
            for (int l = 0; l < kFraggerMaxLanes; ++l) cells_[r][l] = Cell::Empty;
        rng_ = seed ? seed : 1;
        lane_ = lanes_ / 2;
        hits_ = 0;
        written_ = 0;
        caught_ = 0;
        crashLane_ = -1;
        state_ = State::Running;
    }

    void step() {
        if (state_ != State::Running) return;
        for (int l = 0; l < lanes_; ++l) {
            const Cell landing = cells_[kFraggerRows - 1][l];
            if (landing == Cell::File) {
                ++written_;
                if (l == lane_) ++caught_;
            }
            else if (landing == Cell::Fragment && crashLane_ < 0) crashLane_ = l;
        }
        if (crashLane_ >= 0) {
            state_ = State::Crashed;
            return;
        }
        for (int r = kFraggerRows - 1; r > 0; --r)
            for (int l = 0; l < lanes_; ++l) cells_[r][l] = cells_[r - 1][l];
        for (int l = 0; l < lanes_; ++l) cells_[0][l] = Cell::Empty;
        spawn();
    }

    // The walls stop the head: a wrap would make the far lane the nearest.
    void moveLeft() {
        if (state_ == State::Running && lane_ > 0) --lane_;
    }
    void moveRight() {
        if (state_ == State::Running && lane_ < lanes_ - 1) ++lane_;
    }

    // Meets the LOWEST block in the head's lane. `row` is where the shot stopped, -1 for a miss.
    Shot fire(int* row = nullptr) {
        if (row) *row = -1;
        if (state_ != State::Running) return Shot::Nothing;
        for (int r = kFraggerRows - 1; r >= 0; --r) {
            Cell& c = cells_[r][lane_];
            if (c == Cell::Empty) continue;
            if (row) *row = r;
            if (c == Cell::File) return Shot::Blocked;
            c = Cell::Empty;
            ++hits_;
            return Shot::Hit;
        }
        return Shot::Nothing;
    }

    // For a test that needs a lane in a known state.
    void place(int row, int lane, Cell c) {
        if (row >= 0 && row < kFraggerRows && lane >= 0 && lane < lanes_)
            cells_[row][lane] = c;
    }

    // Before any arcade dial scales it.
    int stepMs() const {
        const int ms = kFraggerStartStepMs - hits_ * kFraggerRampMs;
        return ms < kFraggerMinStepMs ? kFraggerMinStepMs : ms;
    }

    State state() const { return state_; }
    bool running() const { return state_ == State::Running; }
    int lanes() const { return lanes_; }
    int lane() const { return lane_; }
    int hits() const { return hits_; }           // fragments shot, which is what sets the pace
    int written() const { return written_; }     // files that landed anywhere
    int caught() const { return caught_; }       // ...of them, under the head
    int score() const { return hits_ + caught_; }
    bool won() const { return score() >= kFraggerWinScore; }
    int crashLane() const { return crashLane_; } // where the run ended, -1 while running
    Cell cell(int row, int lane) const {
        if (row < 0 || row >= kFraggerRows || lane < 0 || lane >= lanes_)
            return Cell::Empty;
        return cells_[row][lane];
    }

    RunClock& clock() { return clock_; }
    const RunClock& clock() const { return clock_; }

  private:
    uint32_t next() {
        lcgAdvance(rng_);
        return rng_ >> 8;
    }

    // One block a row at most, and never on top of one still in row 1. That gap keeps the file rule
    // fair: a fragment behind a file is at least two rows from the head when the file lands.
    void spawn() {
        if (static_cast<int>(next() % 100) >= kFraggerSpawnPct) return;
        const int lane = static_cast<int>(next() % lanes_);
        if (cells_[1][lane] != Cell::Empty) return;
        cells_[0][lane] = static_cast<int>(next() % 100) < kFraggerFilePct ? Cell::File
                                                                           : Cell::Fragment;
    }

    Cell cells_[kFraggerRows][kFraggerMaxLanes];
    uint32_t rng_ = 1;
    RunClock clock_;
    int8_t lanes_ = kFraggerMinLanes;
    int8_t lane_ = 0;
    int16_t hits_ = 0;
    int16_t written_ = 0;
    int16_t caught_ = 0;
    int8_t crashLane_ = -1;
    State state_ = State::Running;
};

}  // namespace mal
