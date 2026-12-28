// cryptogram.h: the rules of the DECRYPTOGRAM board, with no rendering and no Game.
// Every A-Z of a quote sits on an empty rule. The player picks a LETTER from the pool and a CELL to
// put it in. Right, and every instance opens at once; wrong, and the run is over. Losing makes the
// next board easier (CryptogramTier), never this one.
// Deterministic: the secret is the QUOTE, and a fixed opening is what lets an easier tier be the
// same board with more letters open.
#pragma once

#include <cstdint>

#include "core/is_index.h"

namespace mal {

// --- The board's shape, which is the panel's shape -------------------------
// In 8px cells on the UI's own margin. The content gate holds every quote to a text that WRAPS
// inside them.
constexpr int kCryptogramCols = 26;
constexpr int kCryptogramRows = 5;

// Larger than any text that wraps, so reset() never refuses a quote the gate allowed. The extra
// kCryptogramRows is the spaces a wrap swallows.
constexpr int kCryptogramMaxChars = kCryptogramRows * kCryptogramCols + kCryptogramRows;

// Letters open at the start, at the least.
constexpr int kCryptogramMinReveal = 3;

// col() for the space that became a line break. It has a row, and nothing draws it.
constexpr uint8_t kCryptogramHiddenCol = 0xFF;

// All the save keeps about a quote. Losing a board eases it, so how often it was lost and whether
// it was won are ONE axis. Nothing sits below Easy: the next rung would open the whole board.
enum class CryptogramTier : uint8_t { Hard = 0, Medium = 1, Easy = 2, Solved = 3 };

// What reset() takes. A Solved quote replays at Hard, since only the puzzle is left to play for.
constexpr int cryptogramExtraReveals(CryptogramTier t) {
    switch (t) {
        case CryptogramTier::Medium: return 1;
        case CryptogramTier::Easy:   return 3;
        case CryptogramTier::Hard:
        case CryptogramTier::Solved: break;
    }
    return 0;
}

constexpr const char* cryptogramTierName(CryptogramTier t) {
    switch (t) {
        case CryptogramTier::Medium: return "MEDIUM";
        case CryptogramTier::Easy:   return "EASY";
        case CryptogramTier::Solved: return "SOLVED";
        case CryptogramTier::Hard:   break;
    }
    return "HARD";
}

class Cryptogram {
  public:
    enum class State : uint8_t {
        Running,
        Solved,   // every letter opened without a miss: the run's whole prize
        Failed,   // one wrong placement, which is all it takes
    };

    // Which half of the pick the buttons drive (CryptogramScreen::onButton).
    enum class Stage : uint8_t {
        PickLetter,   // A/C walk the pool, B takes the focused letter
        PickCell,     // A/C walk the closed cells, B places, A+C hands the letter back
    };

    // Load `text` and open the starting letters. False, with the board empty and Failed, when it
    // does not fit: the content gate asks, and no caller at runtime has to.
    bool reset(const char* text, int extraReveals);

    State state() const { return state_; }
    bool running() const { return state_ == State::Running; }
    bool solved() const { return state_ == State::Solved; }
    bool failed() const { return !running() && !solved(); }
    Stage stage() const { return stage_; }

    // --- The text ----------------------------------------------------------
    int length() const { return len_; }
    // The answer, open or not. A SCREEN asks isOpen(i) first.
    char at(int i) const { return isIndex(i, len_) ? text_[i] : '\0'; }
    int row(int i) const { return isIndex(i, len_) ? rows_[i] : 0; }
    uint8_t col(int i) const {
        return isIndex(i, len_) ? cols_[i] : kCryptogramHiddenCol;
    }
    int rowCount() const { return rowCount_; }

    static bool isLetter(char c) { return c >= 'A' && c <= 'Z'; }
    // Punctuation, digits and spaces are never hidden: they give the quote its shape.
    bool isOpen(int i) const {
        const char c = at(i);
        return !isLetter(c) || letterOpen_[c - 'A'];
    }
    int cellsLeft() const;

    // --- The pool ----------------------------------------------------------
    // Alphabetical, and only the letters still owed.
    int poolSize() const { return poolSize_; }
    char poolLetter(int i) const {
        return isIndex(i, poolSize_) ? pool_[i] : '\0';
    }
    int poolCursor() const { return poolCursor_; }

    // --- The cell cursor ---------------------------------------------------
    // Only ever on a closed letter cell.
    int cellCursor() const { return cellCursor_; }

    // --- Play --------------------------------------------------------------
    // Both cursors run BOTH WAYS: with thirty-odd closed cells, overshooting by one would cost a
    // full lap. That leaves no button to put a letter back, so it is the A+C chord.
    void cycle();       // A: next pool letter, or next closed cell
    void cycleBack();   // C: the same, backwards
    void accept();      // B: take the letter, or place it (which decides the run)
    void dropLetter();  // A+C: hand the letter back; inert in PickLetter

    // --- The verdict -------------------------------------------------------
    // The letter that was wrong and where it went, or '\0' and -1.
    char wrongLetter() const { return wrongLetter_; }
    int wrongCell() const { return wrongCell_; }

    // What the PLAYER opened, and what was left to them: the arcade's partial credit. The starting
    // letters are in neither.
    int score() const { return playerOpens_; }
    int maxScore() const { return toOpen_; }

  private:
    // The characters from `from` on that are spaces, or not, as that one is.
    int runLength(int from) const;
    void layout();
    void openLetter(char c);
    void rebuildPool();
    int firstClosedCell() const;   // where the cell cursor parks; 0 if nothing is closed
    void step(int dir);            // one move of the live cursor; dir is +1 or -1
    // Always at least one short of the whole quote.
    static int openingReveals(int distinct, int extra);

    char text_[kCryptogramMaxChars + 1] = {0};
    uint8_t rows_[kCryptogramMaxChars] = {0};
    uint8_t cols_[kCryptogramMaxChars] = {0};
    int len_ = 0;
    int rowCount_ = 0;

    bool letterOpen_[26] = {false};
    char pool_[26] = {0};
    int poolSize_ = 0;
    int poolCursor_ = 0;
    int cellCursor_ = 0;

    int toOpen_ = 0;       // letters left to the player at reset
    int playerOpens_ = 0;  // ...and how many of them they have opened

    State state_ = State::Running;
    Stage stage_ = Stage::PickLetter;
    char wrongLetter_ = '\0';
    int wrongCell_ = -1;
};

}  // namespace mal
