// disk_decryption.h: the rules of DISK DECRYPTION, the Ransomware egg's hatch minigame, with no
// rendering and no Game.
//
// A code-breaking board. A locked row answers with how many cells are right, and how many are the
// right colour somewhere else, without saying which. Every row stays up, because the deduction is
// done off the screen.
//
// Seeded, since the code is the whole secret. A test can still pin one.
#pragma once

#include <cstdint>

#include "core/model/lcg.h"

namespace mal {

// How a played row's fragmentation damage lands. Exact spends it PER CELL, so a cell that was right
// stays clean. The standard rules keep that anonymous: only the arcade's easy cabinet may pass it.
enum class DecryptHints : uint8_t { Anonymous, Exact };

// All five rows fit without scrolling: a row the player cannot see is a deduction they cannot make.
constexpr int kDecryptionSlots = 3;
constexpr int kDecryptionColours = 5;
constexpr int kDecryptionAttempts = 5;

// PROBES: nothing can be known before the second answer, so a crack inside them is luck, and
// score() counts from the third.
constexpr int kDecryptionFreeAttempts = 2;

// Distinct is one of 60, and every colour ruled out narrows the rest. MayRepeat, the hard setting,
// is one of 125 with no such inference.
enum class DecryptKey : uint8_t { Distinct, MayRepeat };

class DiskDecryption {
  public:
    enum class State : uint8_t {
        Running,
        Cracked,   // the code was guessed: the run's whole prize
        Locked,    // five attempts spent without it
    };

    struct Row {
        uint8_t slots[kDecryptionSlots] = {0};
        uint8_t exact = 0;    // right colour, right slot
        uint8_t colour = 0;   // right colour, wrong slot
    };

    DiskDecryption() { reset(1, DecryptKey::Distinct); }

    void reset(uint32_t seed, DecryptKey key) {
        rng_ = seed ? seed : 1u;
        duplicates_ = key == DecryptKey::MayRepeat;
        played_ = 0;
        cursor_ = 0;
        state_ = State::Running;
        for (int i = 0; i < kDecryptionSlots; ++i) { guess_[i] = 0; locked_[i] = false; }
        for (int s = 0; s < kDecryptionSlots; ++s) {
            for (int guard = 0; guard < 64; ++guard) {
                const uint8_t c = static_cast<uint8_t>(next() % kDecryptionColours);
                if (!duplicates_ && usedInCode(c, s)) continue;
                code_[s] = c;
                break;
            }
        }
    }

    // The cursor is never on a locked slot: lockIn moves off one, and stepBack opens the one it
    // lands on.
    void cycleColour() {
        if (state_ != State::Running) return;
        guess_[cursor_] = static_cast<uint8_t>((guess_[cursor_] + 1) % kDecryptionColours);
    }

    // Cyclically, and it re-opens the slot it lands on: going back is changing your mind.
    void stepBack() {
        if (state_ != State::Running) return;
        cursor_ = static_cast<uint8_t>((cursor_ + kDecryptionSlots - 1) % kDecryptionSlots);
        locked_[cursor_] = false;
    }

    // Moves to the next unsettled slot. Locking the last one plays the row.
    void lockIn() {
        if (state_ != State::Running) return;
        locked_[cursor_] = true;
        for (int i = 1; i <= kDecryptionSlots; ++i) {
            const int s = (cursor_ + i) % kDecryptionSlots;
            if (!locked_[s]) { cursor_ = static_cast<uint8_t>(s); return; }
        }
        commit();
    }

    State state() const { return state_; }
    bool running() const { return state_ == State::Running; }
    bool cracked() const { return state_ == State::Cracked; }
    bool duplicatesAllowed() const { return duplicates_; }

    int cursor() const { return cursor_; }
    int guess(int slot) const { return inSlot(slot) ? guess_[slot] : 0; }
    bool locked(int slot) const { return inSlot(slot) && locked_[slot]; }

    int played() const { return played_; }                    // rows on the board
    int attemptsLeft() const { return kDecryptionAttempts - played_; }
    const Row& row(int i) const {
        static const Row kEmpty;
        return (i >= 0 && i < played_) ? rows_[i] : kEmpty;
    }

    // The easy setting's hint, and nothing else may read it. Answered here because it needs the
    // code.
    bool exactAt(int i, int s) const {
        if (i < 0 || i >= played_ || !inSlot(s)) return false;
        return rows_[i].slots[s] == code_[s];
    }

    // For the reveal after a lost run, and for tests.
    int codeAt(int slot) const { return inSlot(slot) ? code_[slot] : 0; }

    // The attempts a crack did not need, counting the one it landed on. A crack inside the probes
    // scores as one on the first row past them.
    int score() const {
        if (state_ != State::Cracked) return 0;
        const int on = played_ > kDecryptionFreeAttempts ? played_
                                                         : kDecryptionFreeAttempts + 1;
        return kDecryptionAttempts - on + 1;
    }
    static constexpr int maxScore() {
        return kDecryptionAttempts - kDecryptionFreeAttempts;
    }

    // In the units the fragmentation overlay is drawn in: each slot out of place, plus each whose
    // colour is not in the key at all. 0 for a perfect row, so the board steadies as the player
    // closes in.
    int corruption(int i) const {
        if (i < 0 || i >= played_) return 0;
        const int wrongPlace = kDecryptionSlots - rows_[i].exact;
        const int wrongColour = wrongPlace - rows_[i].colour;
        return wrongPlace + (wrongColour > 0 ? wrongColour : 0);
    }

  private:
    static bool inSlot(int s) { return s >= 0 && s < kDecryptionSlots; }

    uint32_t next() {
        lcgAdvance(rng_);
        return rng_ >> 16;
    }

    bool usedInCode(uint8_t c, int upTo) const {
        for (int i = 0; i < upTo; ++i) if (code_[i] == c) return true;
        return false;
    }

    // Counted with multiplicity: a colour the code holds twice is credited twice and no more.
    void commit() {
        Row r;
        bool codeUsed[kDecryptionSlots] = {false};
        bool guessUsed[kDecryptionSlots] = {false};
        for (int s = 0; s < kDecryptionSlots; ++s) {
            r.slots[s] = guess_[s];
            if (guess_[s] == code_[s]) {
                ++r.exact;
                codeUsed[s] = guessUsed[s] = true;
            }
        }
        for (int g = 0; g < kDecryptionSlots; ++g) {
            if (guessUsed[g]) continue;
            for (int c = 0; c < kDecryptionSlots; ++c) {
                if (codeUsed[c] || guess_[g] != code_[c]) continue;
                codeUsed[c] = true;
                ++r.colour;
                break;
            }
        }
        rows_[played_++] = r;

        if (r.exact == kDecryptionSlots) { state_ = State::Cracked; return; }
        if (played_ >= kDecryptionAttempts) { state_ = State::Locked; return; }
        // The next attempt opens on this row's colours, since a useful guess is a small edit of the
        // last.
        cursor_ = 0;
        for (int i = 0; i < kDecryptionSlots; ++i) locked_[i] = false;
    }

    uint8_t code_[kDecryptionSlots] = {0};
    uint8_t guess_[kDecryptionSlots] = {0};
    bool locked_[kDecryptionSlots] = {false};
    Row rows_[kDecryptionAttempts];
    uint8_t cursor_ = 0;
    uint8_t played_ = 0;
    bool duplicates_ = false;
    State state_ = State::Running;
    uint32_t rng_ = 1;
};

}  // namespace mal
