// game_deadlines.cpp: what ends or starts because time ran out (Game::tickLifecycle). The pages
// that turn themselves, death, evolution and the Lockout, the autosave, and the idle timer
// that closes the menus.
#include "core/app/game.h"

#include "tunables.h"

namespace mal {

// The deadlines that end things, ordered by modal priority (CSF > Lockout > Evolution); each
// gate is written so the one above it wins outright.
bool Game::tickLifecycle() {
    bool changed = tickReaders();
    changed = tickDying() || changed;
    changed = tickPetMilestones() || changed;
    changed = tickLockout() || changed;
    tickAutosave();
    return changed;
}

// The pages that turn or close themselves when nobody presses.
bool Game::tickReaders() {
    bool changed = false;
    if (nav_ == Nav::PostEncounter && !fight_.result.readout.pending(nowMs_)) {
        dismissPostEncounter();
        changed = true;
    }

    // A chapter can fire on a hands-off walk, which a page waiting for a thumb would stop dead.
    if (nav_ == Nav::Story && story_ && !story_->turnsOver.pending(nowMs_)) {
        turnStoryPage();
        changed = true;
    }
    return changed;
}

// Critical System Failure: the only death. Dropping below 5/5 inside the window recovers the
// pet. Only the window's transitions mark the save: marking every tick would write flash for
// half an hour, and the periodic autosave is close enough.
bool Game::tickDying() {
    if (!player_.pet.creature || nav_ == Nav::ModalCSF) return false;
    const DyingWindow::Step step =
        player_.pet.dying.tick(player_.pet.model.careBranch() == CareBranch::Dying, nowMs_);
    if (step.saveNow) markSaveDirty();
    if (step.alert) playSound(Sound::Failing);
    if (step.expired) fireCSF();
    return step.expired;
}

// What an egg or a pet at rest is due.
bool Game::tickPetMilestones() {
    bool changed = false;
    if (nav_ == Nav::Idle && player_.pet.readyToEvolve(registry_, nowMs_)) {
        fireEvolution();
        changed = true;
    }

    // The only stretch of a pet's life the Boot Accelerator does anything (game_offer.cpp).
    if (nav_ == Nav::Idle && player_.pet.inEggPhase() && !player_.pet.eggOfferMade) {
        openItemOffer();
        changed = true;
    }
    return changed;
}

bool Game::tickLockout() {
    bool changed = false;
    // Waiting for a screen loses nothing: the crisis's own deadline starts when it fires.
    if (player_.pet.creature && !player_.pet.armed.lockoutActive &&
        screenRow(nav_).crisis == LockoutCrisis::Fires && player_.pet.model.isStarving()) {
        fireLockout();
        changed = true;
    }
    // Wherever the player is, ITEMS opened from the modal included.
    if (player_.pet.armed.lockoutActive && lockoutMsLeft() == 0) {
        expireLockout();
        changed = true;
    }
    // Off the modal, a list entered from it is the one that is up: a Lockout leaves only for
    // that list or by ending.
    const bool answering = nav_ != Nav::ModalLockout && items_.from() == ItemUseFrom::Lockout;
    if (player_.pet.armed.lockoutActive && !player_.pet.armed.lockoutReminded && !answering &&
        lockoutMsLeft() <= kLockoutReminderMs) {
        player_.pet.armed.lockoutReminded = true;
        playSound(Sound::Lockout);
    }
    return changed;
}

void Game::tickAutosave() {
    if (save_.due(nowMs_)) persistSave();
}

// A's list repeat and C's step-back (game_listnav.cpp), then B's second actions (game_holds.cpp).
bool Game::tickHeldGestures() {
    const bool listMoved = tickListNav();
    return tickHoldB() || listMoved;
}

// How long the screen that is up is left alone (its row's MenuIdle).
MenuIdle Game::screenIdle() const {
    const MenuIdle idle = screenRow(nav_).idle;
    return idle == MenuIdle::BySlot ? slotIdle() : idle;
}

// The menu tree's two levels, answered by the entered slot. The Hacker face's radio screens
// linger: they are hands-off, and closing one powers the radio down before a sweep or a peer's
// beacon lands.
MenuIdle Game::slotIdle() const {
    if (nav_ == Nav::Submenu)
        return hackerPageUp(HackerSlotId::Crew) || hackerPageUp(HackerSlotId::Peers) ||
                       hackerPageUp(HackerSlotId::Link)
                   ? MenuIdle::Lingers
                   : MenuIdle::Collapses;
    return enteredId() == SubmenuId::Cfg ? cfg_.idle() : MenuIdle::Collapses;
}

// Collapses the menu tree to the habitat after a quiet spell whose length the screen decides.
// Last of tick()'s steps, because several before it re-stamp what counts as activity.
//
// A button that is merely down does not hold it: one lost release would pin the menu open, and
// every hold that lands re-stamps lastInputMs_ well inside the budget.
bool Game::tickIdleDefocus() {
    const MenuIdle idle = screenIdle();
    // Travel sleep's notice names the gesture that wakes the device, so it stays up until the
    // panel is off.
    const bool held = player_.pet.armed.lockoutActive || idle == MenuIdle::Holds ||
                      device_.travelSleepRequested();
    // An update job reports through the panel, so it needs the long budget wherever it is.
    const bool lingers = idle == MenuIdle::Lingers || netConnectWanted();
    const uint32_t defocusMs = lingers ? kRadioScreenDefocusMs : kAutoDefocusMs;
    if (held || nowMs_ - lastInputMs_ < defocusMs) return false;
    show(Nav::Idle);
    return true;
}

}  // namespace mal
