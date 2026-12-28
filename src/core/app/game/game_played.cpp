#include "core/app/game.h"

#include <algorithm>

#include "tunables.h"
#include "core/ui/play_hud.h"

// game_played.cpp: between a played minigame and whoever pays for it. A game that MAINT or a GAMES
// cabinet can play starts and ends here, and reports one PlayOutcome; the context decides what that
// buys. Which game backs which MAINT process is content (content_arcade.h).

namespace mal {

bool Game::beginPlayedGame(ArcadeGameKind g) {
    switch (g) {
        case ArcadeGameKind::Stacker: beginStackerBoard(); return true;
        case ArcadeGameKind::Fragger: beginFraggerRun(); return true;
        // The hatch games settle against an egg's clock, which a MAINT process has not got.
        case ArcadeGameKind::Clutch:
        case ArcadeGameKind::Isolation:
        case ArcadeGameKind::Decryption:
        case ArcadeGameKind::Cryptogram:
        case ArcadeGameKind::Chroma:
            return false;
    }
    return false;
}

void Game::finishMaintBoard() {
    if (maintPlayedGame(maint_->kind) == ArcadeGameKind::Fragger) finishFragger();
    else finishStacker();
}

void Game::settlePlayedRun(const PlayOutcome& o) {
    if (inArcadeRun()) {
        finishArcadeRun(o.won, o.score, o.scoreMax);
        return;
    }
    settleMaintPlay(o);
}

int Game::playedFragWorth(int units) const {
    const int worth = units * kPlayFragPerUnit * arcadeRewardMult(runDifficulty());
    const int left = player_.pet.model.fragmentation();
    return std::min({worth, left, maint_->kind == MaintKind::Av ? kAvReduction : left});
}

int Game::playedBitsWorth(int bitsUnits) const {
    if (maint_->kind != MaintKind::Defrag) return 0;
    return bitsUnits * kPlayBitsPerUnit * arcadeRewardMult(runDifficulty());
}

PlayHud Game::playHud(const PlayOutcome& sofar) const {
    PlayHud h;
    h.arcade = inArcadeRun();
    if (inArcadeRun()) {
        h.title = arcadeGames()[arcade_->cabinet].displayName;
        h.score = sofar.score;
        h.scoreMax = sofar.scoreMax;
        return h;
    }
    // Neither context: a played board is only ever opened by a cabinet or a MAINT run.
    if (!maint_) return h;
    const MaintKind kind = maint_->kind;
    h.title = kind == MaintKind::Defrag ? "DEFRAGMENTING" : "SCANNING";
    h.fragOff = playedFragWorth(sofar.units);
    h.fragNow = player_.pet.model.fragmentation() - h.fragOff;
    h.bits = playedBitsWorth(sofar.bitsUnits);
    // The Bits readout only where Bits can be earned: a DEFRAG, by a game with a Bits unit.
    const ArcadeGameDef* g = arcadeGameByKind(maintPlayedGame(kind));
    h.paysBits = kind == MaintKind::Defrag && g && g->bitsUnitName;
    return h;
}

void Game::settleMaintPlay(const PlayOutcome& o) {
    // A played run cannot FAIL, only be worth less, so none of resolveMaint()'s penalties apply.
    // DEFRAG pays by the unit, in Fragmentation while there is any and in Bits either way. AV is a
    // scan: a WIN is a full one, and short of that it pays by the unit and cleans no process.
    MaintRun& run = *maint_;
    const int fragBefore = player_.pet.model.fragmentation();
    if (run.kind == MaintKind::Av && o.won) {
        run.bitsEarned = 0;
        player_.pet.model.applyAntivirus();
        run.success = true;
    } else {
        run.bitsEarned = playedBitsWorth(o.bitsUnits);
        player_.pet.model.applyPlayedDefrag(playedFragWorth(o.units));
        player_.op.bits += run.bitsEarned;
        run.success = run.kind == MaintKind::Defrag &&
                      player_.pet.model.fragmentation() == 0;
    }
    run.fragRemoved = fragBefore - player_.pet.model.fragmentation();
    if (run.kind == MaintKind::Defrag && run.fragRemoved > 0) ++player_.pet.defragCount;
    markSaveDirty();
    run.beat = kProcessBeats;
    run.resolved = true;
    show(Nav::Process);
}

}  // namespace mal
