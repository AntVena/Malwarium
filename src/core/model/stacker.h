// stacker.h: the rules of the STACKER, with no rendering and no Game.
// Intruders drop down the well while you raise walls under them. A run of blocks slides across and
// B locks it, each block falling down its column. One that lands on a wall stays in the hand; one
// that falls past to the floor while the rest land leaves it. A run wholly on the floor keeps every
// block.
// An intruder that reaches a wall takes the block it hit. One that reaches the floor is a BREACH
// and ends the run; stop them all and the line is HELD. Every lock that puts a block on the ground
// calls more over the columns it touched, so a new wall is paid for later.
// Seeded per board, so the aim is read each run and not recited.
#pragma once

#include <cstdint>

#include "core/model/run_clock.h"
#include "core/model/lcg.h"

namespace mal {

// Columns must stay <= 8: a locked row is one byte.
constexpr int kStackerCols = 7;
constexpr int kStackerRows = 9;
constexpr int kStackerStartWidth = 3;   // blocks in hand at the start of a run

// Columns a beat, by the row it slides in. The upper rows step faster, and are not merely narrower.
constexpr int kStackerFastFromRow = 5;
constexpr int kStackerSlowStep = 1;
constexpr int kStackerFastStep = 2;

// Beats per row an intruder drops. The difficulty dial paces the beat, and so these too.
constexpr int kStackerThreatBeats = 16;

// Drops a called intruder waits first, so it lands after the opening ones.
constexpr int kStackerCallDelay = 2;

// At least a full hand apart, so no lock covers both opening intruders. A call past the most in
// play is dropped.
constexpr int kStackerDealtThreats = 2;
constexpr int kStackerThreatSpread = kStackerStartWidth;
constexpr int kStackerMaxThreats = 16;

// Locks a board gets: a wall under each opening intruder tall enough for HARD, and a couple to
// spare.
constexpr int kStackerDrops = 10;

// Intruders one lock on the ground calls: EASY, MEDIUM, HARD.
constexpr int kStackerGroundCalls[] = {1, 2, 3};

// A full hand's wall under each opening intruder, all the way up.
constexpr int kStackerMaxScore =
    kStackerDealtThreats * kStackerStartWidth * kStackerRows * (kStackerRows + 1) / 2;
// A held line scores the maximum less this per block lost past the ones every board loses
// (freeLosses), and never under the floor. A breached board stays under it, so holding always
// outscores losing.
constexpr int kStackerLossCost = kStackerMaxScore / 18;
constexpr int kStackerHeldFloor = kStackerMaxScore / 2;

class Stacker {
  public:
    // Won: every intruder stopped. Breached: one reached the floor.
    enum class State : uint8_t { Running, Won, Breached };

    explicit Stacker(uint32_t seed = 0, int calls = 1) { reset(seed, calls); }

    // `calls` is how many intruders each lock on the ground calls.
    void reset(uint32_t seed = 0, int calls = 1) {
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

    // One beat. A bounce spends a column of the stride: at the fast step a single block would
    // otherwise keep one parity and never reach half the columns.
    void step() {
        if (state_ != State::Running) return;
        const int span = kStackerCols - width_;
        const int stride = row() >= kStackerFastFromRow ? kStackerFastStep : kStackerSlowStep;
        for (int i = 0; i < stride && span > 0; ++i) {
            if (left_ + dir_ < 0 || left_ + dir_ > span) dir_ = -dir_;
            else left_ += dir_;
        }
        if (++threatBeat_ < kStackerThreatBeats) return;
        threatBeat_ = 0;
        dropThreats();
    }

    // Lock the run where it stands. A cell an intruder is in takes no block, and nor does a full
    // column. A run with nowhere to land is not locked, and spends nothing.
    void drop() {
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

    State state() const { return state_; }
    bool running() const { return state_ == State::Running; }
    bool won() const { return state_ == State::Won; }
    bool breached() const { return state_ == State::Breached; }

    // Just above the tallest column.
    int row() const {
        int top = 0;
        for (int c = 0; c < kStackerCols; ++c) if (height(c) > top) top = height(c);
        return top < kStackerRows ? top : kStackerRows - 1;
    }
    int left() const { return left_; }      // the run's leftmost column
    int width() const { return width_; }    // how many blocks are in hand
    int dropsLeft() const { return dropsLeft_; }
    int calls() const { return calls_; }

    // What every board loses on the way to a held line: each opening intruder's block, and what
    // each wall's first lock calls.
    int freeLosses() const { return kStackerDealtThreats * (1 + calls_); }

    // A column is solid from the floor, so this is also the row its next block lands in.
    int height(int c) const {
        int h = 0;
        while (h < kStackerRows && (locked_[h] & colBit(c))) ++h;
        return h;
    }

    // Rows past kStackerRows are queued above the well. One whose row is its column's height rests
    // on it, and takes that block next.
    int threatCount() const { return threats_; }
    int threatCol(int i) const { return threatCol_[i]; }
    int threatRow(int i) const { return threatRow_[i]; }

    // Blocks taken off the walls this run.
    int destroyed() const { return destroyed_; }

    int rowWidth(int r) const {
        if (r < 0 || r >= kStackerRows) return 0;
        return popcount(locked_[r]);
    }

    // Every block is worth its level, the floor being 1. A held line is scored on what holding it
    // cost.
    int score() const {
        if (state_ == State::Won) {
            const int lost = destroyed_ > freeLosses() ? destroyed_ - freeLosses() : 0;
            const int held = kStackerMaxScore - lost * kStackerLossCost;
            return held > kStackerHeldFloor ? held : kStackerHeldFloor;
        }
        int total = 0;
        for (int r = 0; r < kStackerRows; ++r) total += popcount(locked_[r]) * (r + 1);
        return total < kStackerHeldFloor ? total : kStackerHeldFloor - 1;
    }

    // Blocks still standing: the unit a MAINT run is paid in.
    int blocks() const {
        int total = 0;
        for (int r = 0; r < kStackerRows; ++r) total += popcount(locked_[r]);
        return total;
    }

    // The run in hand is not on the board until it drops.
    bool locked(int r, int c) const {
        if (r < 0 || r >= kStackerRows || c < 0 || c >= kStackerCols) return false;
        return (locked_[r] & colBit(c)) != 0;
    }

    RunClock& clock() { return clock_; }
    const RunClock& clock() const { return clock_; }

  private:
    // Behind any already waiting over that column.
    void spawn(int c, int delay) {
        if (threats_ >= kStackerMaxThreats) return;
        int r = kStackerRows + delay;
        for (int i = 0; i < threats_; ++i)
            if (threatCol_[i] == c && threatRow_[i] >= r) r = threatRow_[i] + 1;
        threatCol_[threats_] = static_cast<int8_t>(c);
        threatRow_[threats_] = static_cast<int8_t>(r);
        ++threats_;
    }

    // Every intruder moves a row, lowest first so none steps into a cell the one below is leaving.
    void dropThreats() {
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

    bool open(int c) const {
        const int h = height(c);
        if (h >= kStackerRows) return false;
        for (int i = 0; i < threats_; ++i)
            if (threatCol_[i] == c && threatRow_[i] == h) return false;
        return true;
    }

    uint32_t next() {
        lcgAdvance(rng_);
        return rng_ >> 8;
    }

    // NOT named `bit`: Arduino.h has a macro of that name, so it would break on the device alone.
    static constexpr uint8_t colBit(int c) { return static_cast<uint8_t>(1u << c); }
    static int popcount(uint8_t v) {
        int n = 0;
        while (v) { n += v & 1; v >>= 1; }
        return n;
    }

    uint8_t locked_[kStackerRows] = {0};
    int8_t left_ = 0;
    int8_t width_ = 0;
    int8_t dir_ = 1;
    int8_t threatCol_[kStackerMaxThreats] = {};
    int8_t threatRow_[kStackerMaxThreats] = {};
    int8_t threats_ = 0;
    int8_t threatBeat_ = 0;
    int8_t calls_ = 1;
    int8_t dropsLeft_ = kStackerDrops;
    int16_t destroyed_ = 0;
    uint32_t rng_ = 1;
    RunClock clock_;
    State state_ = State::Running;
};

}  // namespace mal
