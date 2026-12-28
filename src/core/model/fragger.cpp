#include "core/model/fragger.h"

#include <algorithm>

#include "core/model/lcg.h"

namespace mal {

void Fragger::reset(uint32_t seed, int lanes) {
    lanes_ = std::clamp(lanes, kFraggerMinLanes, kFraggerMaxLanes);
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

void Fragger::step() {
    if (state_ != State::Running) return;
    for (int l = 0; l < lanes_; ++l) {
        const Cell landing = cells_[kFraggerRows - 1][l];
        if (landing == Cell::File) {
            ++written_;
            if (l == lane_) ++caught_;
        } else if (landing == Cell::Fragment) {
            crashLane_ = l;
            state_ = State::Crashed;
        }
    }
    if (state_ == State::Crashed) return;
    for (int r = kFraggerRows - 1; r > 0; --r)
        for (int l = 0; l < lanes_; ++l) cells_[r][l] = cells_[r - 1][l];
    for (int l = 0; l < lanes_; ++l) cells_[0][l] = Cell::Empty;
    spawn();
}

Fragger::Shot Fragger::fire(int* row) {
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

void Fragger::spawn() {
    if (static_cast<int>(next() % 100) >= kFraggerSpawnPct) return;
    const int lane = static_cast<int>(next() % lanes_);
    if (cells_[1][lane] != Cell::Empty) return;
    cells_[0][lane] = static_cast<int>(next() % 100) < kFraggerFilePct ? Cell::File
                                                                       : Cell::Fragment;
}

uint32_t Fragger::next() {
    lcgAdvance(rng_);
    return rng_ >> 8;
}

}  // namespace mal
