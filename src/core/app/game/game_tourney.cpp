#include "core/app/game.h"

#include <cstring>

#include "core/content/content_backgrounds.h"
#include "core/app/loot.h"
#include "core/content/content_tournament.h"
#include "core/model/move_learning.h"
#include "core/model/tournament.h"
#include "core/model/lcg.h"

// game_tourney.cpp: ROCK THE DOCK, a bracket of eight operators in The Pirate Bayou.
//
// The rivals are petware off the player's own roster, with real kits and an Exploit each. Every one
// follows from the seed (core/model/tournament.h), so the save holds no field, and the bouts the
// player is not in are fought unseen through the same Combat.
//
// A bout costs nothing. Reaching the final teaches a move, the title pays the purse, and a loss
// ends the run.
//
// This is the RUN. The screen over it is ArenaScreen (game/arena_screen.h).

namespace mal {

void Game::openTourney() {
    if (!tourney_) {
        tourney_ = TourneyRun::drawn(
            registry_, tourneySeedFor(lcgAdvance(rng_), weightClassFor(player_.pet.level)));
        log_.pushf(LogEventType::CombatWon, "ENTERED %s", kTourneyName);
        markSaveDirty();
    }
    arena_.open(tourney_->playerSlot());
    tourney_->seatOpponent(registry_);
    show(Nav::Tourney);
}

void Game::startTourneyMatch() {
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
    const TourneyFighter rival = run.opponent;   // settling the bout seats the next
    log_.pushf(won ? LogEventType::CombatWon : LogEventType::CombatLost, "%s %s",
               won ? "BEAT" : "OUT TO", tourneyCard(run.seed, run.opponentSlot()).handle);
    run.settleBout(registry_, won);
    if (won && run.round == kTourneyRounds - 1) learnTourneyMove();
    if (run.phase == TourneyPhase::Champion) awardTourneyPurse(rival);
}

void Game::learnTourneyMove() {
    std::vector<const MoveDef*> left;
    for (int i = 0; i < kTourneyMoveCount; ++i)
        if (const MoveDef* m = registry_.move(kTourneyMovePool[i]))
            if (canLearn(player_.pet, *m)) left.push_back(m);
    if (left.empty()) return;
    const MoveDef* m = left[(lcgAdvance(rng_) >> 16) % left.size()];
    player_.pet.moves.grant(m->id);
    tourney_->learnt = m;
    log_.pushf(LogEventType::ItemGained, "LEARNT %s", m->displayName);
}

void Game::awardTourneyPurse(const TourneyFighter& finalist) {
    TourneyPurse purse;
    purse.bits = earnFightBits(kTourneyWinBits);
    purse.xp = addFightXp(kTourneyWinXp);
    const char* mod = drawArenaMod(registry_, rng_);
    if (grantMod(mod)) purse.mod = registry_.mod(mod);
    tourney_->purse = purse;
    ++player_.op.tallies.tourneyWins;
    for (const BackgroundDef& b : kBackgrounds)
        if (b.source == BackgroundSource::Bracket && b.rung == player_.op.tallies.tourneyWins)
            announceBackground(b.scene);
    if (finalist.spec.level > player_.pet.level) unlockAchievement(ach::kDockUnderdog);
    const CreatureDef* own = player_.pet.creature;
    const CreatureDef* theirs = registry_.creature(finalist.spec.creatureId);
    if (own && theirs && theirs->stage == Stage::Daemon && own->stage != Stage::Daemon)
        unlockAchievement(ach::kDockPunchingUp);
    log_.pushf(LogEventType::CombatWon, "TOOK %s", kTourneyName);
}

void Game::leaveArena() {
    // The run is saved, and its EXPL row says which round: leaving forfeits nothing.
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
}

void Game::eliminateFromTourney() {
    settleTourneyBout(false);
}

}  // namespace mal
