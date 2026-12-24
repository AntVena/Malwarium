#include "core/app/game.h"

#include <cstdio>

#include "tunables.h"
#include "core/content/areas/area_defs.h"
#include "core/content/areas/darkweb_crawl/area.h"
#include "core/content/content_tables.h"
#include "core/ui/expl_screen.h"
#include "core/model/lcg.h"
#include "core/model/weighted_pick.h"

namespace mal {

// EXPL / Explore-mode --------------------------------------------

bool Game::areaBossReady(int area) const {
    if (area < 0 || area >= kExplSectors) return false;
    if (!explSectorOpen(area, op_.world.sectorCleared) || op_.world.sectorCleared[area])
        return false;
    for (int s = 0; s < kExplSubAreas; ++s)
        if (!op_.world.subCleared[area][s]) return false;
    return true;                                     // all 5 cleared, area not yet
}

void Game::openExplList() { expl_.open(*this); }

void Game::explainFirstWalk() {
    // The first walk a player arms is the one moment they are certainly watching before
    // it runs hands-off, so it is when the walk is explained.
    if (!tipSeen(Tip::FirstWalk)) openTipCard(Tip::FirstWalk, Nav::Idle);
}

void Game::startExplore(int sector, int sub) {
    // Arm a sub-area: explore-mode starts and we return to the IDLE
    // habitat. There is no walk screen. The badge appears; the tick auto-steps from
    // Idle. The streak resets on a fresh arm (per-sub-area); durable sub-area
    // clear/boss-unlock persist.
    walk_ = ExploreWalk::started(sector, sub, 0);
    // A drought from an earlier walk must not summon on this walk's first miss.
    networkSightings_.resetEmptyStreak();
    nav_ = Nav::Idle;
    autoArmBackupShield(kRigRowAutoBackup);
    markSaveDirty();
}

void Game::startDeepWebDive() {
    // arm the endless terminal zone (unlocked once every area is cleared).
    // Same idle-background model as startExplore, but on the virtual kDeepWebSector:
    // doExploreStep()/startEncounter() special-case it to scale enemies to the pet and
    // never reach the (nonexistent) boss ladder. A loss ends the dive like any wild.
    if (!deepWebUnlocked()) return;
    // The dive takes over what the pet armed for it: a Module/Core's depth and dive pay
    // (bought Context::Anytime, so ahead of the dive), and a Backdoor/Rootkit/Kernel/
    // Checkpoint Bell's start depth with its DIVE PAY half. The Checkpoint's sentinel
    // resolves to this pet's best depth NOW, never a stale record. A dive started with no
    // bell armed pays no start bonus.
    int depth = 0;
    int startBonusPct = 0;
    if (pet_.armed.deepWebStartDepth != -1) {
        depth = pet_.armed.deepWebStartDepth == PetArmed::kStartDepthUseBest
                    ? pet_.bestDeepWebDepth
                    : pet_.armed.deepWebStartDepth;
        startBonusPct = pet_.armed.pendingDiveStartBonusPct;
        pet_.armed.deepWebStartDepth = -1;
        pet_.armed.pendingDiveStartBonusPct = 0;
    }
    walk_ = ExploreWalk::started(kDeepWebSector, 0, depth);
    walk_.dive = pet_.armed.nextDive;
    walk_.diveStartBonusPct = startBonusPct;
    pet_.armed.nextDive = DiveArming{};
    networkSightings_.resetEmptyStreak();
    nav_ = Nav::Idle;
    autoArmBackupShield(kRigRowAutoBackup);
    markSaveDirty();
}

void Game::startDarkWebCrawl() {
    // The terminal endless zone, reached through the portal at THE SILK LODE's ZERO DAY
    // SHRINE. Everything about the walk is startDeepWebDive's (the same idle background,
    // the same depth-as-streak, the same "a loss ends it") on its own virtual sector, so
    // doExploreStep/startEncounter route to the crawl's roll instead of the dive's.
    //
    // What it does NOT share is the dive's start-depth items: a Bell buys a head start in
    // the farm, and the end of the map is not a thing you skip the front of.
    if (!darkWebUnlocked()) return;
    walk_ = ExploreWalk::started(kDarkWebSector, 0, 0);
    networkSightings_.resetEmptyStreak();
    nav_ = Nav::Idle;
    autoArmBackupShield(kRigRowAutoBackup);
    markSaveDirty();
}

void Game::exploreBadgeLabel(char* out, size_t n) const {
    if (!out || n == 0) return;
    if (inDeepWebDive()) { std::snprintf(out, n, "%s", kDeepWebBadge); return; }
    if (inDarkWebCrawl()) { std::snprintf(out, n, "%s", kDarkWebBadge); return; }
    // The area's own short name (AreaDef::badge) + the 1-based sub number, e.g.
    // "CITRUS 3": sized to clear the right-anchored status field, and measured against it
    // by a native gate. A row that names none falls back to the first word of its display
    // name, which fits only by luck; the same gate is what says whether it did.
    const char* badge = explSectorBadge(walk_.sector);
    char word[12];
    size_t w = 0;
    for (; badge[w] && badge[w] != ' ' && w < sizeof(word) - 1; ++w) word[w] = badge[w];
    word[w] = '\0';
    std::snprintf(out, n, "%s %d", word, walk_.sub + 1);
}

void Game::doExploreStep() {
    // One explore step: re-arm the pacer, then resolve a GUARANTEED event
    // from the sector's weighted table. Wild encounters DOMINATE (the streak
    // needs wins); loot / Wi-Fi / shop / cache / key are the breather + reward beats.
    // The boss is NOT on this table: it's a manual trigger. No "quiet" rolls.
    walk_.stepBeat = 0;
    ++walk_.steps;
    // The lifetime tally the STEPS ladder is measured against (AchSeries::StepsWalked)
    // and the PROFILE row reads. walk_.steps is this RUN and resets with every walk;
    // this one outlives the pet, so it is the save's counter rather than the screen's.
    // Dirtying per step is safe: the debounce is measured from the last WRITE, not the
    // last change, so a long walk still lands one write every kSaveDebounceMs rather
    // than pushing the write out ahead of itself.
    ++op_.lifetimeSteps;
    markSaveDirty();
    const int roll = rollD100();
    int t = kExploreLootPct;
    if (roll < t)                    { resolveLootEvent();    return; }
    t += kExploreWifiPct;  if (roll < t) { startWifiEvent();     return; }
    t += kExploreShopPct;  if (roll < t) { startShopEvent();     return; }
    t += kExploreModShopPct; if (roll < t) { startModShopEvent(); return; }
    t += kExploreCachePct; if (roll < t) { resolveCacheEvent();  return; }
    t += kExploreKeyPct;   if (roll < t) { resolveKeyItemEvent(); return; }
    startEncounter();      // remainder = wild encounter (the majority slot)
}

void Game::returnToExplore() {
    // A resolved event / fight hands back to the IDLE habitat; explore-mode keeps
    // running. Re-arm the step pacer so the next auto-step waits a full beat,
    // and surface any pending Hacker Rank-up on the flavor line.
    nav_ = Nav::Idle;
    walk_.stepBeat = 0;
    if (walk_.redive) {                     // AUTO-REDIVE: the lost dive's next one
        walk_.redive = false;
        startGearedDive();
    }
    applyPendingRankUp();
    autoArmBackupShield(kRigRowContinuousBackup);   // Rig Shop h: mid-run re-arm
    maybeAutoDefrag();                              // Rig Shop i: hands-off upkeep
    autoProgressStep();                             // may take over and re-aim the walk
}

void Game::autoProgressStep() {
    // The one place auto-progress acts. Every hand-back to the walk runs it, so the
    // condition decides when a step happens: the armed sub-area has to have met its win
    // target. Below that, nothing (the player is still grinding it), which is why an
    // unrelated hand-back like a resolved shop is harmless.
    if (!op_.autoProgress || !walk_.active) return;
    if (inEndlessZone()) return;                    // endless: depth IS the progress
    const int a = walk_.sector, s = walk_.sub;
    if (a < 0 || a >= kExplSectors || s < 0 || s >= kExplSubAreas) return;
    if (walk_.streak < kExploreStreakToBoss) return;
    // A boss unlocked by that streak and still standing is the step. A sub-area that's
    // already cleared never unlocks one again (game_combat.cpp), so on a re-run of a
    // done area this falls through to the positional advance below, so the loop keeps
    // moving.
    if (op_.world.subBossUnlocked[a][s] && !op_.world.subCleared[a][s]) {
        startSubAreaBoss(a, s);
        return;
    }
    autoProgressAdvance(a, s);
}

void Game::autoProgressAdvance(int area, int sub) {
    // The step rule: the next rung by index, finished or not. That would strand
    // auto-progress the moment the ladder was complete, which is exactly when a
    // hands-off farm loop is worth having. Everything here is derived from the area/sub
    // indices, so an area spliced into the middle of kAreaList takes its place in the
    // rotation with no rule to update.
    if (sub < kExplSubAreas - 1) { startExplore(area, sub + 1); return; }
    // Past the last sub-area the area's own gauntlet is the next rung, while it
    // stands. Arming auto-progress midway through an area leaves earlier sub-areas
    // unbeaten, so there the rotation wraps to the first one and comes back round to
    // the gauntlet once they all are.
    if (areaBossReady(area) || op_.world.sectorCleared[area]) { startAreaBoss(area); return; }
    startExplore(area, 0);
}

int Game::wildWinXpBase(int sector) {
    // The zone's own base, before wildWinXp's level-difference curve: see the contract
    // in game.h. Everything but the crawl pays the flat one.
    return sector == kDarkWebSector ? kWildWinXpReward * kDarkWebXpPct / 100
                                    : kWildWinXpReward;
}

int Game::exploreXpEfficiencyPct() const {
    // Run the flat base through the SAME chain a wild win pays through
    // (game_combat.cpp's wild-win branch → addCombatXp), rather than restating the
    // arithmetic: a rate that stops matching what the walk actually banks is worse than
    // no readout at all. The one term left out is the depth-keyed Bits bonus, which is
    // not XP.
    //
    // The rate is stated as a percentage of the FLAT base every zone is measured against
    // (kWildWinXpReward) while the payout runs on the armed zone's own base, so a zone
    // that pays a multiple of the flat one reads as that multiple instead of flattening
    // back to 100% against itself.
    const int base = kWildWinXpReward;
    const int zoneBase = wildWinXpBase(walk_.sector);
    // Keyed off the armed sector's IDENTITY rather than inDeepWebDive(), so a walk that
    // has since been stopped still reads as the zone it was aimed at instead of decoding
    // the dive's one-past-the-ladder index as a ladder rung.
    int enemyLevel;
    if (walk_.sector == kDeepWebSector) {
        enemyLevel = deepWebEnemyLevel(pet_.level, walk_.streak);
    } else if (walk_.sector == kDarkWebSector) {
        enemyLevel = darkWebEnemyLevel(pet_.level, walk_.streak);
    } else {
        const int a = walk_.sector < 0 ? 0
                    : walk_.sector >= kExplSectors ? kExplSectors - 1 : walk_.sector;
        const int sub = walk_.sub < 0 ? 0
                      : walk_.sub >= kExplSubAreas ? kExplSubAreas - 1 : walk_.sub;
        enemyLevel = bandedLevel(ladderBandCentre(a, sub), pet_.level);
    }
    const int xp = scaleXp(applyCombatXpBonus(wildWinXp(zoneBase, enemyLevel, pet_.level)));
    return (xp * 100 + base / 2) / base;      // rounded, so a small trim still shows
}

int Game::nextOpenArea(int area) const {
    // The rung after `area`, wrapping past any still-locked area to the front of the
    // ladder. `area` is the fallback and is always valid, because a locked area cannot
    // be entered.
    for (int i = 1; i <= kExplSectors; ++i) {
        const int a = (area + i) % kExplSectors;
        if (explSectorOpen(a, op_.world.sectorCleared)) return a;
    }
    return area;
}

void Game::autoArmBackupShield(int gateRow) {
    if (!op_.rig.featureActive(gateRow)) return;   // not owned, or stopped on SHOP > SERVICES
    if (backupShieldArmed()) return;          // already live, never doubles up
    // applyItemEffects, not useItem: the upgrade grants the effect outright and never
    // reaches into the Vault, so owning it doesn't quietly eat the player's drives.
    if (const ItemDef* d = registry_.item(kBackupDriveId)) applyItemEffects(*d);
}

void Game::dismissPostEncounter() {
    // Any button press, or the kPostEncounterMs timer (tick()), calls this: the
    // readout has nothing to confirm or cancel. Hands straight back to the
    // explore habitat, same as any other resolved event.
    returnToExplore();
}

void Game::pingWalk() {
    nav_ = Nav::Idle;
    doExploreStep();                        // may re-enter a full-screen event
}

void Game::openWarpPicker() {
    warpPicker_.open(*this);
    nav_ = Nav::WarpPicker;
}

void Game::stopWalk() {
    // What rode along ends with the walk. A Module/Core armed on the pet for its next
    // dive stays armed: a sector walk never took it over.
    walk_.end();
    walk_.flavor[0] = '\0';
    nav_ = Nav::Idle;
    markSaveDirty();
}

std::vector<const ItemDef*> Game::heldWarpKeys() const {
    // The warp keys currently in the inventory, in inventory order so the
    // picker rows are stable/testable. A key = an ItemDef whose walkWarp != None.
    std::vector<const ItemDef*> out;
    for (const auto& s : inventory_.stacks()) {
        if (s.qty <= 0) continue;
        const ItemDef* d = registry_.item(s.id);
        if (d && d->walkWarp != ItemDef::WalkWarp::None) out.push_back(d);
    }
    return out;
}

std::vector<WarpDestination> Game::warpDestinations() const {
    // Every shipped warp key, held or not, in registry order, so the rows hold still as
    // keys come and go. A shop key reaches both of the area's storefronts.
    std::vector<WarpDestination> out;
    const AreaDef& here = area(walk_.sector);
    for (const ItemDef* d : registry_.allItems()) {
        if (!d) continue;
        const bool held = inventory_.count(d->id) > 0;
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
    if (!dest.key || inventory_.count(dest.key->id) <= 0) return;
    const ItemDef& d = *dest.key;
    inventory_.remove(d.id, 1);
    char buf[28];
    std::snprintf(buf, sizeof(buf), "USED %s", d.displayName);
    log_.push(LogEventType::ItemUsed, buf);
    markSaveDirty();
    switch (dest.target) {
        case WarpTarget::ItemShop: startShopEvent(); break;
        case WarpTarget::ModShop:  startModShopEvent(); break;
        case WarpTarget::SafeRest: resolveSafeRestEvent(d); break;
    }
}

void Game::resolveSafeRestEvent(const ItemDef& d) {
    // A guaranteed-safe rest: no combat, no roll. The pet rests and the Safe-Mode
    // boot lowers Fragmentation (rest de-frags). HOW MUCH is the key's own negative
    // Frag effect, so it applies through applyItemEffects like any other item and a
    // second, deeper rest key is a row rather than a branch here. The flavor line
    // reports the delta actually taken, not the row's magnitude, so a pet already
    // near clean doesn't get told it shed more than it had.
    const int before = pet_.model.fragmentation();
    applyItemEffects(d);
    std::snprintf(walk_.flavor, sizeof(walk_.flavor),
                 "RESTED & RESTORED (-%d FRAG)", before - pet_.model.fragmentation());
    markSaveDirty();
    returnToExplore();
}

void Game::setWalkFlavor(const char* s) {
    std::snprintf(walk_.flavor, sizeof(walk_.flavor), "%s", s ? s : "");
    dirty_ = true;
}

void Game::resolveCacheEvent() {
    // A Sealed Cache find does not interrupt: it drops a locked container into the
    // inventory and explore-mode keeps stepping. No sub-screen. Roll a weighted
    // container so different caches carry different pools (drawn on Open,
    // openSealedCache). The candidates are every item whose row declares a
    // findWeight, so a cache that is only ever GRANTED (an achievement's Commendation
    // Cache, weight 0) never turns up here. Adding a findable one takes only a row.
    // The player opens whatever drops later, from the VAULT.
    const std::vector<const ItemDef*> all = registry_.allItems();
    const int hit = weightedPick(rng_, static_cast<int>(all.size()), [&all](int i) {
        return all[i]->use == ItemDef::Use::OpenContainer ? all[i]->cache.findWeight : 0;
    });
    if (hit < 0) return;                          // nothing findable: no cache event
    const ItemDef* d = all[hit];
    takeFound(*d);
    ++away_.caches;
    // The VAULT, not ITEMS: a sealed cache is opened from the Hacker face, and pet-side
    // ITEMS refuses one with this exact sentence (itemUsable's "OPEN IN VAULT (A+C)").
    // The two say the same words so the walk never sends a player to a screen that
    // will turn them away.
    std::snprintf(walk_.flavor, sizeof(walk_.flavor), "%s - OPEN IN VAULT (A+C)",
                 d->displayName);
    markSaveDirty();
}

void Game::resolveKeyItemEvent() {
    // A Key-item find is NON-INTERRUPTING like the Sealed Cache: it drops a
    // random warp key into the inventory and explore-mode keeps stepping. The player
    // spends it later via the A+C control chord's Warp picker to jump to a
    // shop / safe rest. The pool is every row that declares a walkWarp, in source order.
    std::vector<const ItemDef*> pool;
    for (const ItemDef* k : registry_.allItems())
        if (k->walkWarp != ItemDef::WalkWarp::None) pool.push_back(k);
    if (pool.empty()) return;
    lcgAdvance(rng_);
    const ItemDef& d = *pool[(rng_ >> 16) % pool.size()];
    takeFound(d);
    std::snprintf(walk_.flavor, sizeof(walk_.flavor), "%s - SHORTCUT (A+C)",
                  d.displayName);
    markSaveDirty();
}

void Game::resolveLootEvent() {
    // A loot-cache event resolves IN PLACE (no sub-activity), then
    // explore-mode keeps stepping.
    grantLootReward(walk_.flavor, sizeof(walk_.flavor));
}

}  // namespace mal
