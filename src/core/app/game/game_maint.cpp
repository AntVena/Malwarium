// game_maint.cpp (MAINT): starting a process, resolving it and what a failure costs, the
// Stacker board it can be played on, and the Rig Shop's auto-defrag (part of the Game unit
// split, core/app/game.h).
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
    // Charged here on RUN, before any roll, so it is the spend that gates spamming: a
    // failed run still burns the Bits.
    if (kind == MaintKind::Defrag && !player_.op.spend(defragCost())) return;
    if (method == MaintMethod::Tool) player_.bag.remove(kDefragToolId, 1);

    // PLAYED buys nothing but the attempt: it hands off to the process's game instead of
    // the process bar, and rejoins at settlePlayedRun.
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
    // The board itself, independent of who pays for it: MAINT takes the units, the
    // arcade charges nothing and takes the score. The shared LCG seeds the intruders'
    // columns; the dial sets what the ground costs.
    lcgAdvance(rng_);
    stacker_.reset(rng_ >> 8, kStackerGroundCalls[static_cast<int>(runDifficulty())]);
    stacker_.clock().restart(nowMs_);
    openBoard(Nav::Stacker);
}

// One beat of the board. Only the intruders' drop takes a block or ends a run, so those
// sound here rather than on a press.
void Game::stepStacker() {
    const bool live = stacker_.running();
    const int destroyed = stacker_.destroyed();
    stacker_.step();
    if (live && !stacker_.running()) playSound(stacker_.won() ? Sound::Clear : Sound::Crash);
    else if (stacker_.destroyed() > destroyed) playSound(Sound::Blocked);
}

void Game::finishStacker() {
    // The board's own joke, and it belongs to the BOARD rather than to any context:
    // the line that was breached with a single course built.
    if (stacker_.breached() && stacker_.row() == 1)
        unlockAchievement(ach::kStackOverflow);
    // The played-by-hand ladder and the two rows a board's SHAPE earns, for a line
    // held in MAINT: whichever process it was played for. The hand it was held with is
    // the whole record of how the run went: the full starting width means no block ever
    // fell past a wall, and one block means the line was finished a column at a time.
    if (!inArcadeRun() && stacker_.won()) {
        ++player_.op.tallies.stackerWins;
        const int kept = stacker_.width();
        if (kept >= kStackerStartWidth) unlockAchievement(ach::kPerfectDefrag);
        if (kept == 1) unlockAchievement(ach::kHangingByABit);
    }
    settlePlayedRun(stackerOutcome(stacker_));
}

void Game::resolveMaint() {
    // A failed Defrag/AV costs +1 care mistake: routed through the SHIELDED path (v21
    // Restore Point covers maint fails too), which PetModel has no part in: it lands
    // only the frag.
    // Only a rolled or bought run reaches here, and startMaint opened it.
    MaintRun& run = *maint_;
    const int fragBefore = player_.pet.model.fragmentation();
    if (run.kind == MaintKind::Defrag) {
        if (run.success) {
            player_.pet.model.applyDefrag();
            ++player_.pet.defragCount;          // this pet's defrag tally
        } else {
            player_.pet.model.applyFailedMaint();
            addCareMistakeShielded(1);
            log_.push(LogEventType::CareMistake, "FAILED DEFRAG");
            // A botched defrag on an ALREADY-CRITICAL disk forks a Replication Ghost:
            // the write went wrong badly enough to leave a phantom second copy of the
            // pet's process behind. This is the only thing that raises one, and it is
            // deliberately not a dice roll on top of a dice roll. The player's state
            // decides it: to avoid a ghost, defragment before Fragmentation reaches
            // Critical (or to stop rolling for it: the Tool and Played methods never
            // reach this path. One is bought and the other is played, and neither has a
            // roll to lose). Only a line that replicates raises one: a phantom copy is
            // that line's failure mode, as Lockout is Ransomware's. Any other pet's disk
            // just stays fragmented.
            if (petReplicates() && fragBefore >= kFragCriticalMin &&
                !player_.pet.model.hasGhost()) {
                player_.pet.model.setGhost(true);
                log_.push(LogEventType::CareMistake, "REPLICATION GHOST");
            }
        }
    } else {
        if (run.success) {
            player_.pet.model.applyAntivirus();
        } else {
            player_.pet.model.applyFailedMaint();
            addCareMistakeShielded(1);
            log_.push(LogEventType::CareMistake, "FAILED AV SCAN");
        }
    }
    if (run.success) run.fragRemoved = fragBefore - player_.pet.model.fragmentation();
    markSaveDirty();
    run.resolved = true;
}

void Game::maybeAutoDefrag() {
    // Disk Maintenance (Rig Shop i): silently runs a guaranteed-clean defrag
    // between explore events once Fragmentation crosses the owned tier's
    // threshold. A deeper (pricier) tier both lowers that threshold and raises
    // the per-run Bits cost: which suits an older pet that explores enough to
    // make a hands-off defrag worth paying for.
    const int lvl = player_.op.rig.level[kRigRowDiskMaintenance];
    if (lvl <= 0 || !player_.pet.creature) return;
    // Owned is not the same as RUNNING: a service the player has stopped on the SHOP's
    // SERVICES screen spends nothing and defrags nothing until it is started again.
    if (!player_.op.rig.featureActive(kRigRowDiskMaintenance)) return;
    if (player_.pet.model.fragmentation() < kDiskMaintenanceThreshold[lvl - 1]) return;
    const int cost = defragCost() * kDiskMaintenanceCostMult[lvl - 1];
    if (!player_.op.spend(cost)) return;                // can't afford this run: skip silently
    player_.pet.model.applyDefrag();                    // a paid auto-run never fails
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
    int roll = rollD100();
    return roll >= maintFailPct();
}

}  // namespace mal
