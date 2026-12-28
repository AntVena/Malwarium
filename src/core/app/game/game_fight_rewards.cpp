// What a fight pays and costs: the payouts, the battle-fatigue tax, and the settle that turns a
// wild or Sim outcome into Bits, XP, drops or Fragmentation.
// Boss rounds settle in game_bosses.cpp and share applyLossFrag.
#include "core/app/game.h"

#include <cstring>

#include "tunables.h"
#include "core/content/areas/area_defs.h"   // kAreaCount, kSubAreasPerArea
#include "core/model/lcg.h"
#include "core/model/combat_rewards.h"

namespace mal {

int Game::addFightXp(int xp) {
    if (xp <= 0) return 0;
    xp = applyCombatXpBonus(xp);
    // Bond counts the award before the pet's own rates, so Bond never feeds on itself.
    gainBond(BondSource::Adventure, xp * kBondAdventureBpPerXp);
    const int banked = player_.pet.xpWorth(xp);
    addCombatXp(xp);
    return banked;
}

int Game::earnFightBits(int bits) {
    const int paid = rig().applyCombatBitsBonus(bits);
    player_.op.bits += paid;
    return paid;
}

void Game::gainBond(BondSource s, int bp) {
    const int before = bondTotalBp(player_.pet.upgrades);
    addBond(player_.pet.upgrades, s, bp);
    if (bondTotalBp(player_.pet.upgrades) > before) cueEmote(Emote::Love);
}

void Game::addCombatXp(int xp) {
    if (xp <= 0) return;
    if (player_.pet.gainXp(xp, rng_) > 0) {
        playSound(Sound::LevelUp);
        cueEmote(Emote::Excited);
    }
    markSaveDirty();
}


// Fighting fragments the pet, and MAINT's defrag repairs it: there is no separate meter.
void Game::applyBattleFatigue() {
    const int frag = battleFatigueFrag(
        {rig().level[kRigRowFragTrigger], rig().level[kRigRowFragReduce],
         player_.pet.modTotal(registry_, ModEffect::FatigueFragCut)},
        rng_);
    if (frag <= 0) return;
    player_.pet.model.setFragmentation(player_.pet.model.fragmentation() + frag);
    cueEmote(Emote::Sweat);
}

void Game::applyCombatResult() {
    settleBackupDrive();
    const bool safe = fight_.combat.stakes() == Combat::Stakes::Safe;
    const bool fought = fight_.won() ||
                        fight_.combat.lostOrDrawn();   // a draw (the turn limit) is a loss
    // The STARTING values, before anything below moves them: finishCombat reads the
    // before/after pair to drive Nav::PostEncounter for a wild fight, and the stat
    // diff names what this fight's XP levelled up.
    fight_.result.bwBefore = bandwidth_.level();
    fight_.result.fragBefore = player_.pet.model.fragmentation();
    int statBefore[kLevelStatCount];
    for (int i = 0; i < kLevelStatCount; ++i) statBefore[i] = player_.pet.statPoints[i];

    // Bandwidth is a per-fight FRAGMENTATION SHIELD: any resolved live fight (a flee is
    // not one, and Sim is exempt) spends a charge to skip the battle-fatigue tax, so
    // Bits sunk into the SHOP's Bandwidth upgrade buy a longer farm. A dry pool is the
    // "defrag or come home" signal. Bosses resolve in finishBossRound and never get here.
    const bool shielded = !safe && fought && bandwidth_.spendOne();
    fight_.result.shielded = shielded;
    if (shielded && bandwidth_.level() == 0) cueEmote(Emote::Sleepy);
    if (!safe && fought && !shielded) applyBattleFatigue();

    switch (fight_.combat.outcome()) {
        case Combat::Outcome::Win:
            cueEmote(Emote::Tune);
            if (safe) paySimWin();
            else payWildWin();
            break;
        case Combat::Outcome::Lose:
        case Combat::Outcome::Draw:
            if (!safe) chargeWildLoss();
            break;
        case Combat::Outcome::Fled:
        case Combat::Outcome::Ongoing:
            break;                                 // flee: no reward, no penalty
    }

    fight_.result.bwAfter = bandwidth_.level();
    fight_.result.fragAfter = player_.pet.model.fragmentation();
    for (int i = 0; i < kLevelStatCount; ++i)
        fight_.result.statGain[i] = player_.pet.statPoints[i] - statBefore[i];
    fight_.result.levelAfter = player_.pet.level;
    markSaveDirty();
}

// Sim-Battle is a drill: a small flat payout, and nothing logged.
void Game::paySimWin() {
    earnFightBits(kSimBitsReward + player_.pet.modTotal(registry_, ModEffect::PostBattleBits));
    player_.pet.model.feed(0, kSimHappyReward);
    addFightXp(kSimXpReward);
}

int Game::wildWinXpOver(int enemyLevel) const {
    // Punching up pays more, farming shallow a trickle. An endless zone sets its own base,
    // and gear pay adds on top, because a run started deep has to be worth the shallow wins it
    // skipped.
    return wildWinXp(wildWinXpBase(walk_.sector), enemyLevel, player_.pet.level) *
           (100 + gearPayPct()) / 100;
}

void Game::payWildWin() {
    // randInt(R, R²) keyed to the opponent's stage-rank R. The malbeast's difficulty
    // pips (1/2/3) stand in for its stage, so R = diffPips+1. diffPips does not move
    // with depth, so an endless zone scales the roll by its own depth curve.
    int bits = normalBitsReward(fight_.combat.enemy().diffPips + 1, rng_);
    if (const EndlessZoneDef* z = walk_.zone())
        bits = bits * endlessBitsPct(*z, walk_.streak) / 100
                    * (100 + gearPayPct()) / 100;   // gear pay, zero with none
    earnFightBits(bits + player_.pet.modTotal(registry_, ModEffect::PostBattleBits));

    addFightXp(wildWinXpOver(fight_.combat.enemy().level));

    rollWildWinDrops();
    log_.push(LogEventType::CombatWon, "WON BATTLE");
}

// The odds are the same on a cleared sub-area as on a fresh one, so a done area stays a
// training ground.
void Game::rollWildWinDrops() {
    // What a wild win drops is the AREA's business: each area row carries its own wild
    // drop table, including whichever Merge Hub ingredient it makes farmable there.
    if (chance(kWildItemDropPct)) {
        const AreaLootTable t = areaWildLootTable(walk_.sector);
        takeDrawn(t.rows, t.count);
    }
    rollEnemyMoveDrop(fight_.combat.enemy(), kWildMoveDropPct);
    if (const EndlessZoneDef* z = walk_.zone()) {
        // The endless zones are the tier-4 mod source. The equip-LEVEL gate still applies,
        // so a lucky drop is held until the pet is deep enough to field it.
        if (chance(kModDeepWebDropPct)) grantAreaMod(walk_.sector);
        if (chance(z->gearDropPct)) takeDrawn(z->gearLoot, z->gearLootCount);
    }
}

// A live loss corrupts (scaled by the Bad-branch multiplier). It is not a care mistake.
// A lost gauntlet (finishBossRound) pays the same.
void Game::applyLossFrag() {
    const int frag = kWildLossFrag * fight_.combat.player().fragMultPct / 100;
    player_.pet.model.setFragmentation(player_.pet.model.fragmentation() + frag);
}

void Game::chargeWildLoss() {
    applyLossFrag();
    log_.push(LogEventType::CombatLost, "LOST BATTLE");
}

}  // namespace mal
