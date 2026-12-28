// arcade_run.h: one cabinet run in GAMES, a run (CONTRIBUTING, "Where state lives"): from START
// until its minigame reports a finish to the till (Game::finishArcadeRun). The board is its own
// engine; this is which cabinet, and the dial. Never saved: only the tallies are.
#pragma once

#include "core/content/content_arcade.h"
#include "tunables.h"

namespace mal {

// One cabinet's lifetime record.
struct ArcadeTally {
    int plays = 0;
    int wins = 0;
    int best = 0;                    // high score; 0 for a cabinet that keeps none
};

// For the payout screen: the till has paid it by the time the player reads it, and the minigame's
// own state may already be gone.
struct ArcadeResult {
    int cabinet = 0;      // roster index (content_arcade.h's order)
    bool won = false;
    int score = 0;
    int scoreMax = 0;     // 0 = a win-or-lose cabinet, with no score to show
    int bits = 0;         // what the run actually paid
    // This run SET the cabinet's best.
    bool newBest = false;
};

struct ArcadeRun {
    int cabinet = 0;      // roster index of what is running
    ArcadeDifficulty difficulty = ArcadeDifficulty::Medium;

    static ArcadeRun started(int cabinet, ArcadeDifficulty difficulty) {
        ArcadeRun r;
        r.cabinet = cabinet;
        r.difficulty = difficulty;
        return r;
    }

    // The flat half is for finishing at all. The skill half is a share of the ceiling, or all or
    // nothing where there is none, and clamped since a score may pass its advertised max. The best
    // is not: on an endless cabinet that number IS the game.
    ArcadeResult settled(bool won, int score, int scoreMax, int best) const {
        int bonus = 0;
        if (scoreMax > 0) {
            bonus = kArcadeScoreBits * score / scoreMax;
            if (bonus > kArcadeScoreBits) bonus = kArcadeScoreBits;
            if (bonus < 0) bonus = 0;
        } else if (won) {
            bonus = kArcadeScoreBits;
        }
        ArcadeResult r;
        r.cabinet = cabinet;
        r.won = won;
        r.score = score;
        r.scoreMax = scoreMax;
        r.bits = kArcadePlayBits + bonus;
        r.newBest = score > best && scoreMax > 0;
        return r;
    }
};

}  // namespace mal
