#include "core/content/content_backgrounds.h"   // the arena pays a place per bracket rung
#include "core/app/game.h"

#include <cstdio>
#include <cstring>

#include "core/content/content_tournament.h"
#include "core/model/tournament.h"
#include "core/ui/prose_page.h"
#include "core/model/lcg.h"

// game_tourney.cpp (ROCK THE DOCK): eight operators, one bracket, in The Pirate Bayou.
//
// Everywhere else the ladder points the pet at a malbeast. Here it points it at
// PETWARE: a rolled creature off the same roster the player hatches from, at a rolled
// level up to the arena's cap, carrying a real move kit, real mods, the per-level stat
// points a raise would have bought it, and an Exploit it will fire on its own. So the
// arena is where a loadout is tested against the whole shape of the game rather than
// against one sector's difficulty rung, which is the only reason it exists.
//
// THE SEED IS THE RUN. Every entrant is derived from (seed, slot) rather than stored
// (core/model/tournament.h), so this unit persists four bytes plus a survivor bitmask
// and a verdict. Resuming after a reboot rebuilds the identical field.
//
// THE OTHER MATCHES ARE REALLY FOUGHT. When a round opens, the pairings the operator
// is not in are stepped headlessly through the same Combat the screen drives (same
// kits, same Exploits, same maths), and only the winner comes back. Nobody watches
// them, but the bracket that arrives at the final was climbed rather than sorted.
//
// STAKES: none, until the whole thing is taken. A bout is Safe (a loss costs no
// Fragmentation and spends no Bandwidth), and a won bout pays only the next bout. Only
// the TITLE pays, once, in one lump. That is what keeps the Dock a place to practise
// tactics instead of the fastest Bits in the game, and it is why a loss ends the run
// outright: the run is the stake.
//
// ONE SCREEN, THREE READS (TourneyView). The BRACKET is the field; hold-B opens the
// focused entrant's SCOUT sheet, and the chord opens the BRIEFING. Both readers flow
// through core/ui/prose_page.h, and the scout sheet is STAT's LOADOUT page pointed
// at another pet, so an opponent's kit reads exactly like the operator's own.
//
// This unit is the RUN. The screen over it is ArenaScreen (game/arena_screen.h).

namespace mal {

void Game::openTourney() {
    // A run in play RESUMES exactly as it stood; otherwise draw a fresh bracket.
    // Only the seed is rolled; the eight entrants follow from it.
    if (!tourney_) {
        tourney_ = TourneyRun::drawn(registry_, lcgAdvance(rng_));
        char entered[28];
        std::snprintf(entered, sizeof(entered), "ENTERED %s", kTourneyName);
        log_.push(LogEventType::CombatWon, entered);
        markSaveDirty();
    }
    arena_.open(tourney_->playerSlot());
    // The opponent is reseated on every entry rather than persisted: it is derivable,
    // and a resumed run must not be able to disagree with the bracket it came back to.
    tourney_->seatOpponent(registry_);
    show(Nav::Tourney);
}

void Game::startTourneyMatch() {
    if (!player_.pet.creature || !tourney_ || tourney_->opponentSlot() < 0) return;
    const TourneyRun& run = *tourney_;
    Combatant p = buildPlayerCombatant();
    // With no stakes there is no death to prevent, so a Rare item's shield is not
    // spent here. PRACTISE does the same.
    p.itemShield = false;
    Combatant e = makeTourneyCombatant(registry_, run.opponent);
    // Facing a real species counts as seeing it, as in a duel. The arena is the
    // other place an unraised creature appears.
    markCreatureSeen(run.opponent.spec.creatureId);
    // The arena is the other place the operator's own species can walk on opposite them,
    // so it fires the mirror on the same terms the duel does.
    noteMirrorMatch(run.opponent.spec.creatureId);
    // The operator's own Exploit allowance is the normal one. THIS is the difference
    // from a linked duel, which grants zero: there, opening the picker would pause a
    // fight the other device is still stepping. Here both fighters are local, so the
    // arena is the only full-kit pet-vs-pet fight with Exploits on both sides.
    openFight(FightCaller::Tourney, p, e,
              {Combat::Stakes::Safe,
               tourneyMatchSeed(run.seed, run.round,
                                tourneyBlockStart(run.playerSlot(), run.round))});
    playSound(Sound::CombatStart);
}

void Game::finishTourneyMatch() {
    settleTourneyBout(fight_.combat.outcome() == Combat::Outcome::Win);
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
    // The one payout the arena makes, and it makes it once. Bits and XP run through the
    // same Scraping Cluster / Well-Fed bonuses every other combat reward does, so the
    // upgrades an operator bought still apply here; the mod is drawn from The Pirate
    // Bayou's own pool, because that is the water the arena is held in.
    player_.op.bits += applyCombatBitsBonus(kTourneyWinBits);
    addFightXp(applyCombatXpBonus(kTourneyWinXp));
    if (const char* id = rollAreaModId(kTourneyAreaIndex)) grantMod(id);
    ++player_.op.tallies.tourneyWins;
    // ...and the rung this win lands on pays a BACKGROUND, if one is authored for it.
    // Read off the table rather than spelled out here, so adding a third arena prize is
    // a row rather than an edit to the purse.
    for (const BackgroundDef& b : kBackgrounds)
        if (b.source == BackgroundSource::Bracket && b.rung == player_.op.tallies.tourneyWins)
            announceBackground(b.scene);
    // The two rows that describe what the bracket was taken WITH, which the tally above
    // cannot say.
    //
    // UNDERDOG: the final was won against an entrant rolled ABOVE the operator's own
    // level. Strictly above: matching the band is the expected fight, and the arena
    // draws levels uniformly, so this is a genuine draw of the short straw rather than
    // a rung that always lands on the third win.
    if (finalistLevel > player_.pet.level) unlockAchievement(ach::kDockUnderdog);
    // PUNCHING UP: the whole bracket taken by a pet that never reached Daemon. The
    // entrants' stage follows their rolled level (kTourneyScriptLevel /
    // kTourneyDaemonLevel), so the top of a bracket is Daemon country; arriving there
    // as a Process or a Script is the operator's kit doing the work, not their stage.
    if (player_.pet.creature && player_.pet.creature->stage != Stage::Daemon)
        unlockAchievement(ach::kDockPunchingUp);
    char took[28];
    std::snprintf(took, sizeof(took), "TOOK %s", kTourneyName);
    log_.push(LogEventType::CombatWon, took);
    markSaveDirty();
}

void Game::leaveArena() {
    // Leaving does NOT forfeit: the run is persisted, and the EXPL row says IN PLAY
    // until it is finished. A bracket is a commitment of attention, not of one sitting.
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
