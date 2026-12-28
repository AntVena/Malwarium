#include "core/model/stacker.h"

#include "core/model/lcg.h"

namespace mal {

void Stacker::reset(uint32_t seed, int calls) {
    for (int r = 0; r < kStackerRows; ++r) locked_[r] = 0;
    calls_ = static_cast<int8_t>(calls);
    dropsLeft_ = kStackerDrops;
    width_ = kStackerStartWidth;
    left_ = 0;
    dir_ = +1;
    threats_ = 0;
    destroyed_ = 0;
    threatBeat_ = 0;
    rng_ = seed * 2654435761u + 1u;
    // Every pair far enough apart, so the seed indexes them evenly.
    static_assert(kStackerDealtThreats == 2, "the deal picks a pair");
    int pairs = 0;
    for (int a = 0; a < kStackerCols; ++a)
        for (int b = a + kStackerThreatSpread; b < kStackerCols; ++b) ++pairs;
    int pick = static_cast<int>(seed % static_cast<uint32_t>(pairs));
    for (int a = 0; a < kStackerCols; ++a)
        for (int b = a + kStackerThreatSpread; b < kStackerCols; ++b)
            if (pick-- == 0) { spawn(a, 0); spawn(b, 0); }
    state_ = State::Running;
}

void Stacker::step() {
    if (state_ != State::Running) return;
    const int span = kStackerCols - width_;
    const int stride = row() >= kStackerFastFromRow ? kStackerFastStep : kStackerSlowStep;
    for (int i = 0; i < stride; ++i) {
        if (left_ + dir_ < 0 || left_ + dir_ > span) dir_ = -dir_;
        else left_ += dir_;
    }
    if (++threatBeat_ < kStackerThreatBeats) return;
    threatBeat_ = 0;
    dropThreats();
}

void Stacker::drop() {
    if (state_ != State::Running || dropsLeft_ == 0) return;
    int onWalls = 0;
    int grounded[kStackerCols];
    int nGrounded = 0;
    for (int c = left_; c < left_ + width_; ++c) {
        if (!open(c)) continue;
        const int h = height(c);
        locked_[h] |= colBit(c);
        if (h == 0) grounded[nGrounded++] = c;
        else ++onWalls;
    }
    if (onWalls + nGrounded == 0) return;
    --dropsLeft_;
    width_ = static_cast<int8_t>(onWalls > 0 ? onWalls : nGrounded);
    for (int i = 0; nGrounded > 0 && i < calls_; ++i)
        spawn(grounded[next() % static_cast<uint32_t>(nGrounded)], kStackerCallDelay);
    left_ = 0;
    dir_ = +1;
}

int Stacker::row() const {
    int top = 0;
    for (int c = 0; c < kStackerCols; ++c) if (height(c) > top) top = height(c);
    return top < kStackerRows ? top : kStackerRows - 1;
}

int Stacker::height(int c) const {
    int h = 0;
    while (h < kStackerRows && (locked_[h] & colBit(c))) ++h;
    return h;
}

int Stacker::score() const {
    if (state_ == State::Won) {
        const int lost = destroyed_ > freeLosses() ? destroyed_ - freeLosses() : 0;
        const int held = kStackerMaxScore - lost * kStackerLossCost;
        return held > kStackerHeldFloor ? held : kStackerHeldFloor;
    }
    int total = 0;
    for (int r = 0; r < kStackerRows; ++r) total += popcount(locked_[r]) * (r + 1);
    return total < kStackerHeldFloor ? total : kStackerHeldFloor - 1;
}

int Stacker::blocks() const {
    int total = 0;
    for (int r = 0; r < kStackerRows; ++r) total += popcount(locked_[r]);
    return total;
}

void Stacker::spawn(int c, int delay) {
    if (threats_ >= kStackerMaxThreats) return;
    int r = kStackerRows + delay;
    for (int i = 0; i < threats_; ++i)
        if (threatCol_[i] == c && threatRow_[i] >= r) r = threatRow_[i] + 1;
    threatCol_[threats_] = static_cast<int8_t>(c);
    threatRow_[threats_] = static_cast<int8_t>(r);
    ++threats_;
}

void Stacker::dropThreats() {
    for (int a = 1; a < threats_; ++a)
        for (int b = a; b > 0 && threatRow_[b] < threatRow_[b - 1]; --b) {
            const int8_t c = threatCol_[b], r = threatRow_[b];
            threatCol_[b] = threatCol_[b - 1]; threatRow_[b] = threatRow_[b - 1];
            threatCol_[b - 1] = c; threatRow_[b - 1] = r;
        }
    int kept = 0;
    bool breach = false;
    for (int i = 0; i < threats_; ++i) {
        const int c = threatCol_[i], h = height(c);
        int8_t r = threatRow_[i];
        if (r == h && h > 0) {
            locked_[h - 1] &= static_cast<uint8_t>(~colBit(c));
            ++destroyed_;
            continue;
        }
        if (r == h) breach = true;   // on the floor: it stays there, to be drawn
        else --r;
        threatCol_[kept] = threatCol_[i];
        threatRow_[kept] = r;
        ++kept;
    }
    threats_ = static_cast<int8_t>(kept);
    if (breach) state_ = State::Breached;
    else if (threats_ == 0) state_ = State::Won;
}

bool Stacker::open(int c) const {
    const int h = height(c);
    if (h >= kStackerRows) return false;
    for (int i = 0; i < threats_; ++i)
        if (threatCol_[i] == c && threatRow_[i] == h) return false;
    return true;
}

int Stacker::popcount(uint8_t v) {
    int n = 0;
    while (v) { n += v & 1; v >>= 1; }
    return n;
}

uint32_t Stacker::next() {
    lcgAdvance(rng_);
    return rng_ >> 8;
}

}  // namespace mal
