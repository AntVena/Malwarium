// game_crisis.cpp: what neglect costs. A care mistake and the shield that takes one, the
// Lockout a starving pet sets off, and the Critical System Failure that ends a raise.
#include "core/app/game.h"

#include <cstdio>
#include <cstring>

#include "tunables.h"

namespace mal {

void Game::addCareMistakeShielded(int n) {
    markSaveDirty();
    if (player_.pet.grants.shieldActive) {
        player_.pet.grants.shieldActive = false;   // the shield takes this one, and is spent
        return;
    }
    away_.errors += n;
    cueEmote(Emote::Cross);
    player_.pet.model.addCareMistake(n);
}

// --- Lockout ---------------------------------------------------------------

// The cabinet board up is already at its verdict: take it to the till, as B would. The
// DECRYPTION and the DECRYPTOGRAM are not here, because a Lockout waits for both.
void Game::cashDecidedBoard() {
    if (nav_ == Nav::Stacker && !stacker_.running()) finishStacker();
    else if (nav_ == Nav::Fragger && !fragger_.running()) finishFragger();
    else if (nav_ == Nav::Isolation && !isolation_.running()) finishIsolation();
    else if (nav_ == Nav::Chroma && !chroma_.running()) finishChroma();
    else if (nav_ == Nav::ModalEggPick && eggPick_->resolved) eggPickCommit();
}

// A cabinet's run took nothing at the door, so one still in play ends unscored. A MAINT run
// was paid for, so it is settled with what it has: its roll, or its board as it stands.
void Game::settleCutRun() {
    if (arcade_) cashDecidedBoard();
    arcade_.reset();
    if (maint_ && maint_->boardLive()) finishMaintBoard();
    else if (maint_ && !maint_->resolved) resolveMaint();
    maint_.reset();
}

void Game::fireLockout() {
    settleCutRun();
    // Hunger hit 0: charge the "went hungry" care mistake (split budget). One
    // half of a fully-failed Lockout's 2-mistake cost; the other +1 lands on expiry.
    // Shielded like every Game-level positive mistake, and charged once for one hunger
    // however often the device restarts over it.
    if (!player_.pet.armed.hungerCharged) {
        addCareMistakeShielded(kWentHungryMistakes);
        log_.push(LogEventType::CareMistake, "went hungry");
    }
    player_.pet.armed.hungerCharged = false;
    ++away_.hungry;
    // A crisis modal preempts AND cancels explore-mode: the streak resets. It also drops
    // the depth devices the pet armed for its next runs.
    walk_.end();
    for (ZoneGear& gear : player_.pet.armed.gear) gear.next = DepthArming{};
    player_.pet.armed.lockoutActive = true;
    player_.pet.armed.lockout = Deadline::in(nowMs_, kLockoutDurationMs);
    player_.pet.armed.lockoutReminded = false;
    playSound(Sound::Lockout);
    lockoutScreen_.open(*this);
    show(Nav::ModalLockout);
}

void Game::expireLockout() {
    ++away_.missed;
    addCareMistakeShielded(kLockoutExpiryMistakes);
    player_.pet.model.setHappiness(player_.pet.model.happiness() - kLockoutHappyPenalty);
    player_.pet.model.setHunger(kLockoutRecoveryHunger);
    char buf[28];
    std::snprintf(buf, sizeof(buf), "HAPPY -%d EXPIRED", kLockoutHappyPenalty);
    log_.push(LogEventType::CareMistake, buf);
    player_.pet.armed.lockoutActive = false;
    show(Nav::Idle);
}

void Game::resolveLockout() {
    // 'Pedia SURVIVED_LOCKOUT: the RESOLVED path only (feed /
    // pay-Bits / item-use). Every call site funnels through here, never through
    // expireLockout()'s failure path.
    unlockAchievement(ach::kSurvivedLockout);
    player_.pet.armed.lockoutActive = false;
    if (player_.pet.model.hunger() == 0) player_.pet.model.setHunger(kLockoutRecoveryHunger);
    show(Nav::Idle);
    markSaveDirty();
}

uint32_t Game::lockoutMsLeft() const {
    return player_.pet.armed.lockout.leftMs(nowMs_);
}

bool Game::canPayLockout() const { return player_.op.canAfford(kLockoutBitsCost); }

void Game::payLockout() {
    if (!player_.op.spend(kLockoutBitsCost)) return;
    resolveLockout();
}

void Game::feedLockout() {
    if (yubiWouldSave()) {   // the one meal that saves it
        feedYubiToSave();
        return;
    }
    // The ITEMS list, in its Lockout context: C there comes back here.
    cursor_ = carouselSlotOf(SubmenuId::Items);
    items_.enter(*this, ItemUseFrom::Lockout);
    show(Nav::Submenu);
}

// --- Critical System Failure -----------------------------------------------

void Game::fireCSF() {
    // The recovery window ran out: terminal. A live Lockout ends with it, because its own
    // deadline would put the pet back at rest. The window stays spent: the save holds the
    // dead pet until B, and a reboot on this screen must come back to it.
    player_.pet.armed.lockoutActive = false;
    csf_.open();
    show(Nav::ModalCSF);
    playSound(Sound::PetLost);
}

void Game::acknowledgeCSF() {
    // The pet leaves a permanent [CORRUPTED] record, which takes no rack slot, and the next
    // egg begins.
    SaveRecord rec;
    std::strncpy(rec.id, player_.pet.creature->id, kSaveIdCap - 1);
    rec.status = static_cast<uint8_t>(RecordStatus::Corrupted);
    rec.generation = player_.pet.generation;
    player_.op.arch.records.push_back(rec);
    startHatch();
}

}  // namespace mal
