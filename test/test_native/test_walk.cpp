// test_walk.cpp: native gates for the walk as it runs by itself (game_explore.cpp,
// core/model/explore_walk.h): what a step turns up, how a run ends, and what the summary of
// an absence says of it.
#include "test_gates.h"

namespace {

// Fight whatever is up to its verdict and dismiss it.
void settle(Game& g) {
    static uint32_t t = 0;                            // every game here runs on from the last
    while (g.combat().outcome() == Combat::Outcome::Ongoing) g.tick(t += kHeartbeatMs);
    g.onButton(press(Button::B));
}

// Leave whatever a step turned up, back to the habitat.
void leaveEvent(Game& g) {
    for (int i = 0; i < 20 && g.nav() != Game::Nav::Idle; ++i) {
        if (g.nav() == Game::Nav::Combat) settle(g);
        else if (g.nav() == Game::Nav::Shop || g.nav() == Game::Nav::ModShop) tapC(g);
        else tapB(g);
    }
}

// Step an armed walk until `want` is up. `before` runs ahead of each step.
template <typename Before>
void stepTo(Game& g, Game::Nav want, Before before) {
    for (int i = 0; i < 400 && g.nav() != want; ++i) {
        leaveEvent(g);
        before();
        pingExplore(g);
    }
    CHECK(g.nav() == want);
}

// Arm area 0's first sub-area and step it until a wild has the pet in a fight.
void walkIntoWild(Game& g) {
    markEveryStoryRead(g);
    g.startExplore(0, 0);
    stepTo(g, Game::Nav::Combat, [] {});
}

}  // namespace

// The summary of an absence counts every fight with a wild or a boss, and every sealed cache
// however it was found. A drill is neither.
void test_away_summary_counts_all_the_walk_did() {
    Game g{StartMode::Hatched, "bruinforce"};
    g.addCombatXp(600000);
    setAutoProgress(g, false);
    CombatEnemy weak = wildMalbeast(1, 0);
    weak.maxHealth = 1;
    g.startFightVs(weak, Combat::Stakes::Live);       // staged, so the hub's
    settle(g);
    CHECK(g.awayTally().won == 0 && g.awayTally().lost == 0);
    walkIntoWild(g);
    settle(g);
    CHECK(g.awayTally().won == 1);
    g.startSubAreaBoss(0, 0);
    settle(g);
    CHECK(g.operatorRecord().world.subAreaCleared(0, 0));
    CHECK(g.awayTally().won == 1 && g.awayTally().lost == 0);   // a press starts it afresh

    // Bosses band toward the pet's level, so which one beats it is not this test's business.
    Game pup{StartMode::Hatched, "paypup"};
    bool lost = false;
    for (int a = 0; a < kAreaCount && !lost; ++a) {
        pup.startSubAreaBoss(a, kSubAreasPerArea - 1);
        settle(pup);
        lost = pup.combat().lostOrDrawn();
        CHECK(pup.awayTally().won == !lost && pup.awayTally().lost == lost);
    }
    CHECK(lost);

    CHECK(g.awayTally().caches == 0);
    const uint8_t ap[6] = {2, 0, 0, 0, 0, 9};
    g.registerHandshake(ap);
    CHECK(g.awayTally().caches == 1);
}

// What arming a walk starts afresh, and what stopping one puts down: the drought a summons
// counts, the line, and the bonus a bell gave the dive. Both are owed a save.
void test_a_walk_starts_fresh_and_stops_clean() {
    MemSaveStore store;
    Game g{StartMode::Hatched, "paypup", &store};
    Airwaves& air = g.airwaves();
    air.takeNextNetwork();
    CHECK(air.networks().emptyStreak() == 1);
    CHECK(g.saveNow() && !g.saveSchedule().dirty());
    g.startExplore(0, 0);
    CHECK(air.networks().emptyStreak() == 0);
    CHECK(g.saveSchedule().dirty());

    // A step is on the lifetime count, whatever it turns up: a shop is nothing by itself.
    stepTo(g, Game::Nav::Shop, [&] {
        if (!g.exploreWalk().active) g.startExplore(0, 0);
        CHECK(g.saveNow());
    });
    CHECK(g.saveSchedule().dirty());

    leaveEvent(g);
    g.setWalkFlavor("+10 BITS");
    CHECK(g.saveNow());
    stopExplore(g);
    CHECK(!g.exploreWalk().active && g.exploreWalk().flavor[0] == '\0');
    CHECK(g.saveSchedule().dirty());
}

// A Checkpoint Bell starts the dive at the pet's best depth and pays that one dive alone.
void test_a_bell_is_spent_on_one_dive() {
    Game g{StartMode::Hatched, "bruinforce"};
    for (bool& s : g.liveOperator().world.sectorCleared) s = true;
    g.livePet().bestDepth[kDeepWebZone] = 37;
    g.inventory().add("zeroday_bell", 1);
    useItem(g, "zeroday_bell");
    g.startEndlessZone(kDeepWebZone);
    CHECK(g.exploreWalk().streak == 37 && g.exploreWalk().startBonusPct == 100);
    stopExplore(g);
    CHECK(g.exploreWalk().startBonusPct == 0);
    g.startEndlessZone(kDeepWebZone);
    CHECK(g.exploreWalk().streak == 0 && g.exploreWalk().startBonusPct == 0);
}

// The Dive keeps the walk however deep it goes, a win deepens the pet's record in its zone,
// and only the Dive's depth is its species' too. A fight is on the medium as soon as it is
// settled.
void test_depth_is_kept_by_zone() {
    for (const int zone : {kDeepWebZone, kDarkWebZone}) {
        MemSaveStore store;
        Game g{StartMode::Hatched, "bruinforce", &store};
        g.addCombatXp(600000);
        markEveryStoryRead(g);
        for (bool& s : g.liveOperator().world.sectorCleared) s = true;
        g.liveOperator().autoProgress = true;
        const auto winAt = [&](int streak) {
            for (int i = 0; i < 50; ++i) {
                leaveEvent(g);
                g.livePet().model.setFragmentation(0);
                g.startEndlessZone(zone);
                g.setWalkStreak(streak);
                stepTo(g, Game::Nav::Combat, [&] { g.setWalkStreak(streak); });
                settle(g);
                if (g.combat().outcome() == Combat::Outcome::Win) return true;
            }
            return false;
        };
        CHECK(winAt(20));
        CHECK(g.petRecord().bestDepth[zone] == 21);
        CHECK(g.operatorRecord().shelves.deepestDive(g.pet()->id) ==
              (zone == kDeepWebZone ? 21 : 0));
        // Only a wild on the roster leaves a 'Pedia mark; a nameless one has no entry.
        const bool named = wildMalbeastIndex(g.combat().enemy().name) >= 0;
        CHECK((g.operatorRecord().reveals.malbeastsDefeated.size() > 0) == named);
        CHECK(!named || g.operatorRecord().reveals.malbeastsSeen.size() > 0);
        CHECK(Game(StartMode::Hatched, "paypup", &store).petRecord().bestDepth[zone] == 21);
        tapB(g);                                      // the readout, back to the walk
        CHECK(g.exploreWalk().zone() && g.exploreWalk().streak == 21);
        CHECK(g.sigilsKnown() == 0);   // depth alone teaches none: a guardian's riddle does
    }
}

// With no network to find, a guardian comes on every Nth Wi-Fi event of a walk, and sooner in
// the Crawl than in the Dive. An endless zone is kept by the ladder's last guardian.
void test_guardians_gather_in_the_crawl() {
    CHECK(kDarkWebCrawl.guardianEvery < kDeepWebDive.guardianEvery);
    CHECK(kDeepWebDive.guardianEvery == kNetDiscoveryEmptyGuardianStrikes);
    for (const int zone : {kDeepWebZone, kDarkWebZone}) {
        Game g{StartMode::Hatched, "bruinforce"};
        g.addCombatXp(600000);
        markEveryStoryRead(g);
        for (bool& s : g.liveOperator().world.sectorCleared) s = true;
        g.startEndlessZone(zone);
        stepTo(g, Game::Nav::ShiboleetHail, [&] {
            if (!g.exploreWalk().active) g.startEndlessZone(zone);
        });
        CHECK(g.nav() == Game::Nav::ShiboleetHail);
        CHECK(g.airwaves().networks().emptyStreak() == kEndlessZones[zone]->guardianEvery);
        CHECK(g.shiboleetMeeting().area == kAreaCount - 1);
    }
}

// A wild meets the pet partway: above its area's own level for a pet that has outgrown it.
void test_a_wild_climbs_toward_the_pet() {
    Game small{StartMode::Hatched, "bruinforce"}, big{StartMode::Hatched, "bruinforce"};
    big.addCombatXp(600000);
    setAutoProgress(big, false);
    walkIntoWild(small);
    walkIntoWild(big);
    CHECK(big.combat().enemy().level > small.combat().enemy().level);
}

// A visiting friend lends its power to one fight at a time, and says so.
void test_an_escort_fights_beside_the_pet() {
    Game g{StartMode::Hatched, "bruinforce"};
    g.addCombatXp(600000);
    setAutoProgress(g, false);
    walkIntoWild(g);
    const int alone = g.combat().player().powerMultPct;
    settle(g);
    leaveEvent(g);
    for (int i = 0; i < 50 && g.exploreWalk().escortBattles == 0; ++i) {
        stepTo(g, Game::Nav::Wifi, [] {});
        const bool friendly = g.wifiEvent()->outcome == Game::WifiOutcome::FriendlyVisit;
        tapB(g);
        CHECK(g.wifiEvent() == nullptr);
        if (friendly) CHECK(std::strncmp(g.exploreWalk().flavor, "ALLY BUFF X", 11) == 0);
        leaveEvent(g);
    }
    const int visits = g.exploreWalk().escortBattles;
    CHECK(visits == kAllyBuffBattles);
    g.setWalkStreak(0);
    stepTo(g, Game::Nav::Combat, [&] { CHECK(g.exploreWalk().escortBattles == visits); });
    CHECK(g.combat().player().powerMultPct == alone + kAllyBuffPowerPct);
    CHECK(g.exploreWalk().escortBattles == visits - 1);
}

// A warp spends its key, says what the rest took, and starts the step over.
void test_a_rest_says_what_it_took() {
    MemSaveStore store;
    Game g{StartMode::Hatched, "paypup", &store};
    g.startExplore(0, 0);
    g.livePet().model.setFragmentation(9);
    g.inventory().add("safe_mode_key", 1);
    uint32_t t = 0;
    for (int i = 0; i < kWalkAutoStepBeats / 2; ++i) g.tick(t += kHeartbeatMs);
    CHECK(g.exploreWalk().stepBeat > 0);
    CHECK(g.saveNow());
    g.onButton(chordAC());
    tapA(g);                                          // PING -> WARP
    tapB(g);
    CHECK(g.nav() == Game::Nav::WarpPicker);
    tapB(g);
    CHECK(g.nav() == Game::Nav::Idle && g.inventory().count("safe_mode_key") == 0);
    const int took = 9 - g.petRecord().model.fragmentation();
    CHECK(took > 0);
    CHECK(g.exploreWalk().flavor == "RESTED & RESTORED (-" + std::to_string(took) + " FRAG)");
    CHECK(g.exploreWalk().stepBeat == 0 && g.saveSchedule().dirty());
}

// A backup that is still up is left alone by the service that arms them.
void test_a_live_backup_is_not_armed_twice() {
    Game g{StartMode::Hatched, "paypup"};
    g.liveOperator().bits = kRigContinuousBackupCost;
    g.buyRigUpgrade(kRigRowContinuousBackup);
    g.startExplore(0, 0);
    g.returnToExplore();
    const uint32_t until = g.petRecord().armed.backupShield.saved();
    CHECK(g.backupShieldArmed());
    g.tick(5 * kHeartbeatMs);
    g.returnToExplore();
    CHECK(g.petRecord().armed.backupShield.saved() == until);
}

// Hearing something new pays the pet a little joy and a cache, common more often than not,
// told one of two ways; an old acquaintance pays XP.
void test_a_network_pays_by_how_well_it_is_known() {
    Game g{StartMode::Hatched};
    setAutoProgress(g, false);
    markEveryStoryRead(g);
    g.startExplore(0, 0);
    int happy = 0, common = 0, uncommon = 0, xp = 0, level = 0;
    const auto count = [&](const char* id) { return g.inventory().count(id); };
    const auto note = [&] {
        g.livePet().model.setHappiness(50);
        g.livePet().model.setHunger(90);
        g.livePet().model.setFragmentation(0);
        happy = g.petRecord().model.happiness();
        common = count("sealed_cache_common");
        uncommon = count("sealed_cache_uncommon");
        xp = g.petRecord().xp;
        level = g.petRecord().level;
    };
    const auto meet = [&](uint8_t id) {
        const uint8_t ap[6] = {2, 0, 0, 0, 0, id};
        leaveEvent(g);
        if (!g.exploreWalk().active) g.startExplore(0, 0);
        stepTo(g, Game::Nav::Wifi, [&] {
            if (!g.exploreWalk().active) g.startExplore(0, 0);
            g.registerNetwork(ap, "NET");
            note();
        });
    };
    int commons = 0, admired = 0;
    constexpr int kMet = 40;
    for (int i = 0; i < kMet; ++i) {
        meet(static_cast<uint8_t>(i));
        CHECK(g.wifiEvent()->discovery == NetDiscovery::New);
        CHECK(g.petRecord().model.happiness() == happy + kNetDiscoveryFoundHappyBonus);
        const int c = count("sealed_cache_common") - common;
        CHECK(c + count("sealed_cache_uncommon") - uncommon == 1);
        commons += c;
        admired += std::strstr(g.wifiEvent()->discoveryLine, "ADMIRING") != nullptr;
    }
    CHECK(commons > kMet / 2 && commons < kMet);
    CHECK(admired > 0 && admired < kMet);

    // The first ones met are heard often, so the last met is the stranger one of the known.
    for (int again = 0; again < 2; ++again)
        for (int i = 0; i < kMet - 1; ++i) meet(static_cast<uint8_t>(i));
    meet(kMet - 1);
    CHECK(g.wifiEvent()->discovery == NetDiscovery::Fond);
    CHECK(g.petRecord().level > level || g.petRecord().xp > xp);
}

// An egg hears a network arrive once, however often the sweep repeats it.
void test_an_egg_warms_once_to_a_network() {
    Game g{StartMode::FreshHatch};
    const uint8_t ap[6] = {2, 0, 0, 0, 0, 1};
    const uint32_t before = g.petRecord().bootHatchRemainMs;
    g.registerNetwork(ap, "NET");
    const uint32_t after = g.petRecord().bootHatchRemainMs;
    CHECK(after + kBootHatchNetworkAccelMs == before);
    g.registerNetwork(ap, "NET");
    CHECK(g.petRecord().bootHatchRemainMs == after);
}

// Radio settings and captures are owed a save the moment they change.
void test_what_the_radio_changes_is_owed_a_save() {
    MemSaveStore store;
    Game g{StartMode::Hatched, "paypup", &store};
    CHECK(g.saveNow());
    g.setApEnabled(true);
    CHECK(g.saveSchedule().dirty());
    CHECK(g.saveNow());
    const uint8_t ap[6] = {2, 0, 0, 0, 0, 9};
    g.registerHandshake(ap);
    CHECK(g.saveSchedule().dirty());
}

// A fight opens with the stats panel shut, whatever page the last one was left on.
void test_a_fight_opens_with_its_panel_shut() {
    Game g{StartMode::Hatched, "bruinforce"};
    g.addCombatXp(600000);
    setAutoProgress(g, false);
    walkIntoWild(g);
    CHECK(g.fightScreen().statsPage() == 0);
    tapB(g);
    CHECK(g.fightScreen().statsPage() == 1);
    settle(g);
    leaveEvent(g);
    if (!g.exploreWalk().active) g.startExplore(0, 0);
    stepTo(g, Game::Nav::Combat, [] {});
    CHECK(g.fightScreen().statsPage() == 0);
}
