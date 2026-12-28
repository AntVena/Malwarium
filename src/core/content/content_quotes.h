// content_quotes.h: the DECRYPTOGRAM's quotes. The board's rules are core/model/cryptogram.h.
// ADDING ONE IS ONE ROW:
//
//     {35, "TALK IS CHEAP. SHOW ME THE CODE.", "LINUS TORVALDS"},
//
// The gate (test_cryptogram.cpp) checks that it WRAPS into the board, which a character count
// cannot tell you, and that it is plain ASCII: curly quotes and dashes have no glyph.
//
// WIRE NUMBERS. The save keeps a quote's state by `wire`, so rows may move or go. **Assign the next
// unused number and never reuse or renumber one**, a retired quote's included.
//
// The starting rows come from the CC0 "Awesome IT Quotes" collection
// (github.com/victorlaerte/awesome-it-quotes).
#pragma once

#include <cstdint>

namespace mal {

// What a solved board pays besides Bits.
struct QuoteReward {
    enum class Kind : uint8_t {
        None = 0,
        RigGrant,   // +magnitude levels on the Rig Shop row `id`, free (game_rig_shop.h)
        Recipe,     // the MERGE HUB recipe that COOKS item `id` (magnitude unused):
                    // named by the dish, because that is what the board prints and what
                    // the player is actually winning
    };
    Kind kind = Kind::None;
    int magnitude = 0;
    const char* id = nullptr;
};

struct QuoteDef {
    // Never reused, never renumbered.
    int wire;
    const char* text;
    // Shown once solved, never guessed: it is the reward for finishing.
    const char* attribution;
    // An `ach::` id that must be EARNED before the quote is offered (Operator::quoteOffered), or
    // null.
    const char* requiresAch = nullptr;
};

// In wire numbers, and every save carries all of it. Raise it in multiples of 4: the array is
// length-prefixed, so both older and newer builds read the other's.
inline constexpr int kQuoteWireCap = 512;
inline constexpr int kQuoteStateBytes = kQuoteWireCap / 4;

// --- What a board pays -------------------------------------------------------
// The same for every quote. If one ever wants its own prize, QuoteDef grows an optional reward and
// these resolve it.
inline constexpr int kQuoteWinBits = 256;

// THE PRIZE LADDER: the dishes whose MERGE HUB recipes a first solve hands over, in order. A recipe
// is the one thing Bits cannot buy.
// A solve pays the first one the operator cannot cook, skipping any the kitchen is not ready for
// (Game::recipeGrantable), so the order is the kitchen's difficulty curve. The six EPIC dishes,
// which upgrade a pet for good, are SPREAD about fifteen rungs apart: what keeps someone solving is
// a real prize a handful of quotes away.
// When the recipes run out it falls back to Bandwidth, the one Rig Shop row with no cap, so the
// last quote cannot pay nothing.
const char* const* quotePrizeLadder();
int quotePrizeLadderCount();
QuoteReward quoteFallbackReward();

// Replaying a solved quote from the VAULT. The arcade prices its own (kArcadePlayBits).
inline constexpr int kQuoteReplayBits = 48;

// Solved before the arcade offers the cabinet, which replays them.
inline constexpr int kQuoteArcadeUnlockWins = 8;

const QuoteDef* quotes();
int quoteCount();

}  // namespace mal
