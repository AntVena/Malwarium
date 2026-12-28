// game_maint.cpp: MAINT's processes, the Stacker board one can be played on, and auto-defrag.
#include "core/app/game.h"

#include <cstdio>
#include <cstring>

#include "tunables.h"
#include "core/app/game_rig_shop.h"
#include "core/content/content_tables.h"
#include "core/model/lcg.h"

namespace mal {

MaintAnswer Game::maintAnswer(MaintKind kind, MaintMethod method) const {
    MaintMeans means;
    means.bits = player_.op.bits;
    means.cost = kind == MaintKind::Defrag ? defragCost() : 0;   // AV is free
    means.tools = player_.bag.count(kDefragToolId);
    return mal::maintAnswer(kind, method, player_.pet.model, means);
}

void Game::startMaint(MaintKind kind, MaintMethod method, ArcadeDifficulty dial) {
    if (maintAnswer(kind, method) != MaintAnswer::CanRun) return;   // the page says why
    // Before the roll: a failed run burns the Bits too.
    if (kind == MaintKind::Defrag && !player_.op.spend(defragCost())) return;
    if (method == MaintMethod::Tool) player_.bag.remove(kDefragToolId, 1);

    // It comes back at settlePlayedRun.
    if (method == MaintMethod::Played) {
        maint_ = MaintRun::onBoard(kind, dial);
        if (!beginPlayedGame(maintPlayedGame(kind))) maint_.reset();
        return;
    }
    maint_ = MaintRun::onBar(kind);
    maint_->success = method == MaintMethod::Tool || rollMaintSuccess();
    show(Nav::Process);
}

void Game::dismissMaint() {
    maint_.reset();
    show(Nav::Detail);
}

void Game::beginStackerBoard() {
    // MAINT and the arcade both open it. The dial sets what the ground costs.
    stacker_.reset(lcgAdvance(rng_) >> 8, kStackerGroundCalls[static_cast<int>(runDifficulty())]);
    stacker_.clock().restart(nowMs_);
    openBoard(Nav::Stacker);
}

// Only an intruder takes a block or ends a run, so those sound here and not on a press.
void Game::stepStacker() {
    const bool live = stacker_.running();
    const int destroyed = stacker_.destroyed();
    stacker_.step();
    if (live && !stacker_.running()) playSound(stacker_.won() ? Sound::Clear : Sound::Crash);
    else if (stacker_.destroyed() > destroyed) playSound(Sound::Blocked);
}

void Game::finishStacker() {
    if (stacker_.breached() && stacker_.row() == 1)
        unlockAchievement(ach::kStackOverflow);
    // The hand it was held with says how it went: full width, and nothing ever fell.
    if (!inArcadeRun() && stacker_.won()) {
        ++player_.op.tallies.stackerWins;
        const int kept = stacker_.width();
        if (kept >= kStackerStartWidth) unlockAchievement(ach::kPerfectDefrag);
        if (kept == 1) unlockAchievement(ach::kHangingByABit);
    }
    settlePlayedRun(stackerOutcome(stacker_));
}

void Game::resolveMaint() {
    MaintRun& run = *maint_;
    const int fragBefore = player_.pet.model.fragmentation();
    run.resolved = true;
    markSaveDirty();
    if (!run.success) { payForFailedMaint(run.kind, fragBefore); return; }
    if (run.kind == MaintKind::Defrag) {
        player_.pet.model.applyDefrag();
        ++player_.pet.defragCount;
    } else {
        player_.pet.model.applyAntivirus();
    }
    run.fragRemoved = fragBefore - player_.pet.model.fragmentation();
}

void Game::payForFailedMaint(MaintKind kind, int fragBefore) {
    player_.pet.model.applyFailedMaint();
    addCareMistakeShielded(1);
    log_.push(LogEventType::CareMistake,
              kind == MaintKind::Defrag ? "FAILED DEFRAG" : "FAILED AV SCAN");
    // Botching a defrag on a disk already Critical is the one thing that raises a Replication
    // Ghost, and only in a line that replicates. No second roll: defragging sooner, or by Tool or
    // by hand, avoids it.
    if (kind == MaintKind::Defrag && petReplicates() && fragBefore >= kFragCriticalMin &&
        !player_.pet.model.hasGhost()) {
        player_.pet.model.setGhost(true);
        log_.push(LogEventType::CareMistake, "REPLICATION GHOST");
    }
}

void Game::maybeAutoDefrag() {
    // A deeper tier runs sooner and costs more each time. One that cannot pay is skipped.
    const int lvl = player_.op.rig.level[kRigRowDiskMaintenance];
    if (lvl <= 0) return;
    if (!player_.op.rig.featureActive(kRigRowDiskMaintenance)) return;
    if (player_.pet.model.fragmentation() < kDiskMaintenanceThreshold[lvl - 1]) return;
    const int cost = defragCost() * kDiskMaintenanceCostMult[lvl - 1];
    if (!player_.op.spend(cost)) return;
    player_.pet.model.applyDefrag();
    ++player_.pet.defragCount;
    log_.push(LogEventType::ItemUsed, "AUTO-DEFRAG RAN");
    markSaveDirty();
}

void Game::forceDefragOutcome(bool success) {
    maint_ = MaintRun::onBar(MaintKind::Defrag);
    maint_->success = success;
    resolveMaint();
    maint_.reset();
}

int Game::maintFailPct() const {
    return kMaintFailBasePct + player_.pet.model.fragmentation() / kMaintFailFragPerPct;
}

bool Game::rollMaintSuccess() {
    return rollD100() >= maintFailPct();
}

}  // namespace mal
