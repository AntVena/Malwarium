#include "core/app/game.h"

#include <cstdio>
#include <iterator>

#include "tunables.h"
#include "core/content/areas/area_defs.h"
#include "core/content/content_tables.h"
#include "core/ui/expl_rows.h"
#include "core/model/lcg.h"
#include "core/model/weighted_pick.h"
#include "core/model/combat_rewards.h"
#include "core/model/enemy_scaling.h"

namespace mal {

void Game::openExplList() { expl_.open(*this); }

void Game::explainFirstWalk() {
    // The last moment the player is certainly watching: from here it runs by itself.
    if (!tipSeen(Tip::FirstWalk)) openTipCard(Tip::FirstWalk, Nav::Idle);
}

void Game::armWalk(ExploreWalk walk) {
    walk_ = walk;
    // A drought from an earlier walk must not summon on this walk's first miss.
    air_.networks().resetEmptyStreak();
    show(Nav::Idle);
    autoArmBackupShield(kRigRowAutoBackup);
    markSaveDirty();
}

void Game::startExplore(int sector, int sub) {
    armWalk(ExploreWalk::started(sector, sub, 0));
}

void Game::startEndlessZone(int zone) {
    if (!player_.op.world.zoneOpen(zone)) return;
    // The run takes over what the pet armed. "The best depth" means this pet's, now.
    ZoneGear& gear = player_.pet.armed.gear[zone];
    const int depth = armedStartDepth(zone);
    ExploreWalk run = ExploreWalk::started(kAreaCount + zone, 0, depth > 0 ? depth : 0);
    run.arming = gear.next;
    run.startBonusPct = gear.startBonusPct;
    gear = ZoneGear{};
    armWalk(run);
}

void Game::exploreBadgeLabel(char* out, size_t n) const {
    if (const EndlessZoneDef* z = walk_.zone()) {
        std::snprintf(out, n, "%s", z->badge);
        return;
    }
    // The area's short name and the sub-area, "CITRUS 3". An area that gives no short one falls
    // back on its first word, and a gate says whether that fits.
    const char* badge = explSectorBadge(walk_.sector);
    char word[12];
    size_t w = 0;
    for (; badge[w] && badge[w] != ' ' && w < sizeof(word) - 1; ++w) word[w] = badge[w];
    word[w] = '\0';
    std::snprintf(out, n, "%s %d", word, walk_.sub + 1);
}

void Game::doExploreStep() {
    // Every step finds something. Bosses are not among it: those are started by hand.
    walk_.stepBeat = 0;
    ++walk_.steps;
    ++player_.op.lifetimeSteps;
    markSaveDirty();
    static constexpr struct { int pct; void (Game::*resolve)(); } kEvents[] = {
        {kExploreLootPct, &Game::grantLootReward},
        {kExploreWifiPct, &Game::startWifiEvent},
        {kExploreShopPct, &Game::startShopEvent},
        {kExploreModShopPct, &Game::startModShopEvent},
        {kExploreCachePct, &Game::resolveCacheEvent},
        {kExploreKeyPct, &Game::resolveKeyItemEvent},
        {kExploreEncounterPct, &Game::startEncounter},
    };
    const int hit = weightedPick(rng_, static_cast<int>(std::size(kEvents)),
                                 [](int i) { return kEvents[i].pct; });
    (this->*kEvents[hit].resolve)();
}

void Game::returnToExplore() {
    show(Nav::Idle);
    walk_.stepBeat = 0;
    if (walk_.restart) {                    // the next run of the zone just lost in
        walk_.restart = false;
        startGeared(walk_.zoneIndex());
    }
    applyPendingRankUp();
    autoArmBackupShield(kRigRowContinuousBackup);   // mid-run re-arm
    maybeAutoDefrag();                              // hands-off upkeep
    autoProgressStep();                             // may take over and re-aim the walk
}

void Game::autoProgressStep() {
    // Run at every hand-back, so this decides when a step is due. An endless zone has no next
    // rung: its depth is the progress.
    if (!player_.op.autoProgress || !walk_.active || walk_.zone() || walk_.winsToBoss() > 0)
        return;
    const LadderStep next = player_.op.world.nextStep(walk_.sector, walk_.sub);
    switch (next.to) {
        case LadderStep::To::Walk: startExplore(next.area, next.sub); return;
        case LadderStep::To::SubBoss: startSubAreaBoss(next.area, next.sub); return;
        case LadderStep::To::AreaBoss: startAreaBoss(next.area); return;
    }
}

int Game::wildWinXpBase(int sector) {
    const EndlessZoneDef* z = endlessZone(sector);
    return z ? kWildWinXpReward * z->pay.xpPct / 100 : kWildWinXpReward;
}

int Game::exploreXpEfficiencyPct() const {
    // What a wild win here banks (payWildWin, then Pet::gainXp) against the flat base, and not
    // the zone's own, so a zone that pays double reads 200%.
    const int base = kWildWinXpReward;
    // The sector and not walk_.zone(), so a stopped walk still reads as where it was.
    int enemyLevel;
    if (const EndlessZoneDef* z = endlessZone(walk_.sector)) {
        enemyLevel = endlessEnemyLevel(*z, player_.pet.level, walk_.streak);
    } else {
        const int a = walk_.sector < 0 ? 0
                    : walk_.sector >= kExplSectors ? kExplSectors - 1 : walk_.sector;
        const int sub = walk_.sub < 0 ? 0
                      : walk_.sub >= kExplSubAreas ? kExplSubAreas - 1 : walk_.sub;
        enemyLevel = bandedLevel(ladderBandCentre(a, sub), player_.pet.level);
    }
    const int xp = player_.pet.xpWorth(applyCombatXpBonus(wildWinXpOver(enemyLevel)));
    return (xp * 100 + base / 2) / base;      // rounded, so a small trim still shows
}

void Game::autoArmBackupShield(int gateRow) {
    if (!player_.op.rig.featureActive(gateRow)) return;   // not owned, or stopped by hand
    if (backupShieldArmed()) return;          // already live, never doubles up
    // The upgrade grants the effect and never spends a drive.
    if (const ItemDef* d = registry_.item(kBackupDriveId)) applyItemEffects(*d);
}

void Game::dismissPostEncounter() {
    returnToExplore();
}

void Game::pingWalk() {
    show(Nav::Idle);
    doExploreStep();                        // may re-enter a full-screen event
}

void Game::openWarpPicker() {
    warpPicker_.open(*this);
    show(Nav::WarpPicker);
}

void Game::stopWalk() {
    // A Module or Core armed for the next dive stays armed on the pet.
    walk_.end();
    walk_.flavor[0] = '\0';
    show(Nav::Idle);
    markSaveDirty();
}

std::vector<const ItemDef*> Game::heldWarpKeys() const {
    std::vector<const ItemDef*> out;
    for (const auto& s : player_.bag.stacks()) {
        const ItemDef* d = registry_.item(s.id);
        if (d && d->walkWarp != ItemDef::WalkWarp::None) out.push_back(d);
    }
    return out;
}

std::vector<WarpDestination> Game::warpDestinations() const {
    // Every warp key there is, held or not, so the rows hold still as keys come and go.
    std::vector<WarpDestination> out;
    const AreaDef& here = area(walk_.sector);
    for (const ItemDef* d : registry_.allItems()) {
        if (!d) continue;
        const bool held = player_.bag.count(d->id) > 0;
        switch (d->walkWarp) {
            case ItemDef::WalkWarp::Shop:
                out.push_back({d, WarpTarget::ItemShop, here.shop.name, held});
                out.push_back({d, WarpTarget::ModShop, here.modShop.name, held});
                break;
            case ItemDef::WalkWarp::SafeRest:
                out.push_back({d, WarpTarget::SafeRest, "REST & RESTORE", held});
                break;
            case ItemDef::WalkWarp::None: break;
        }
    }
    return out;
}

void Game::warpTo(const WarpDestination& dest) {
    const ItemDef& d = *dest.key;
    spendItem(d);
    switch (dest.target) {
        case WarpTarget::ItemShop: startShopEvent(); break;
        case WarpTarget::ModShop:  startModShopEvent(); break;
        case WarpTarget::SafeRest: resolveSafeRestEvent(d); break;
    }
}

void Game::resolveSafeRestEvent(const ItemDef& d) {
    // How much it sheds is the key's own effect. The line reports what was shed.
    const int before = player_.pet.model.fragmentation();
    applyItemEffects(d);
    walk_.say("RESTED & RESTORED (-%d FRAG)", before - player_.pet.model.fragmentation());
    returnToExplore();
}

void Game::setWalkFlavor(const char* s) {
    walk_.say("%s", s ? s : "");
    dirty_ = true;
}

void Game::resolveCacheEvent() {
    // A cache with no findWeight is only ever granted. There is always one to find
    // (test_there_is_always_a_cache_to_find).
    const std::vector<const ItemDef*> all = registry_.allItems();
    const int hit = weightedPick(rng_, static_cast<int>(all.size()), [&all](int i) {
        return all[i]->use == ItemDef::Use::OpenContainer ? all[i]->cache.findWeight : 0;
    });
    const ItemDef* d = all[hit];
    takeFound(*d);
    // The words ITEMS refuses it with (itemGate), so the two never disagree.
    walk_.say("%s - OPEN IN VAULT (A+C)", d->displayName);
}

void Game::resolveKeyItemEvent() {
    std::vector<const ItemDef*> pool;
    for (const ItemDef* k : registry_.allItems())
        if (k->walkWarp != ItemDef::WalkWarp::None) pool.push_back(k);
    if (pool.empty()) return;
    lcgAdvance(rng_);
    const ItemDef& d = *pool[(rng_ >> 16) % pool.size()];
    takeFound(d);
    walk_.say("%s - SHORTCUT (A+C)", d.displayName);
}

}  // namespace mal
