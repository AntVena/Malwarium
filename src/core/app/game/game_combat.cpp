#include "core/app/game.h"

#include <cstdio>
#include <cstring>

#include "tunables.h"
#include "core/content/areas/darkweb_crawl/area.h"
#include "core/app/game_internal.h"   // backupDriveAchievement: declared, defined here
#include "core/ui/combat_screen.h"
#include "core/model/lcg.h"
#include "core/model/combat_enemy.h"
#include "core/model/combat_factory.h"
#include "core/model/enemy_scaling.h"
#include "core/model/move_learning.h"
#include "core/model/sim_dummy.h"
#include "core/model/wild_roster.h"

namespace mal {

// A mirror is two pets of one species, whatever their levels or kits. Safe to call every bout.
void Game::noteMirrorMatch(const char* opponentCreatureId) {
    if (!opponentCreatureId || !player_.pet.creature || !player_.pet.creature->id) return;
    if (std::strcmp(player_.pet.creature->id, opponentCreatureId) == 0)
        unlockAchievement(ach::kHashCollision);
}

const char* backupDriveAchievement(Combatant::BackupUse used, Combat::Outcome outcome) {
    // Overwhelmed before the outcome: a mutual KO is a Win, and the pet still did not get up.
    if (used == Combatant::BackupUse::None) return nullptr;
    if (used == Combatant::BackupUse::Overwhelmed) return ach::kShatteredPlatter;
    if (outcome == Combat::Outcome::Lose || outcome == Combat::Outcome::Draw)
        return ach::kNeededMoreBackup;
    if (outcome == Combat::Outcome::Win) return ach::kBackUpAndDriven;
    return nullptr;   // fled, so the story is not over
}

void Game::settleBackupDrive() {
    // Every way out of a fight comes through here. One use ends the arm, win or lose.
    if (fight_.combat.player().backupUse == Combatant::BackupUse::None) return;
    player_.pet.armed.backupShield.clear();
    if (const char* id = backupDriveAchievement(fight_.combat.player().backupUse,
                                                fight_.combat.outcome()))
        unlockAchievement(id);
}

Combatant Game::buildPlayerCombatant() {
    Combatant p = makePlayerCombatant(registry_, *player_.pet.creature, player_.pet.moves,
                                      player_.pet.mods);
    if (backupShieldArmed()) p.itemShield = true;
    // A scrambled zone leaves the pet only the moves it can read, for the whole fight. Crib Sheet
    // answers that as it does a rider.
    if (const EndlessZoneDef* z = walk_.zone();
        z && z->scrambled && p.mods.mag(ModEffect::ScrambleWard) <= 0)
        p.scrambleTurns = kScrambleWholeFight;
    // Granted points count with the earned ones. Duels rebuild a rival the same way.
    int points[kLevelStatCount];
    for (int i = 0; i < kLevelStatCount; ++i) points[i] = player_.pet.totalStatPoint(i);
    applyLevelStatPoints(p, points);
    if (patchBuffArmed()) p.powerMultPct += kPatchBuffPowerPct;
    return p;
}

void Game::openFight(FightCaller caller, const Combatant& p, const Combatant& e,
                     Combat::Terms terms) {
    fight_ = Fight::started(caller);
    terms.exploitUses = exploitUsesPerBattle();
    fight_.combat.begin(p, e, terms);
    showFight();
}

void Game::showFight() {
    fightScreen_.shutPanel();
    show(Nav::Combat);
}

void Game::startSimBattle(int tier) {
    if (!player_.pet.creature) return;
    Combatant p = buildPlayerCombatant();
    // Nothing is lost here, so it spends no shield.
    p.itemShield = false;
    CombatEnemy dummy = simDummy(tier);
    applySimDummyLevelScale(dummy, player_.pet.level);
    Combatant e = makeEnemyCombatant(registry_, dummy);
    openFight(FightCaller::Sim, p, e, {Combat::Stakes::Safe, lcgAdvance(rng_)});
    playSound(Sound::CombatStart);
}

const SpriteData* Game::petSprite() const {
    return player_.pet.creature ? registry_.creatureSprite(*player_.pet.creature) : nullptr;
}

void Game::openExploitPicker() {
    // The sigils decide how much of a scrambled move the pet can read.
    fight_.combat.openPicker(combatItemOptions(), crewExploitOption(), player_.op.cant.sigils);
}

void Game::stepGuardianFlock() { shib_.flock.step(guardianFlockMood()); }

bool Game::exploreFightLive() const {
    return walk_.active && nav_ == Nav::Combat && fight_.againstTheWorld();
}

bool Game::verdictHandsOff() const {
    // A walk's fight has nobody at the button. Nor may a flag duel: the holder never asked
    // for it, and the flag cannot bank until it closes.
    return exploreFightLive() || (fight_.isDuel() && linkPlay_.session()->staked());
}

std::vector<ExploitItem> Game::combatItemOptions() const {
    std::vector<ExploitItem> out;
    for (const auto& s : player_.bag.stacks()) {
        const ItemDef* d = registry_.item(s.id);
        if (d && d->combatHeal > 0)
            out.push_back({d->id, d->displayName, d->combatHeal});
    }
    return out;
}

void Game::consumeCombatItem(const char* id) {
    const ItemDef* d = registry_.item(id);
    if (!d) return;
    spendItem(*d);
    // Combat has patched the fighter's Health; the pet gets everything else the item does,
    // the same effects[] a normal Use pulls, and a dish eaten here is a dish tasted. No Food
    // Bond: that is for answering its hunger, and a fight builds Adventure Bond of its own.
    applyItemEffects(*d);
    markFoodEaten(*d);
}

void Game::finishCombat() {
    if (!fight_.isDuel()) {   // a duel's verdict card has its own sounds
        if (fight_.won()) playSound(Sound::BattleWin);
        else if (fight_.combat.lostOrDrawn()) playSound(Sound::BattleLose);
    }
    if (fight_.againstTheWorld()) {
        away_.won += fight_.won();
        away_.lost += fight_.combat.lostOrDrawn();
    }
    // Each caller settles its own fight and returns to where it was opened. Only a wild
    // and a Sim fight go through applyCombatResult.
    switch (fight_.caller) {
        case FightCaller::Duel: finishDuel(); return;
        case FightCaller::Boss: finishBossRound(); return;
        case FightCaller::Tourney: finishTourneyMatch(); return;
        case FightCaller::Wild:
            applyCombatResult();
            settleWildFight();
            break;
        case FightCaller::Sim:
            applyCombatResult();
            leaveLoadoutTab();   // the hub, on the PRACTISE row it came from
            break;
    }
    persistSave();
}

void Game::settleWildFight() {
    const bool won = fight_.won();
    if (!won && !fight_.combat.lostOrDrawn()) { returnToExplore(); return; }   // fled
    if (won) {
        noteMalbeast(player_.op.reveals.malbeastsDefeated, fight_.combat.enemy().name);
        advanceWalkStreak();
    } else {
        // A loss ends the run, and what rode along with it: that is the whole risk.
        walk_.lose(walk_.zone() && player_.op.gear[walk_.zoneIndex()].autoRestart);
    }
    // A fought battle parks on the BANDWIDTH/FRAG readout before the habitat.
    show(Nav::PostEncounter);
    fight_.result.readout = Deadline::in(nowMs_, kPostEncounterMs);
}

void Game::noteMalbeast(WireSet<kWildMalbeastCap>& set, const char* name) {
    set.add(wildMalbeastIndex(name));   // -1 for anything outside the wild roster, never added
}

void Game::advanceWalkStreak() {
    walk_.win();
    if (walk_.zone()) {
        player_.pet.noteDepth(walk_.zoneIndex(), walk_.streak);
    } else if (walk_.winsToBoss() == 0) {
        player_.op.world.openSubBoss(walk_.sector, walk_.sub);
    }
    // And the species' own record, which outlives the pet and feeds the depth achievements.
    if (walk_.inDive()) recordSpeciesDive(player_.pet.creature, walk_.streak);
}

bool Game::combatOutroEligible() const {
    // A duel, an arena bout and a Sim roll no drop, so none shows anything won.
    return fight_.againstTheWorld() && fight_.won();
}

uint32_t Game::rivalTeachableMoveMask() const {
    // By the roll's own test, because a mark here promises that winning could teach the move.
    if (!fight_.againstTheWorld()) return 0;
    uint32_t mask = 0;
    const std::vector<const MoveDef*>& kit = fight_.combat.enemy().moves;
    // The bound is the mask's width, far above any kit.
    for (size_t i = 0; i < kit.size() && i < 32; ++i)
        if (kit[i] && canLearn(player_.pet, *kit[i])) mask |= 1u << i;
    return mask;
}

void Game::startDummyFight(Combat::Stakes stakes) {
    if (!player_.pet.creature) return;
    beginStagedFight(makePlayerCombatant(registry_, *player_.pet.creature, player_.pet.moves,
                                         player_.pet.mods),
                     simDummy(loadout_.simTier()), stakes);
}

void Game::startLethalFight(Combat::Stakes stakes) {
    if (!player_.pet.creature) return;
    Combatant p = makePlayerCombatant(registry_, *player_.pet.creature, player_.pet.moves,
                                      player_.pet.mods);
    // Huge Health and an overwhelming move against a one-Health pet, so the loss is
    // certain whatever the pet's moves hit for.
    p.maxHealth = 1;
    beginStagedFight(p, CombatEnemy{"Lethal", "SPR_PET_CACHEMUTT", 3, 9999, 99, {"packet_storm"}},
                     stakes);
}

void Game::startFightVs(const CombatEnemy& spec, Combat::Stakes stakes) {
    if (!player_.pet.creature) return;
    Combatant p = makePlayerCombatant(registry_, *player_.pet.creature, player_.pet.moves,
                                      player_.pet.mods);
    beginStagedFight(p, spec, stakes);
}

void Game::beginStagedFight(const Combatant& p, const CombatEnemy& spec, Combat::Stakes stakes) {
    Combatant e = makeEnemyCombatant(registry_, spec);
    // Sim, because a staged fight always returns to the hub.
    openFight(FightCaller::Sim, p, e, {stakes, lcgAdvance(rng_)});
}

void Game::fillLoadout() {
    if (!player_.pet.creature) return;
    // Equipping a move moves it, so one already in a slot is passed over.
    const int slots = MoveLoadout::slotsForStage(player_.pet.creature->stage);
    for (int s = 0; s < slots; ++s)
        for (const char* id : player_.pet.moves.owned()) {
            const MoveDef* m = registry_.move(id);
            if (!m || m->kind != slotRequiredKind(s)) continue;
            if (player_.pet.moves.slotOf(id) >= 0) continue;
            player_.pet.moves.equip(s, m->id);
            break;
        }
    int filled = 0;
    for (const ModDef* d : registry_.allMods()) {
        if (filled >= kModSlots) break;
        if (player_.pet.mods.slotOf(d->id) >= 0) continue;
        player_.pet.mods.setEquipped(filled++, d->id);
    }
    markSaveDirty();
}

// The wild a walk meets here, at full strength for the place. Also what a woken guardian is.
CombatEnemy Game::rollWild() {
    CombatEnemy wild;
    lcgAdvance(rng_);
    if (const EndlessZoneDef* z = walk_.zone()) {
        wild = endlessWild(*z, walk_.streak, rng_ >> 16);
        lcgAdvance(rng_);                // the zone's stat/kit roll
        applyEndlessScale(wild, *z, player_.pet.level, walk_.streak, rng_);
    } else {
        wild = wildMalbeastIn(walk_.sector, rng_ >> 16);     // the area's pair
        applyWildSubAreaRamp(wild, walk_.sector, walk_.sub);  // depth ramp
        lcgAdvance(rng_);                // this meeting's body
        rollWildBody(wild, walk_.sub, rng_);
        lcgAdvance(rng_);                // where in its band
        applyLevelBand(wild, player_.pet.level, &rng_);
    }
    // Meeting one is seeing it, however it ends.
    noteMalbeast(player_.op.reveals.malbeastsSeen, wild.name);
    return wild;
}

void Game::startEncounter() {
    // Arriving comes before the first malbeast, so a zone's chapter goes first. The reader calls
    // back here when it is done.
    if (fireStory(walk_.sector, StoryBeat::AreaIntro, StoryThen::Encounter)) return;
    const CombatEnemy wild = rollWild();
    // Nobody is at the button on a walk, so a trap the operator left on is spent by itself.
    const ItemDef* bypass = player_.op.useEncounterBypass ? heldEncounterBypass() : nullptr;
    if (bypass) resolveSinkhole(*bypass);
    else startWildCombat(wild);
}

const ItemDef* Game::heldEncounterBypass() const {
    for (const ItemDef* d : registry_.allItems())
        if (d->preEncounterXp > 0 && player_.bag.count(d->id) > 0) return d;
    return nullptr;
}

int Game::encounterBypassHeld() const {
    int n = 0;
    for (const ItemDef* d : registry_.allItems())
        if (d->preEncounterXp > 0) n += player_.bag.count(d->id);
    return n;
}

void Game::resolveSinkhole(const ItemDef& d) {
    const int xp = d.preEncounterXp;
    spendItem(d);
    addCombatXp(xp);
    walk_.say("%s +%d XP", d.displayName, xp);
    // As after a fight: the autosave could lose a level-up to a reboot.
    persistSave();
    returnToExplore();
}

void Game::startWildCombat(const CombatEnemy& wild) {
    if (!player_.pet.creature) return;
    Combatant p = buildPlayerCombatant();
    // An escort is spent one to a fight, and only on the walk it joined.
    if (walk_.escortBattles > 0) {
        p.powerMultPct += kAllyBuffPowerPct;
        --walk_.escortBattles;
    }
    Combatant e = makeEnemyCombatant(registry_, wild);
    openFight(FightCaller::Wild, p, e, {Combat::Stakes::Live, lcgAdvance(rng_)});
    playSound(Sound::CombatStart);
}

}  // namespace mal
