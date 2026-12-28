#include "core/model/isolation.h"

#include "core/is_index.h"
#include "core/model/lcg.h"

namespace mal {

void Isolation::reset(uint32_t seed, int goal) {
    for (int i = 0; i < kIsolationCells; ++i) body_[i] = 0;
    rng_ = seed ? seed : 1u;
    goal_ = goal < 1 ? 0 : goal;
    dots_ = 0;
    grow_ = 0;
    dir_ = 0;            // heading right
    pendingTurn_ = 0;
    state_ = State::Running;

    // On the middle row with its tail behind it, so the opening move is into open buffer.
    const int row = kIsolationRows / 2;
    len_ = kIsolationStartLength;
    for (int i = 0; i < len_; ++i) {
        const uint8_t cell = static_cast<uint8_t>(row * kIsolationCols + (2 - i));
        ring_[i] = cell;
        body_[cell] = 1;
    }
    placeDot();
}

void Isolation::step() {
    if (state_ != State::Running) return;
    dir_ = static_cast<uint8_t>((dir_ + pendingTurn_ + 4) & 3);
    pendingTurn_ = 0;

    const int ahead = cellAhead();
    if (ahead < 0) {
        state_ = State::Crashed;    // the buffer wall
        return;
    }

    const uint8_t next = static_cast<uint8_t>(ahead);
    const bool eating = next == dot_;
    const bool tailFrees = grow_ == 0 && !eating;
    if (tailFrees) body_[ring_[len_ - 1]] = 0;   // before the head moves, so it may follow it
    if (body_[next]) {
        state_ = State::Crashed;    // its own body
        return;
    }

    if (tailFrees) {
        --len_;
    } else if (!eating) {
        // A step that EATS holds the tail too, but the byte paid for that and not the queue.
        --grow_;
    }
    pushHead(next);

    if (eating) {
        ++dots_;
        // Holding the tail was the first cell of it.
        grow_ += kIsolationGrowth - 1;
        if (goal_ > 0 && dots_ >= goal_) { state_ = State::Clean; return; }
        if (!placeDot()) state_ = State::Clean;   // no room left = nothing left to eat
    }
}

int Isolation::cellAhead() const {
    int col = head() % kIsolationCols;
    int row = head() / kIsolationCols;
    switch (dir_) {
        case 0: ++col; break;
        case 1: ++row; break;
        case 2: --col; break;
        case 3: --row; break;
    }
    const bool inside = isIndex(col, kIsolationCols) && isIndex(row, kIsolationRows);
    return inside ? row * kIsolationCols + col : -1;
}

void Isolation::pushHead(uint8_t cell) {
    for (int i = len_; i > 0; --i) ring_[i] = ring_[i - 1];
    ring_[0] = cell;
    ++len_;
    body_[cell] = 1;
}

bool Isolation::placeDot() {
    int free = 0;
    for (int i = 0; i < kIsolationCells; ++i) if (!body_[i]) ++free;
    if (free == 0) return false;
    lcgAdvance(rng_);
    int pick = static_cast<int>((rng_ >> 16) % static_cast<uint32_t>(free));
    for (int i = 0; i < kIsolationCells; ++i) {
        if (body_[i]) continue;
        if (pick-- == 0) { dot_ = static_cast<uint8_t>(i); return true; }
    }
    return false;
}

}  // namespace mal
