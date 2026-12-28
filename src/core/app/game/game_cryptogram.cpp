#include "core/app/game.h"

#include "core/content/content_quotes.h"
#include "core/content/content_recipes.h"   // kMergeRecipes: the prize ladder names a recipe
#include "core/model/lcg.h"

// game_cryptogram.cpp: THE DECRYPTOGRAM, which quote comes up and what cracking it pays.
//
// A found ticket buys one board. Finish it without a wrong letter and it pays; one wrong letter
// and the ticket is gone. The quote remembers: each loss opens it a rung easier, down to Easy, so
// one that keeps winning is cracked in the end. The rules are core/model/cryptogram.h.

namespace mal {

bool Game::quoteEligible(int i, QuotePick pick) const {
    const QuoteDef& q = quotes()[i];
    // In every mode: the arcade may not replay what the player has not earned.
    if (q.requiresAch && !hasAchievement(q.requiresAch)) return false;
    const bool solved = player_.op.tallies.quoteTier(i) == CryptogramTier::Solved;
    switch (pick) {
        case QuotePick::Unsolved:   return !solved;
        case QuotePick::SolvedOnly: return solved;
        case QuotePick::Any:        break;
    }
    return true;
}

bool Game::quotesLeftToWin() const {
    for (int i = 0; i < quoteCount(); ++i)
        if (quoteEligible(i, QuotePick::Unsolved)) return true;
    return false;
}

int Game::pickQuote(QuotePick pick) {
    int n = 0;
    for (int i = 0; i < quoteCount(); ++i)
        if (quoteEligible(i, pick)) ++n;
    if (n == 0) return -1;
    lcgAdvance(rng_);
    int nth = static_cast<int>((rng_ >> 16) % static_cast<uint32_t>(n));
    for (int i = 0; i < quoteCount(); ++i) {
        if (!quoteEligible(i, pick)) continue;
        if (nth-- == 0) return i;
    }
    return -1;
}

QuoteReward Game::quoteFirstSolvePrize() const {
    // The first dish on the ladder the operator is ready to be taught. One passed over comes back
    // on a later board.
    const char* const* ladder = quotePrizeLadder();
    for (int i = 0; i < quotePrizeLadderCount(); ++i) {
        if (recipeGrantable(recipeIndexByOutput(ladder[i])))
            return {QuoteReward::Kind::Recipe, 0, ladder[i]};
    }
    // Bandwidth is uncapped, so there is always this.
    return quoteFallbackReward();
}

void Game::startCryptogram(int quote, int extraReveals) {
    // The stake is fixed now, so the board can say what the next letter risks. The arcade's till
    // prices its own run.
    const bool firstSolve = !inArcadeRun() &&
        player_.op.tallies.quoteTier(quote) != CryptogramTier::Solved;
    cryptogramRun_ = CryptogramRun::started(
        quote, inArcadeRun() ? 0 : (firstSolve ? kQuoteWinBits : kQuoteReplayBits),
        firstSolve ? quoteFirstSolvePrize() : QuoteReward{});
    // Every quote fits a board, which a gate holds them to.
    cryptogramRun_->board.reset(quotes()[quote].text, extraReveals);
    openBoard(Nav::Cryptogram);
}

void Game::settleCryptogram() {
    // The arcade's till pays, and a solved quote has no rung to move.
    if (inArcadeRun()) return;
    const int quote = cryptogramRun_->quote;

    const CryptogramTier before = player_.op.tallies.quoteTier(quote);
    if (cryptogramRun_->board.solved()) {
        setQuoteTier(quote, CryptogramTier::Solved);
        applyQuoteReward();
    } else if (before == CryptogramTier::Hard) {
        setQuoteTier(quote, CryptogramTier::Medium);
    } else if (before == CryptogramTier::Medium) {
        setQuoteTier(quote, CryptogramTier::Easy);
    }
    markSaveDirty();
}

void Game::applyQuoteReward() {
    const QuoteReward& prize = cryptogramRun_->prize;
    player_.op.bits += cryptogramRun_->prizeBits;
    switch (prize.kind) {
        case QuoteReward::Kind::RigGrant:
            grantRigLevel(rigRowIndexById(prize.id), prize.magnitude);
            break;
        case QuoteReward::Kind::Recipe:
            grantRecipe(recipeIndexByOutput(prize.id));
            break;
        case QuoteReward::Kind::None:
            break;
    }
    log_.push(LogEventType::ItemGained, "CRACKED A QUOTE");
}

void Game::finishCryptogram() {
    const Cryptogram& b = cryptogramRun_->board;
    const bool solved = b.solved();
    const int score = b.score(), maxScore = b.maxScore();
    cryptogramRun_.reset();
    if (inArcadeRun()) {
        finishArcadeRun(solved, score, maxScore);
        return;
    }
    // The VAULT it was cashed at, which shows whether there is another.
    show(Nav::Submenu);
}

// The prize in words. Here, because the screens know neither the rig rows nor the recipes.
const char* Game::cryptogramPrizeLabel() const {
    if (!cryptogramRun_) return nullptr;
    const QuoteReward& prize = cryptogramRun_->prize;
    switch (prize.kind) {
        case QuoteReward::Kind::RigGrant:
            return kRigUpgrades[rigRowIndexById(prize.id)].displayName;
        case QuoteReward::Kind::Recipe:
            return kMergeRecipes[recipeIndexByOutput(prize.id)].displayName;
        case QuoteReward::Kind::None:
            break;
    }
    return nullptr;
}

}  // namespace mal
