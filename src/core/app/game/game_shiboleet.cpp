#include "core/app/game.h"

#include "tunables.h"
#include "core/content/areas/area_defs.h"
#include "core/model/cant.h"
#include "core/model/shiboleet_meeting.h"
#include "core/model/boss_roster.h"
#include "core/model/combat_enemy.h"
#include "core/model/enemy_scaling.h"
#include "core/ui/combat_stage.h"       // kSwarmSeatW/H
#include "core/ui/shiboleet_screen.h"   // kGuardianCellW/H

// game_shiboleet.cpp: THE SHIBOLEET, what a meeting with a guardian pays and costs.
//
// A meeting is a HAIL, then a riddle if the guardian chose to ask one, then a VERDICT that says
// what it came to and what happens next. How it goes is ShiboleetMeeting's
// (core/model/shiboleet_meeting.h), the tongue is core/model/cant.h, the riddles are
// core/content/content_riddles.h, and the pages are ShiboleetScreen.
//
// A right answer always pays in mood. A SIGIL also costs a captured handshake, so the radio paces
// the Cant and a player without one still earns the rest.

namespace mal {

void Game::startShiboleet() {
    shib_.begin(rng_, player_.op.cant.sigils, walk_.sector, walk_.steps);
    shib_.flock.reset(kGuardianSwarmMarks, kGuardianCellW, kGuardianCellH);

    show(Nav::ShiboleetHail);
}

namespace {
// The swarm is a fight's second Health readout. By how much is left and not by the last blow,
// which either fighter may have struck: a mood on that would flicker with the exchange.
FlockMood fightingMood(const Fight& fight) {
    if (fight.over()) return fight.won() ? FlockMood::Scattering : FlockMood::Watching;
    const int max = fight.combat.enemy().maxHealth;
    const int pct = max > 0 ? fight.combat.enemy().health * 100 / max : 100;
    if (pct <= kGuardianSwarmFailingPct) return FlockMood::Withdrawn;
    if (pct <= kGuardianSwarmPressedPct) return FlockMood::Agitated;
    return FlockMood::Watching;
}
}  // namespace

FlockMood Game::guardianFlockMood() const {
    if (nav_ == Nav::ShiboleetHail) return FlockMood::Watching;
    if (nav_ == Nav::Combat) return fightingMood(fight_);
    switch (shib_.outcome()) {
        case GuardianOutcome::Pleased:    return FlockMood::Pleased;
        case GuardianOutcome::Displeased: return FlockMood::Agitated;
        case GuardianOutcome::Affront:    return FlockMood::Withdrawn;
        case GuardianOutcome::Boon:       return FlockMood::Open;
    }
    return FlockMood::Watching;
}

void Game::openShiboleetWelcome() {
    switch (shib_.welcome) {
        case ShiboleetWelcome::Affront:
            // Nothing moved, so the ledger gives the reason: this happens to a pet that reads
            // little of the Cant.
            shib_.setLedger("YOU READ %d OF %d SIGILS", sigilsKnown(), kCantSigils);
            shib_.say("IT SETTLES THIS ITSELF");
            show(Nav::ShiboleetVerdict);
            return;
        case ShiboleetWelcome::Boon:
            grantBoon();
            show(Nav::ShiboleetVerdict);
            return;
        case ShiboleetWelcome::Riddle:
            shiboleet_.open();
            show(Nav::Shiboleet);
            return;
    }
}

void Game::answerShiboleet(int row) {
    settleShiboleet(row == shib_.trueRow() ? ShiboleetReply::Answered : ShiboleetReply::Wrong);
}

void Game::settleShiboleet(ShiboleetReply reply) {
    shib_.reply = reply;
    if (reply == ShiboleetReply::Answered) {
        movePetMood(kShiboleetWinHappy, -kShiboleetWinFragCut);
        if (buySigil())
            shib_.say("LEARNED A SIGIL - %d/%d", sigilsKnown(), kCantSigils);
        else if (sigilsKnown() >= kCantSigils)
            shib_.say("SPEAKS THE WHOLE CANT");
        else
            shib_.say("ANSWERED - NEEDS A SHAKE");
    } else {
        // Silence costs what a wrong answer does; only the line says which it was.
        movePetMood(-kShiboleetLoseHappy, kShiboleetLoseFrag);
        shib_.say(reply == ShiboleetReply::Wrong ? "YOU ANSWERED WRONG" : "YOU SAID NOTHING");
    }
    markSaveDirty();
    show(Nav::ShiboleetVerdict);
}

void Game::finishShiboleet() {
    if (shib_.verdictFights()) { startGuardianCombat(); return; }
    walk_.say("%s", shib_.flavor);
    returnToExplore();
}

bool Game::buySigil() {
    if (sigilsKnown() >= kCantSigils || player_.op.cant.shakesUnspent() <= 0) return false;
    ++player_.op.cant.shakesSpent;
    player_.op.cant.learnNextSigil();
    log_.push(LogEventType::ItemGained, "LEARNED A SIGIL");
    return true;
}

int Game::movePetMood(int happy, int frag) {
    PetModel& pet = player_.pet.model;
    const int happyBefore = pet.happiness();
    const int fragBefore = pet.fragmentation();
    pet.setHappiness(happyBefore + happy);
    pet.setFragmentation(fragBefore + frag);
    const int fragMoved = pet.fragmentation() - fragBefore;
    shib_.setLedger("%+d HAPPY  %+d FRAG", pet.happiness() - happyBefore, fragMoved);
    return fragMoved;
}

void Game::grantBoon() {
    if (rollD100() < kShiboleetBoonEscortPct) {
        walk_.escortBattles = kShiboleetEscortBattles;
        shib_.say("ESCORTED X%d", kShiboleetEscortBattles);
        shib_.setLedger("%d BATTLES AT YOUR SIDE", kShiboleetEscortBattles);
    } else {
        const int frag = movePetMood(kShiboleetBoonHappy, -kShiboleetBoonFragCut);
        shib_.say("A QUIET WORD (%+d FRAG)", frag);
    }
    markSaveDirty();
}

void Game::startGuardianCombat() {
    // The same flock, in the fighter's seat: a flock knows only its box's size.
    shib_.flock.reset(kGuardianSwarmMarks, kSwarmSeatW, kSwarmSeatH);
    // An ordinary wild fight in every way but the enemy, so a loss ends the walk.
    CombatEnemy guardian = guardianEnemy(walk_.sector, walk_.sub);
    applyLevelBand(guardian, player_.pet.level, nullptr);
    startWildCombat(guardian);
}

}  // namespace mal
