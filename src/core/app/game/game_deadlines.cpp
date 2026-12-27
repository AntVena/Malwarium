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
    // Post-encounter status readout: a real-ms auto-dismiss window, like
    // kSdIconRevealMs. Informational only, so it times out on its own rather
    // than parking forever like a modal.
    if (nav_ == Nav::PostEncounter && !fight_.result.readout.pending(nowMs_)) {
        dismissPostEncounter();
        changed = true;
    }

    // A STORY panel turning itself over (kStoryPanelMs, the same real-ms shape as the
    // readout above). It is what lets a chapter fire on a HANDS-OFF walk: auto-progress
    // runs the ladder with nobody watching, so a reader that waited for a thumb would
    // stop an unattended device dead at the first area it reached. Every press re-arms
    // the clock (StoryRun::armPanel), so it only ever overtakes a page nobody is
    // reading, and the countdown rule above the hint band is what says so before it
    // happens.
    if (nav_ == Nav::Story && story_ && !story_->turnsOver.pending(nowMs_)) {
        turnStoryPage();
        changed = true;
    }
    return changed;
}

// Critical System Failure: the only death path, and the highest modal priority (CSF >
// Lockout > Evolution). Dropping below 5/5 inside the window recovers the pet (a
// Yubi-Cookie, a Daemon sold for a HOTFIX); once it runs out the pet is lost. The
// habitat's FAILING banner counts it down. Between the window's transitions the
// periodic autosave keeps the written figure close enough (a sixtieth of the window);
// marking dirty every tick would write flash every kSaveDebounceMs for half an hour.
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
    // Evolution boundary. Fires from rest once the time-in-stage + care gate
    // is met; below CSF and Lockout in priority.
    if (nav_ == Nav::Idle && player_.pet.readyToEvolve(registry_, nowMs_)) {
        fireEvolution();
        changed = true;
    }

    // An incubating egg, back at rest after its hatch game, with a Boot Accelerator in
    // the bag: offer it now, once per egg (game_offer.cpp). This is the only stretch of
    // a pet's life the item does anything, so it is asked here rather than left for the
    // player to go and find in ITEMS.
    if (nav_ == Nav::Idle && player_.pet.inEggPhase() && !player_.pet.eggOfferMade) {
        openItemOffer();
        changed = true;
    }
    return changed;
}

bool Game::tickLockout() {
    bool changed = false;
    // Lockout crisis fires when Hunger bottoms out, except over a screen whose row says it
    // waits (LockoutCrisis::Waits, each saying why). The crisis loses nothing by
    // waiting: its deadline starts when it fires, and this check runs again the moment
    // the screen is left.
    if (player_.pet.creature && !player_.pet.armed.lockoutActive &&
        screenRow(nav_).crisis == LockoutCrisis::Fires && player_.pet.model.isStarving()) {
        fireLockout();
        changed = true;
    }
    // Expiry is global while the crisis is live: even if the player is in the
    // ITEMS-in-Lockout list, the deadline resolves the modal.
    if (player_.pet.armed.lockoutActive && lockoutMsLeft() == 0) {
        expireLockout();
        changed = true;
    }
    // No reminder while ITEMS is open from the modal: the owner is already answering. A
    // Lockout leaves only for that list or by ending, so off the modal, a list entered
    // from it is the one up.
    const bool answering = nav_ != Nav::ModalLockout && items_.from() == ItemUseFrom::Lockout;
    if (player_.pet.armed.lockoutActive && !player_.pet.armed.lockoutReminded && !answering &&
        lockoutMsLeft() <= kLockoutReminderMs) {
        player_.pet.armed.lockoutReminded = true;
        playSound(Sound::Lockout);
    }
    return changed;
}

// Autosave: a debounced write after a meaningful change, plus a slower periodic one so
// passive decay is captured.
void Game::tickAutosave() {
    if (save_.due(nowMs_)) persistSave();
}

// Every held-button gesture, resolved on the dwell time: A's list repeat and C's step-back
// (tickListNav, game_listnav.cpp), and B's second actions (tickHoldB, game_holds.cpp).
bool Game::tickHeldGestures() {
    bool changed = false;
    if (tickListNav()) changed = true;
    if (tickHoldB()) changed = true;
    return changed;
}

// How long the screen that is up is left alone (its row's MenuIdle).
MenuIdle Game::screenIdle() const {
    const MenuIdle idle = screenRow(nav_).idle;
    return idle == MenuIdle::BySlot ? slotIdle() : idle;
}

// The menu tree's two levels, answered by the entered slot. A radio screen on the Hacker
// face (CREW's picker, PEERS, LINK) lingers: each is a hands-off screen you walk around
// with, and an open one arms the radio (radioScanWanted / linkWanted), so the standard 5s
// would power it down before a sweep or a peer's beacon lands. CFG's pages answer for
// themselves (CfgMenu::idle). Every other slot's list and page collapse.
MenuIdle Game::slotIdle() const {
    if (nav_ == Nav::Submenu)
        return crewScreenOpen() || peersScreenOpen() || linkScreenOpen() ? MenuIdle::Lingers
                                                                         : MenuIdle::Collapses;
    return enteredId() == SubmenuId::Cfg ? cfg_.idle() : MenuIdle::Collapses;
}

// The global idle timer collapsing the menu tree back to the habitat. The last of tick()'s
// steps, because what counts as activity is re-stamped by several of those before it.
bool Game::tickIdleDefocus() {
    bool changed = false;
    // The menu tree collapses after a quiet spell whose length the screen that is up
    // decides (its row's MenuIdle; the menu tree's levels ask the entered slot, slotIdle).
    // Beyond the screen, it is held while a Lockout is live, and while travel sleep is on
    // its way down: that notice has to stay put until the device tier powers the panel
    // off, or the last thing the operator sees is the idle screen and not the gesture that
    // brings the device back.
    //
    // A held button does not hold it. Every press, landed hold and list repeat re-stamps
    // lastInputMs_, and every hold lands well inside the budget, so using the device keeps
    // the tree open. Holding for a button that is merely down would let one lost release
    // edge (a bounce, a screen change under the thumb) pin the menu open.
    const MenuIdle idle = screenIdle();
    const bool held = player_.pet.armed.lockoutActive || idle == MenuIdle::Holds ||
                      device_.travelSleepRequested();
    // The long budget (kRadioScreenDefocusMs) is for a screen that lingers, and for as
    // long as an update job has this device on the air: the panel must stay up to report
    // what the radio is doing for the operator. A duel needs no word here: its prompts are
    // on LINK, which lingers, and its fight is a screen that holds.
    const bool lingers = idle == MenuIdle::Lingers || netConnectWanted();
    const uint32_t defocusMs = lingers ? kRadioScreenDefocusMs : kAutoDefocusMs;
    if (!held && nowMs_ - lastInputMs_ >= defocusMs) {
        show(Nav::Idle);
        changed = true;
    }
    return changed;
}

}  // namespace mal
