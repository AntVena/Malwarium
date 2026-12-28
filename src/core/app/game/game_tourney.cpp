#include "core/app/game.h"

#include <cstdio>
#include <cstring>

#include "core/content/content_backgrounds.h"
#include "core/content/content_tournament.h"
#include "core/model/tournament.h"
#include "core/ui/prose_page.h"
#include "core/model/lcg.h"

// game_tourney.cpp: ROCK THE DOCK, a bracket of eight operators in The Pirate Bayou.
//
// The rivals are petware off the player's own roster, with real kits and an Exploit each. Every one
// follows from the seed (core/model/tournament.h), so the save holds no field, and the bouts the
// player is not in are fought unseen through the same Combat.
//
// A bout costs nothing and pays nothing but the next. A loss ends the run, and only the title pays,
// so the Dock stays a place to practise and not the fastest Bits in the game.
//
// This is the RUN. The screen over it is ArenaScreen (game/arena_screen.h).

namespace mal {

void Game::openTourney() {
    if (!tourney_) {
        tourney_ = TourneyRun::drawn(registry_, lcgAdvance(rng_));
        char entered[28];
        std::snprintf(entered, sizeof(entered), "ENTERED %s", kTourneyName);
        log_.push(LogEventType::CombatWon, entered);
        markSaveDirty();
    }
    arena_.open(tourney_->playerSlot());
    tourney_->seatOpponent(registry_);
    show(Nav::Tourney);
}

void Game::startTourneyMatch() {
    if (!player_.pet.creature || !tourney_ || tourney_->opponentSlot() < 0) return;
    const TourneyRun& run = *tourney_;
    Combatant p = buildPlayerCombatant();
    p.itemShield = false;   // no stakes, so nothing to spend it on
    Combatant e = makeTourneyCombatant(registry_, run.opponent);
    // Meeting a species here counts the way it does in a duel.
    markCreatureSeen(run.opponent.spec.creatureId);
    noteMirrorMatch(run.opponent.spec.creatureId);
    // Unlike a duel, the picker may open: no other device is stepping this fight.
    openFight(FightCaller::Tourney, p, e,
              {Combat::Stakes::Safe,
               tourneyMatchSeed(run.seed, run.round,
                                tourneyBlockStart(run.playerSlot(), run.round))});
    playSound(Sound::CombatStart);
}

void Game::finishTourneyMatch() {
    settleTourneyBout(fight_.won());
    arena_.open(tourney_->playerSlot());
    show(Nav::Tourney);
    persistSave();
}

void Game::settleTourneyBout(bool won) {
    TourneyRun& run = *tourney_;
    const int rivalLevel = run.opponent.spec.level;
    char line[28];
    std::snprintf(line, sizeof(line), "%s %s", won ? "BEAT" : "OUT TO",
                  tourneyCard(run.seed, run.opponentSlot()).handle);
    log_.push(won ? LogEventType::CombatWon : LogEventType::CombatLost, line);
    run.settleBout(registry_, won);
    if (run.phase == TourneyPhase::Champion) awardTourneyPurse(rivalLevel);
}

void Game::awardTourneyPurse(int finalistLevel) {
    TourneyPurse purse;
    purse.bits = earnFightBits(kTourneyWinBits);
    purse.xp = addFightXp(kTourneyWinXp);
    purse.modKept = grantAreaMod(kTourneyAreaIndex);
    tourney_->purse = purse;
    ++player_.op.tallies.tourneyWins;
    for (const BackgroundDef& b : kBackgrounds)
        if (b.source == BackgroundSource::Bracket && b.rung == player_.op.tallies.tourneyWins)
            announceBackground(b.scene);
    if (finalistLevel > player_.pet.level) unlockAchievement(ach::kDockUnderdog);
    if (player_.pet.creature && player_.pet.creature->stage != Stage::Daemon)
        unlockAchievement(ach::kDockPunchingUp);
    char took[28];
    std::snprintf(took, sizeof(took), "TOOK %s", kTourneyName);
    log_.push(LogEventType::CombatWon, took);
    markSaveDirty();
}

void Game::leaveArena() {
    // The run is saved, and its EXPL row says IN PLAY: leaving forfeits nothing.
    show(Nav::Submenu);
    openExplList();
}

void Game::abandonArena() {
    tourney_.reset();
    markSaveDirty();
    leaveArena();
}

void Game::crownTourneyChampion() {
    while (tourney_->phase == TourneyPhase::Ready) settleTourneyBout(true);
    dirty_ = true;
}

void Game::eliminateFromTourney() {
    settleTourneyBout(false);
    dirty_ = true;
}

}  // namespace mal
