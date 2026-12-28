#include "core/app/game.h"

#include <cstdio>
#include <cstring>

#include "tunables.h"
#include "core/content/areas/area_defs.h"
#include "core/model/lcg.h"
#include "core/model/boss_roster.h"
#include "core/model/combat_enemy.h"
#include "core/model/combat_factory.h"
#include "core/model/combat_rewards.h"
#include "core/model/enemy_scaling.h"
#include "core/model/move_pools.h"

namespace mal {

bool Game::moveIsTeachable(const MoveDef* m) const {
    if (!m || player_.pet.moves.owns(m->id)) return false;
    return moveAllowedForLine(*m, player_.pet.creature ? player_.pet.creature->line : nullptr);
}

int Game::movesToLearnIn(const std::vector<const char*>& pool) const {
    if (!player_.pet.creature) return 0;
    int n = 0;
    for (const char* id : pool)
        if (moveIsTeachable(registry_.move(id))) ++n;
    return n;
}

int Game::areaMovesToLearn(int area) const {
    return movesToLearnIn(areaMovePool(area));
}
int Game::areaGauntletMovesToLearn(int area) const {
    return movesToLearnIn(areaGauntletMovePool(area));
}
int Game::subAreaMovesToLearn(int area, int sub) const {
    return movesToLearnIn(subAreaMovePool(area, sub));
}
int Game::endlessMovesToLearn(int zone) const { return movesToLearnIn(endlessMovePool(zone)); }

bool Game::rollEnemyMoveDrop(const Combatant& from, int dropPct) {
    if (rollD100() >= dropPct) return false;
    std::vector<const char*> candidates;
    auto consider = [&](const MoveDef* m) {
        if (!moveIsTeachable(m)) return;
        for (const char* c : candidates)
            if (std::strcmp(c, m->id) == 0) return;              // a kit may repeat
        candidates.push_back(m->id);
    };
    for (const MoveDef* m : from.moves) consider(m);
    // A pet raised before one of its line's moves existed picks it up here, when the enemy had
    // nothing new to teach.
    if (candidates.empty() && player_.pet.creature && player_.pet.creature->line)
        for (const MoveDef* m : registry_.allMoves())
            if (m->line && std::strcmp(m->line, player_.pet.creature->line) == 0) consider(m);
    if (candidates.empty()) return false;
    lcgAdvance(rng_);
    const char* id = candidates[(rng_ >> 16) % candidates.size()];
    player_.pet.moves.grant(id);
    const MoveDef* m = registry_.move(id);
    char buf[32];
    std::snprintf(buf, sizeof(buf), "LEARNED %s", m ? m->displayName : id);
    log_.push(LogEventType::ItemGained, buf);
    markSaveDirty();
    return true;
}

// Boss ladder ----------------------------------------------------

void Game::startSubAreaBoss(int area, int sub) {
    if (!player_.pet.creature) return;
    gauntlet_ = GauntletRun::started(area, sub, subAreaBoss(area, sub));
    startBossRound(/*carryHealth=*/-1);             // round 0 starts at full Health
}

void Game::startAreaBoss(int area) {
    if (!player_.pet.creature) return;
    // The chapter goes in front, and opens the gauntlet itself once read.
    if (fireStory(area, StoryBeat::BossIntro, StoryThen::AreaBoss, area)) return;
    gauntlet_ = GauntletRun::started(area, /*sub=*/-1, areaBoss(area));
    startBossRound(/*carryHealth=*/-1);
}

void Game::startBossRound(int carryHealth) {
    const CombatEnemy* foe = gauntlet_ ? gauntlet_->foe() : nullptr;
    if (!foe) {
        gauntlet_.reset();                          // a gauntlet with no rounds never ran
        return;
    }
    Combatant p = buildPlayerCombatant();
    CombatEnemy banded = *foe;
    applyLevelBand(banded, player_.pet.level, nullptr);
    Combatant e = makeEnemyCombatant(registry_, banded);
    openFight(FightCaller::Boss, p, e,
              {Combat::Stakes::Live, lcgAdvance(rng_), Combat::Opener::BySpeed, carryHealth});
    playSound(Sound::BossStart);
}

void Game::finishBossRound() {
    bool clearedArea = false;
    // Every round, because each builds the pet's fighter anew: a drive spent in one must not
    // be armed for the next.
    settleBackupDrive();
    GauntletRun& run = *gauntlet_;
    const int sector = run.sector;
    if (fight_.won()) {
        run.bitsAccrued += bossBitsReward(run.gauntlet.stageRank, rng_);
        // Per round, since each boss has a kit of its own and only the last carries the
        // area's apexThreatMoveId.
        rollEnemyMoveDrop(fight_.combat.enemy(), kBossMoveDropPct);
        const int surviving = fight_.combat.player().health;
        ++run.round;
        ++player_.op.tallies.bossWins;
        if (!run.cleared()) {
            startBossRound(surviving);              // next round, no heal: stays in Combat
            return;
        }
        earnFightBits(run.bitsAccrued);
        addFightXp(kWildWinXpReward);
        clearedArea = run.clearsArea();
        if (clearedArea) clearArea(sector);
        else clearSubArea(sector, run.sub);
    } else {
        // The boss stays unlocked, so a retry needs no new streak.
        if (fight_.combat.lostOrDrawn()) {
            applyLossFrag();
            log_.push(LogEventType::CombatLost, "GAUNTLET FAILED");
        }
        walk_.end();
    }
    gauntlet_.reset();
    // After the clear is recorded, which has re-aimed the walk the chapters hand back to.
    if (!(clearedArea && fireStoryPair(sector, StoryBeat::BossOutro,
                                       StoryBeat::AreaOutro, StoryThen::Walk)))
        returnToExplore();                           // back to the idle habitat
    persistSave();
}

// A SUB-AREA boss marks just that sub-area cleared. Its FIRST clear has a chance at one
// of the area's mods (rarity-weighted); re-clears never re-roll, so permanent items are
// not farmable.
void Game::clearSubArea(int sector, int sub) {
    const bool firstClear = !player_.op.world.subCleared[sector][sub];
    player_.op.world.subCleared[sector][sub] = true;
    log_.push(LogEventType::CombatWon, "SUB-AREA CLEARED");
    if (firstClear && rollD100() < kModSubBossDropPct) grantAreaMod(sector);
}

// The AREA boss clears the whole area: the next area unlocks, and the operator earns its
// Title and the place itself as a background. The first clear guarantees a mod from the
// area table; a re-run pays its Bits lump and XP and no mod, as a re-farmed sub-area does.
void Game::clearArea(int sector) {
    const bool firstClear = !player_.op.world.sectorCleared[sector];
    const SceneId placeWon = area(sector).scene;
    const bool hadPlace = backgroundOwned(placeWon);
    player_.op.world.sectorCleared[sector] = true;
    unlockTitle(sector);
    if (!hadPlace) announceBackground(placeWon);
    log_.push(LogEventType::CombatWon, "AREA CLEARED");
    if (firstClear) grantAreaMod(sector);
    // autoProgressStep can't tell a gauntlet just finished from one about to start.
    if (player_.op.autoProgress) startExplore(player_.op.world.nextOpenArea(sector), 0);
}

}  // namespace mal
