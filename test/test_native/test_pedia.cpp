// test_pedia.cpp: native gates for the web 'Pedia state JSON and the roster it reads.
//
// One slice of the native suite; see test_gates.h for the shared fixtures and
// test_main.cpp for the roster that runs these. A save-vNN gate sits with the
// feature whose field it migrates, not in a migrations pile of its own.
#include "test_gates.h"
#include "core/app/achievement_goals.h"
#include "core/app/device_pages.h"
#include "core/net/update_source.h"
#include "core/model/boss_roster.h"
#include "core/model/combat_enemy.h"
#include "core/model/wild_roster.h"

// MoveLoadout::grant is the guard the wild-win move-drop roll relies on
// (game.cpp): granting an already-owned move must be a no-op, never a
// duplicate entry in owned(). Unit-level, not a game loop: the property
// belongs to MoveLoadout itself, independent of any RNG.
void test_move_loadout_grant_no_duplicate() {
    MoveLoadout mv = MoveLoadout::starting();
    CHECK(!mv.owns("buffer_overflow"));
    mv.grant("buffer_overflow");
    CHECK(mv.owns("buffer_overflow"));
    const int n = static_cast<int>(mv.owned().size());
    mv.grant("buffer_overflow");                   // already owned -> no-op
    CHECK(static_cast<int>(mv.owned().size()) == n);
}

// The wild-win reward path (game.cpp applyCombatResult) wires an independent
// move-drop roll (kWildMoveDropPct) right next to the existing item-drop roll, and the
// pool is the DEFEATED ENEMY'S WHOLE KIT: you learn a move by beating something that
// knows it, whether or not it got round to using it on you.
//
// Asserted as a CONTRAST rather than a bare "something dropped", because that is what
// tells the enemy's kit apart from any fixed table: at sub 0 an area-0 wild swings only
// the innate jab, so a hundred wins teach nothing at all; at sub 2 the ladder is
// {quick_jab, packet_storm, buffer_overflow} and NOTHING outside those two teachable
// names may ever be learned there. The old fixed pool carried rootkit_strike and
// null_route, so it would fail the second half even while passing the first.
static bool learnedMoveNamed(Game& g, const char* displayName) {
    for (int k = 0; k < g.log().size(); ++k) {
        const LogEntry& e = g.log().at(k);
        if (e.type != LogEventType::ItemGained) continue;
        if (std::strncmp(e.text, "LEARNED ", 8) != 0) continue;
        if (!displayName || std::strcmp(e.text + 8, displayName) == 0) return true;
    }
    return false;
}

// True when every move this pet was taught came out of `allowed`: the enemy's own kit.
static bool learnedOnlyFrom(Game& g, std::vector<const char*> allowed) {
    for (int k = 0; k < g.log().size(); ++k) {
        const LogEntry& e = g.log().at(k);
        if (e.type != LogEventType::ItemGained) continue;
        if (std::strncmp(e.text, "LEARNED ", 8) != 0) continue;
        bool ok = false;
        for (const char* a : allowed)
            if (std::strcmp(e.text + 8, a) == 0) { ok = true; break; }
        if (!ok) return false;
    }
    return true;
}

// Grind wild wins in one armed sub-area, stopping early once something is learned.
static bool farmForAMove(Game& g, int area, int sub, int tries) {
    setAutoProgress(g, false);
    for (int i = 0; i < tries; ++i) {
        g.startExplore(area, sub);
        walkToAnyCombat(g);
        if (g.nav() != Game::Nav::Combat) continue;
        uint32_t t = 0;
        for (int j = 0; j < 400 && g.combat().outcome() == Combat::Outcome::Ongoing; ++j)
            g.tick(t += kHeartbeatMs);
        g.onButton(press(Button::B));                    // dismiss -> apply reward
        if (learnedMoveNamed(g, nullptr)) return true;
    }
    return false;
}

void test_wild_win_can_drop_a_move() {
    // The default pet is a Paypup: a Ransomware-LINE pet, so startingForLine gives it
    // its line kit and nothing generic. Sub 2 of area 0 fields the depth ladder
    // {quick_jab, packet_storm, buffer_overflow} plus Citrus Circuit's own wild Attack:
    // its Defend waits for kWildAreaDefendSub. The jab is innate and never taught, so
    // those three names are the whole of what this rung can hand over, which is also the
    // proof the drop reads the ENEMY's kit rather than a table.
    Game deep{StartMode::Hatched};
    enterWalk(deep);
    CHECK(farmForAMove(deep, 0, 2, 40));
    // Ratio Debt is in the set because the WALK can also put Citrus Circuit's guardian
    // in front of the pet (game_shiboleet.cpp) and a guardian is beaten the same way
    // anything else is. It is not part of the rung's ladder (it is the one enemy on the
    // walk that is not drawn from it), which is exactly why naming it here rather than
    // filtering it out keeps this a claim about the ENEMY's kit.
    CHECK(learnedOnlyFrom(deep, {"Packet Storm", "Buffer Overflow", "Partial Download",
                                 "Ratio Debt"}));
    CHECK(deep.petRecord().moves.owns("packet_storm") ||
          deep.petRecord().moves.owns("buffer_overflow") ||
          deep.petRecord().moves.owns("partial_download") ||
          deep.petRecord().moves.owns("ratio_debt"));
    CHECK(!learnedMoveNamed(deep, "Quick Jab"));        // innate, never a reward

    // Sub 0 is the shallowest rung in the game and it still teaches, because an area's
    // wild Attack rides every rung: the ladder leaves the roster kit (the innate jab
    // alone) standing, and Citrus Circuit's own move is what makes the first wild a
    // player ever beats worth beating. Only that one: the Defend waits for depth.
    Game shallow{StartMode::Hatched};
    enterWalk(shallow);
    CHECK(farmForAMove(shallow, 0, 0, 40));
    CHECK(learnedOnlyFrom(shallow, {"Partial Download"}));
}

// wildMalbeast now rolls among 2 variants per sector tier instead of
// returning one fixed enemy: a pure-function check, no Game needed. Default
// variantRoll=0 (used by test_combat_force_enemy_first above) keeps returning
// the original tier-1 enemy, so that gate is unaffected.
void test_wild_malbeast_roster_variants() {
    CHECK(std::strcmp(wildMalbeast(1, 0).name, "GlitchHog") == 0);
    CHECK(std::strcmp(wildMalbeast(1, 0).name, wildMalbeast(1, 1).name) != 0);
    CHECK(std::strcmp(wildMalbeast(2, 0).name, wildMalbeast(2, 1).name) != 0);
    CHECK(std::strcmp(wildMalbeast(3, 0).name, wildMalbeast(3, 1).name) != 0);
}

// Namespace-disjoint guard: the wild-malbeast name pool must not
// intersect the raised roster's display names. A wild enemy that shares a name
// with a petware/malbeast in the / roster reads to a player as the same
// creature: this gate fails the instant a name collides, whichever side a future
// name is added on.
void test_wild_and_roster_names_disjoint() {
    ContentRegistry r = ContentRegistry::embedded();
    const auto roster = r.allCreatures();
    CHECK(!roster.empty());                       // guard against a vacuous pass
    for (int i = 0; i < kWildMalbeastCount; ++i) {   // the whole wild roster
        const char* wild = wildMalbeastAt(i).name;
        for (const CreatureDef* c : roster)
            CHECK(std::strcmp(wild, c->displayName) != 0);
    }
    // Boss enemy names are a third pool: hold the same invariant so a sub-area
    // boss (and the area gauntlet built from them) never reads as a roster creature the
    // player might raise. Cover every sub-area boss across both areas.
    for (int a = 0; a < kExplSectors; ++a)
        for (int sub = 0; sub < kExplSubAreas; ++sub)
            for (const CombatEnemy& round : subAreaBoss(a, sub).rounds)
                for (const CreatureDef* c : roster)
                    CHECK(std::strcmp(round.name, c->displayName) != 0);
}

// BOND from meals: a meal the pet had room for adds kBondFoodBp, and one it did not
// adds nothing, so stuffing a full pet cannot farm it.
void test_bond_from_meals() {
    Game hungry{StartMode::Hatched};
    hungry.model().setHunger(40);
    enterSlot(hungry, SubmenuId::Items);
    hungry.onButton(press(Button::B));               // open first food's detail
    hungry.onButton(press(Button::B));               // Use -> feed
    CHECK(hungry.nav() == Game::Nav::ModalFeeding);
    CHECK(hungry.petRecord().upgrades.bondBp[static_cast<int>(BondSource::Food)] == kBondFoodBp);

    Game full{StartMode::Hatched};
    full.model().setHunger(100);
    enterSlot(full, SubmenuId::Items);
    full.onButton(press(Button::B));
    full.onButton(press(Button::B));
    CHECK(full.petRecord().upgrades.bondBp[static_cast<int>(BondSource::Food)] == 0);
}

// BOND from fights: fight XP builds the adventure source one basis point per XP, up to
// its cap, and XP from anywhere else builds none. A capped source doubles every award.
void test_bond_from_fights_scales_xp() {
    Game g{StartMode::Hatched};
    const int adventure = static_cast<int>(BondSource::Adventure);
    CHECK(g.petRecord().xpWorth(100) == 100);
    g.addCombatXp(500);                         // farming, a Sinkhole, a Wi-Fi find
    CHECK(g.petRecord().upgrades.bondBp[adventure] == 0);
    g.addFightXp(50);
    CHECK(g.petRecord().upgrades.bondBp[adventure] == 50 * kBondAdventureBpPerXp);
    g.addFightXp(kBondSourceCapBp * 2);
    CHECK(g.petRecord().upgrades.bondBp[adventure] == kBondSourceCapBp);
    CHECK(g.petRecord().xpWorth(100) == 200);
}

// v74: Bond round-trips for the active pet and, positionally, for each pet on the shelf.
void test_save_v74_bond() {
    SaveData a;
    std::strcpy(a.active.id, "paypup");
    a.active.bondBp[0] = 100; a.active.bondBp[1] = 50; a.active.bondBp[2] = 10000;
    SaveStoredPet p1; std::strcpy(p1.id, "malbear");
    p1.bondBp[2] = 1234;
    SaveStoredPet p2; std::strcpy(p2.id, "cryptoshell");
    a.op.rack = {p1, p2};

    SaveData b;
    CHECK(deserializeSave(serializeSave(a), b));
    CHECK(b.active.bondBp[0] == 100 && b.active.bondBp[1] == 50 && b.active.bondBp[2] == 10000);
    CHECK(b.op.rack.size() == 2);
    if (b.op.rack.size() != 2) return;
    CHECK(b.op.rack[0].bondBp[2] == 1234 && b.op.rack[0].bondBp[0] == 0);
    CHECK(b.op.rack[1].bondBp[2] == 0);
}

// Battery SoC mapping (CFG "BATT" line): the portable helper the device reader
// leans on. Endpoints, clamping (a charging pack can read >4.2V), and monotonicity.
void test_battery_percent_from_mv() {
    CHECK(batteryPercentFromMilliVolts(4200) == 100);   // full
    CHECK(batteryPercentFromMilliVolts(3300) == 0);     // empty
    CHECK(batteryPercentFromMilliVolts(5000) == 100);   // clamp high (on charger)
    CHECK(batteryPercentFromMilliVolts(3000) == 0);     // clamp low
    const int mid = batteryPercentFromMilliVolts(3750); // ~halfway
    CHECK(mid >= 45 && mid <= 55);
    int prev = -1;                                       // non-decreasing across range
    for (int mv = 3000; mv <= 4300; mv += 50) {
        const int p = batteryPercentFromMilliVolts(mv);
        CHECK(p >= prev);
        prev = p;
    }
}

// The battery GLYPH's fill level: which of ICON_SYS_BATTERY's five frames a reading
// draws as, and the hysteresis that stops a reading resting on a band edge from
// alternating fills every sample.
void test_battery_level_bands() {
    // Each band's floor reads as its own level, and the one below it does not.
    for (int lvl = 1; lvl < kBatteryLevels; ++lvl) {
        CHECK(batteryLevel(kBatteryLevelFloorPct[lvl]) == lvl);
        CHECK(batteryLevel(kBatteryLevelFloorPct[lvl] - 1) == lvl - 1);
    }
    CHECK(batteryLevel(0) == 0);                       // flat = the empty shell
    CHECK(batteryLevel(100) == kBatteryLevels - 1);    // full = every bar

    // Monotonic: a battery that only falls can never draw MORE bars than it did.
    int prev = kBatteryLevels;
    for (int pct = 100; pct >= 0; --pct) {
        const int lvl = batteryLevel(pct);
        CHECK(lvl <= prev);
        prev = lvl;
    }

    // With nothing on screen yet (-1) a reading lands at its true level.
    CHECK(batteryLevelStable(100, -1) == kBatteryLevels - 1);
    CHECK(batteryLevelStable(0, -1) == 0);

    // Sitting ON a band edge holds whichever fill is already drawn, from either side.
    const int edge = kBatteryLevelFloorPct[2];
    CHECK(batteryLevel(edge) == 2);
    CHECK(batteryLevelStable(edge, 1) == 1);           // drawn low: stays low
    CHECK(batteryLevelStable(edge, 2) == 2);           // drawn high: stays high

    // Clearing the edge by the margin is what moves it, in both directions.
    CHECK(batteryLevelStable(edge + kBatteryLevelHysteresisPct, 1) == 2);
    CHECK(batteryLevelStable(edge - kBatteryLevelHysteresisPct - 1, 2) == 1);
}

// Smoothing: one noisy sample must not swing the readout, and a real change must
// still arrive, including the last point of it, which a plain integer EMA cannot
// close because the division truncates back to where it started.
void test_battery_percent_smoothing() {
    CHECK(smoothBatteryPercent(-1, 73) == 73);         // no history: land as-is

    // A lone spike moves the reading a little, not all the way.
    const int nudged = smoothBatteryPercent(80, 40);
    CHECK(nudged < 80 && nudged > 40);

    // A sustained change converges, and lands exactly rather than stalling short.
    int p = 80;
    for (int i = 0; i < 40; ++i) p = smoothBatteryPercent(p, 40);
    CHECK(p == 40);

    // The one-point gap both ways: the case the rounding guard exists for.
    CHECK(smoothBatteryPercent(50, 51) == 51);
    CHECK(smoothBatteryPercent(50, 49) == 49);
    CHECK(smoothBatteryPercent(50, 50) == 50);         // no drift when nothing moved

    // Smoothing never leaves the range a percentage is allowed to be in.
    for (int prev = 0; prev <= 100; prev += 7)
        for (int s = 0; s <= 100; s += 7) {
            const int out = smoothBatteryPercent(prev, s);
            CHECK(out >= 0 && out <= 100);
        }
}

// A reading is only noise against a recent one: a night on the charger shows as it is.
void test_an_old_battery_reading_is_forgotten() {
    Game g{StartMode::Hatched};
    PowerStatus p;
    p.present = true;
    p.percent = 20;
    g.setPowerStatus(p);
    p.percent = 100;
    g.tick(60000);
    g.setPowerStatus(p);
    CHECK(g.deviceStatus().powerStatus().percent == 40);      // a minute on: eased in
    g.tick(8u * 60 * 60 * 1000);
    p.percent = 90;
    g.setPowerStatus(p);
    CHECK(g.deviceStatus().powerStatus().percent == 90);
    CHECK(g.deviceStatus().batteryLevel() == batteryLevel(90));
}

// Web 'Pedia slice -----------------------------------

// Game::setHackerTag: the one safe write the web 'Pedia is allowed. Validates
// length (1..kHackerTagMax) and charset (A-Z0-9_) before mutating, and a reject
// must leave the live tag untouched.
void test_set_hacker_tag_validates() {
    Game g{StartMode::Hatched};
    const std::string original = g.operatorRecord().hackerTag;

    CHECK(g.setHackerTag("NEWTAG_1"));
    CHECK(std::strcmp(g.operatorRecord().hackerTag, "NEWTAG_1") == 0);

    // Reject: empty.
    CHECK(!g.setHackerTag(""));
    CHECK(std::strcmp(g.operatorRecord().hackerTag, "NEWTAG_1") == 0);   // unchanged

    // Reject: too long (> kHackerTagMax).
    std::string tooLong(kHackerTagMax + 1, 'A');
    CHECK(!g.setHackerTag(tooLong.c_str()));
    CHECK(std::strcmp(g.operatorRecord().hackerTag, "NEWTAG_1") == 0);

    // Reject: bad charset (lowercase, punctuation, space).
    CHECK(!g.setHackerTag("lower"));
    CHECK(!g.setHackerTag("BAD-TAG"));
    CHECK(!g.setHackerTag("HAS SPACE"));
    CHECK(std::strcmp(g.operatorRecord().hackerTag, "NEWTAG_1") == 0);

    // Exactly kHackerTagMax chars is the boundary: must be accepted.
    std::string maxLen(kHackerTagMax, 'Z');
    CHECK(g.setHackerTag(maxLen.c_str()));
    CHECK(std::strcmp(g.operatorRecord().hackerTag, maxLen.c_str()) == 0);

    CHECK(g.setHackerTag(original.c_str()));  // restore, tidy
}

// buildPediaStateJson: on a known (Hatched) state, the payload is well-formed
// enough to eyeball (balanced braces) and contains the fields a live device
// reload most needs. The tag, the bits, and the active pet's own "hatched"
// entry in `pets`.
void test_pedia_state_json_shape() {
    Game g{StartMode::Hatched, "paypup"};
    CHECK(g.setHackerTag("NETRUNNER_9"));

    const std::string json = buildPediaStateJson(g);
    CHECK(!json.empty());
    CHECK(json.front() == '{' && json.back() == '}');

    // Braces/brackets balance (a cheap parseable-ness smoke check without
    // pulling in a JSON library).
    int braces = 0, brackets = 0;
    for (char c : json) {
        if (c == '{') ++braces;
        else if (c == '}') --braces;
        else if (c == '[') ++brackets;
        else if (c == ']') --brackets;
    }
    CHECK(braces == 0 && brackets == 0);

    CHECK(json.find("\"hacker_tag\":\"NETRUNNER_9\"") != std::string::npos);
    CHECK(json.find("\"currency_bits\":") != std::string::npos);
    // The landing page's three lifetime tallies, each off its own count.
    g.liveOperator().networksSeen = 137;
    g.liveOperator().cant.handshakesSeen = 6;
    const std::string tallied = buildPediaStateJson(g);
    CHECK(tallied.find("\"networks_seen\":137,") != std::string::npos);
    CHECK(tallied.find("\"handshakes\":6,") != std::string::npos);
    CHECK(tallied.find("\"species_raised\":" +
                       std::to_string(g.operatorRecord().shelves.raisedCreatures.size()) + ",") !=
          std::string::npos);
    CHECK(json.find("\"active_pet\":{") != std::string::npos);
    CHECK(json.find("\"species\":\"paypup\"") != std::string::npos);
    // The active pet must reveal as "hatched" in the pets{} map.
    CHECK(json.find("\"paypup\":\"hatched\"") != std::string::npos);
    // A never-touched creature in the same line stays locked.
    CHECK(json.find("\"bruinforce\":\"locked\"") != std::string::npos);
    // A never-encountered malbeast stays locked; every achievement bit starts
    // incomplete on a fresh Hatched-seam Game.
    CHECK(json.find("\"glitchhog\":\"locked\"") != std::string::npos);
    CHECK(json.find("\"DEVTOOLS_INTRUDER\":\"incomplete\"") != std::string::npos);
}

// A fresh boot (FreshHatch: the real "empty save" first-boot path,
// redesign) lays the Boot-Sector egg immediately rather than leaving pet()
// null, so this exercises the "unhatched egg" shape rather than JSON null.
// buildPediaStateJson defensively emits `null` if pet() ever IS nullptr (no
// public path constructs that today, per Game::startHatch's every branch
// assigning the pet), so this gate covers the realistic case instead.
void test_pedia_state_json_fresh_hatch_egg() {
    Game g{StartMode::FreshHatch};
    pickFirstEggLine(g);
    CHECK(g.pet() != nullptr);          // the egg IS a creature (CryptoShell)
    CHECK(g.petRecord().inEggPhase());
    const std::string json = buildPediaStateJson(g);
    CHECK(json.find("\"active_pet\":{") != std::string::npos);
    CHECK(json.find("\"species\":\"cryptoshell\"") != std::string::npos);
    CHECK(json.find("\"stage\":\"BOOT SECTOR\"") != std::string::npos);
    CHECK(json.find("\"cryptoshell\":\"hatched\"") != std::string::npos);
}

// The recipes{} block alone. items{} and recipes{} are keyed alike on purpose (a
// method is named by the dish it cooks), so a bare find() over the whole payload would
// happily match the wrong map's entry for the same id.
static std::string recipesBlock(const std::string& json) {
    const size_t k = json.find("\"recipes\":{");
    if (k == std::string::npos) return "";
    return json.substr(k, json.find('}', k) - k);
}

// The 'Pedia's two KITCHEN axes, which the FOOD tab masks independently: items{} is
// "ever held" (OperatorShelves::itemCollected, the cuisine ladder's own tally) and recipes{} is
// whether the METHOD has been won. Holding a dish must not imply knowing how to cook
// it (several are sold on shelves), and eating one must not un-reveal it, which is
// exactly what keying items{} on current possession used to do.
void test_pedia_state_kitchen_axes() {
    Game g{StartMode::Hatched};
    uint32_t t = 0;

    // Nothing met, nothing known.
    CHECK(recipesBlock(buildPediaStateJson(g))
              .find("\"pwnzu_patched_noodles\":\"locked\"") != std::string::npos);

    // Meet the dish, then eat it to zero: it stays revealed.
    g.inventory().add("pwnzu_patched_noodles", 1);
    g.tick(t += kAchSweepIntervalMs);                    // sweepCollectedItems runs here
    CHECK(g.inventory().remove("pwnzu_patched_noodles", 1));
    CHECK(!g.inventory().has("pwnzu_patched_noodles"));
    {
        const std::string json = buildPediaStateJson(g);
        CHECK(json.find("\"pwnzu_patched_noodles\":\"unlocked\"") != std::string::npos);
        // ...and the method is still its own, unwon question.
        CHECK(recipesBlock(json).find("\"pwnzu_patched_noodles\":\"locked\"") !=
              std::string::npos);
    }

    // Win the method (index 0 IS that dish's row) and only the recipes{} half flips.
    g.grantRecipe(0);
    CHECK(recipesBlock(buildPediaStateJson(g))
              .find("\"pwnzu_patched_noodles\":\"known\"") != std::string::npos);
}

// Save v25: web-'Pedia reveal-state bookkeeping -----

// wildMalbeastIndex: name -> roster index; anything outside the
// wild roster (a boss/Sim-dummy/unknown name) misses.
void test_wild_malbeast_index_mapping() {
    CHECK(wildMalbeastIndex("GlitchHog") == 0);
    CHECK(wildMalbeastIndex("Segfault Pup") == 1);
    CHECK(wildMalbeastIndex("Packet Wraith") == 2);
    CHECK(wildMalbeastIndex("Cache Ghoul") == 3);
    CHECK(wildMalbeastIndex("Buffer Wyrm") == 4);
    CHECK(wildMalbeastIndex("Kernel Leviathan") == 5);
    CHECK(wildMalbeastIndex("PHISH PHRY") == -1);     // a sub-area boss name
    CHECK(wildMalbeastIndex("Basic Dummy") == -1);    // a Sim dummy
    CHECK(wildMalbeastIndex("Lethal") == -1);         // the debug unbeatable enemy
    CHECK(wildMalbeastIndex(nullptr) == -1);
}

// Save v25 round-trip: seenCreatures + both malbeast masks survive a raw
// serialize/deserialize cycle, and a real Game::captureSave -> persistSave -> reload
// round-trips the same state through the public API. (The v25 achievements u32 that used
// to ride here is no longer written: v40 replaced it with a wire-indexed bitset, whose
// own round-trip and migration are gated separately.)
void test_save_v25_roundtrip() {
    SaveData a; std::strcpy(a.active.id, "paypup"); a.active.generation = 1;
    a.op.seenCreatures.push_back(SaveId{"malbear"});
    a.op.seenCreatures.push_back(SaveId{"berserkernel"});
    a.op.malbeastSeen = {0x2A, 0, 0x20, 0, 0x08};   // rows 1, 3, 5, 21 and 35
    a.op.malbeastDefeated = {0x01, 0, 0x10, 0, 0x04};   // rows 0, 20 and 34
    SaveData out;
    CHECK(deserializeSave(serializeSave(a), out));
    CHECK(out.op.seenCreatures.size() == 2);
    CHECK(std::strcmp(out.op.seenCreatures[0].id, "malbear") == 0);
    CHECK(std::strcmp(out.op.seenCreatures[1].id, "berserkernel") == 0);
    CHECK(out.op.malbeastSeen == a.op.malbeastSeen);
    CHECK(out.op.malbeastDefeated == a.op.malbeastDefeated);

    // A row past the roster marks a wild that has no entry, so a device drops it.
    {
        MemSaveStore store;
        store.save(serializeSave(a));
        Game g{StartMode::Hatched, "paypup", &store};
        CHECK(g.operatorRecord().reveals.malbeastsSeen.size() == 3);
        CHECK(g.operatorRecord().reveals.malbeastsDefeated.size() == 1);
    }

    // Game-level round trip through captureSave/persistSave/applySave (mirrors the
    // v24 gate's "Live round-trip" section).
    MemSaveStore store;
    {
        Game g{StartMode::Hatched, "malbear", &store};
        g.markCreatureSeen("berserkernel");
        g.unlockAchievement("BIT_BARON");
        g.tick(kSaveAutosaveMs + kHeartbeatMs);   // autosave
    }
    Game g2(StartMode::Hatched, "paypup", &store);   // hatchedCreature ignored: store wins
    CHECK(facedInCombat(g2, "berserkernel"));
    CHECK(g2.hasAchievement("BIT_BARON"));
}

// v27: the rig-upgrade levels round-trip.
void test_save_v27_roundtrip() {
    SaveData a; std::strcpy(a.active.id, "paypup"); a.active.generation = 1;
    a.op.rackSlotUpgradeCount = 3;
    a.op.scrapingClusterLevel = 7;
    a.op.dataMiningLevel = 12;
    SaveData out;
    CHECK(deserializeSave(serializeSave(a), out));
    CHECK(out.op.rackSlotUpgradeCount == 3);
    CHECK(out.op.scrapingClusterLevel == 7);
    CHECK(out.op.dataMiningLevel == 12);

    // Game-level round trip through captureSave/persistSave/applySave.
    MemSaveStore store;
    {
        Game g{StartMode::Hatched, "malbear", &store};
        g.liveOperator().bits = 100000000;
        g.buyRigUpgrade(kRigRowRackSlot);
        g.buyRigUpgrade(kRigRowScraping);
        g.buyRigUpgrade(kRigRowDataMining);
        g.tick(kSaveAutosaveMs + kHeartbeatMs);   // autosave
    }
    Game g2(StartMode::Hatched, "paypup", &store);
    CHECK(g2.rig().level[kRigRowRackSlot] == 1);
    CHECK(g2.rig().level[kRigRowScraping] == 1);
    CHECK(g2.rig().level[kRigRowDataMining] == 1);
}

// v32: rigLevelsExt (Rig Shop rows beyond the legacy 11) round-trips.
void test_save_v32_roundtrip() {
    SaveData a; std::strcpy(a.active.id, "paypup"); a.active.generation = 1;
    a.op.rigLevelsExt = {5, 9};
    SaveData out;
    CHECK(deserializeSave(serializeSave(a), out));
    CHECK(out.op.rigLevelsExt.size() == 2 && out.op.rigLevelsExt[0] == 5 && out.op.rigLevelsExt[1] == 9);
}

// --- The pet page's own two blocks -----------------------------------------

// One `active_pet` field, sliced out so a bare find() over the whole payload cannot
// match the same id in one of the top-level maps (moves{} and items{} carry every id
// these two do).
static std::string activePetBlock(const std::string& json) {
    const size_t k = json.find("\"active_pet\":{");
    if (k == std::string::npos) return "";
    int depth = 0;
    for (size_t i = k + 13; i < json.size(); ++i) {
        if (json[i] == '{') ++depth;
        else if (json[i] == '}' && --depth == 0) return json.substr(k, i - k + 1);
    }
    return "";
}

// The kit SCOPE the pet page draws its grid from: every move this creature's line can
// ever hold, and nothing else. Ownership is not repeated here: the top-level moves{}
// map already carries it, and two answers to one question is two things to keep in step.
void test_pedia_state_publishes_the_pets_learnable_kit() {
    Game g{StartMode::Hatched, "paypup"};      // Ransomware
    const std::string pet = activePetBlock(buildPediaStateJson(g));
    CHECK(!pet.empty());
    CHECK(pet.find("\"learnable\":[") != std::string::npos);

    // A generic move is in scope for anybody...
    CHECK(pet.find("\"quick_jab\"") != std::string::npos);
    // ...its own line's signature is in scope...
    bool sawOwnLine = false, sawOtherLine = false;
    for (const MoveDef* mv : g.content().allMoves()) {
        if (!mv->line) continue;
        const bool listed =
            pet.find("\"" + std::string(mv->id) + "\"") != std::string::npos;
        if (std::strcmp(mv->line, "ransomware") == 0) sawOwnLine |= listed;
        else sawOtherLine |= listed;
    }
    CHECK(sawOwnLine);
    // ...and another line's never is.
    CHECK(!sawOtherLine);
}

// The ONE-SHOTS: the per-pet gates a new egg is the only way to clear. Every row that
// carries such an effect is listed, and its state flips the moment this pet spends it.
void test_pedia_state_publishes_the_pets_one_shot_items() {
    Game g{StartMode::Hatched, "paypup"};
    {
        const std::string pet = activePetBlock(buildPediaStateJson(g));
        CHECK(pet.find("\"lifetime_items\":{") != std::string::npos);
        CHECK(pet.find("\"yubi_cookie\":\"unspent\"") != std::string::npos);
        CHECK(pet.find("\"restore_point\":\"unspent\"") != std::string::npos);
        // An ordinary item is not in the block at all: it has nothing to spend.
        CHECK(pet.find("\"rollback\"") == std::string::npos);
    }

    // Spend one, the way a player does, and only that one changes.
    g.model().addCareMistake(1);                 // something for it to shave
    g.inventory().add("yubi_cookie", 1);
    useItem(g, "yubi_cookie");
    {
        const std::string pet = activePetBlock(buildPediaStateJson(g));
        CHECK(pet.find("\"yubi_cookie\":\"spent\"") != std::string::npos);
        CHECK(pet.find("\"restore_point\":\"unspent\"") != std::string::npos);
    }

    // Every listed row really does carry a once-per-lifetime effect, so the block can
    // never quietly grow an item that has nothing to do with this.
    for (const ItemDef* it : g.content().allItems()) {
        const bool listed = activePetBlock(buildPediaStateJson(g))
                                .find("\"" + std::string(it->id) + "\":\"") !=
                            std::string::npos;
        if (listed) CHECK(itemIsOncePerPetLifetime(*it));
    }
}

// A browser reaches the bundle and nothing beside it.
void test_pedia_serves_only_the_bundle() {
    for (const char* entry : {"", "/", "/pedia", "/pedia/", "/?x=1", "/pedia?from=qr"})
        CHECK(bundleFile(entry) == kPediaIndex);
    CHECK(bundleFile("/style.css?v=2") == "style.css");
    CHECK(bundleFile("/assets/ICON_STAT.png") == "assets/ICON_STAT.png");
    for (const char* out : {"/../network_ledger.bin", "/assets/../../audit_a.pcap", "//etc",
                            "/..\\x"})
        CHECK(bundleFile(out).empty());
    CHECK(std::string(bundleMimeType("index.html")) == "text/html");
    CHECK(std::string(bundleMimeType("data/pedia_data.js")) == "application/javascript");
    CHECK(std::string(bundleMimeType("VERSION")) == "application/octet-stream");
}

// What the setup page and the rename send and get. Names come off the air, so any byte can
// be in one.
void test_setup_requests_read_and_answer() {
    CHECK(scanningNetworksJson() == "{\"scanning\":true,\"networks\":[]}");
    CHECK(heardNetworksJson({{"a\"b\\", -40, true}, {"home", -71, false}}) ==
          "{\"scanning\":false,\"networks\":["
          "{\"ssid\":\"a\\\"b\\\\\",\"rssi\":-40,\"open\":true},"
          "{\"ssid\":\"home\",\"rssi\":-71,\"open\":false}]}");
    // One row per name, the strongest: a house with three access points is one network.
    CHECK(heardNetworksJson({{"home", -40, false}, {"", -45, true}, {"home", -80, true}}) ==
          "{\"scanning\":false,\"networks\":["
          "{\"ssid\":\"home\",\"rssi\":-40,\"open\":false}]}");
    const auto refused = [](size_t ssid, size_t pass) {
        return homeNetworkProblem(std::string(ssid, 's').c_str(),
                                  std::string(pass, 'p').c_str()) != nullptr;
    };
    CHECK(!refused(1, 0) && !refused(32, 8) && !refused(4, 63));
    CHECK(refused(0, 8) && refused(33, 8) && refused(4, 1) && refused(4, 7) && refused(4, 64));
    CHECK(jsonStringField("{ \"tag\" : \"NEW_1\" }", "tag") == "NEW_1");
    for (const char* bad : {"", "{}", "{\"tag\"}", "{\"tag\":", "{\"tag\":\"NEW", "{\"tag\":7}"})
        CHECK(jsonStringField(bad, "tag").empty());
    CHECK(htmlEscape("<a href='x'>&\"") == "&lt;a href=&#39;x&#39;&gt;&amp;&quot;");
    CHECK(setupWanted(false, NetState::Idle) && setupWanted(true, NetState::Failed));
    CHECK(!setupWanted(true, NetState::Idle) && !setupWanted(true, NetState::Online));
}

// The pages built into the firmware: a form takes no more than the device will, a name typed
// or heard can't become markup, and a board without a part isn't offered it.
void test_device_pages_offer_what_the_board_has() {
    const auto has = [](const std::string& page, const std::string& part) {
        return page.find(part) != std::string::npos;
    };
    const auto takes = [&](const std::string& page, const char* id, size_t most) {
        const size_t at = page.find(std::string("<input id='") + id + "'");
        CHECK(at != std::string::npos);
        return has(page.substr(at, page.find('>', at) - at),
                   "maxlength='" + std::to_string(most) + "'");
    };
    const std::string full = setupPage("https://box.local/<b>");
    CHECK(takes(full, "pass", kPassphraseMax) && takes(full, "tag", kHackerTagMax));
    CHECK(takes(full, "url", kUpdateUrlCap - 1));
    CHECK(has(full, "placeholder='https://box.local/&lt;b&gt;'"));
    CHECK(has(setupPage(""), "placeholder='https://.../manifest.json'"));
    const std::string fixed = setupPage(nullptr);
    CHECK(has(fixed, "id='ssid'") && !has(fixed, "id='url'") && !has(fixed, "gourl"));

    const std::string card = landingPage("L33T", "<PAYPUP>", "/setup");
    CHECK(has(card, "L33T") && has(card, "&lt;PAYPUP&gt;") && has(card, "href='/setup'"));
    const std::string bare = landingPage("L33T", nullptr, nullptr);
    CHECK(has(bare, "UNHATCHED EGG") && !has(bare, "href"));
}

// What the update source field may store: anything else would shadow a working address.
void test_update_source_takes_only_an_address_it_can_fetch() {
    const std::string stem = "http://a/";
    const auto ok = [](const std::string& url) { return updateUrlProblem(url.c_str()) == nullptr; };
    CHECK(ok("https://box.local:8000/dist/manifest.json") && ok(stem));
    CHECK(ok(stem + std::string(kUpdateUrlCap - 1 - stem.size(), 'x')));
    CHECK(!ok(stem + std::string(kUpdateUrlCap - stem.size(), 'x')));
    for (const char* bad : {"", "box.local", "ftp://a/", "HTTPS://a/", "http://a/b c",
                            "https://a/\n", "http://", "https:///manifest.json"})
        CHECK(!ok(bad));
}

// Each ladder reaches the site as how far along it is out of how far it goes, and a one-off
// moment, which has nothing between not done and done, is left out.
void test_pedia_state_measures_every_ladder() {
    Game g{StartMode::Hatched, "paypup"};
    const std::string json = buildPediaStateJson(g);
    const std::string ladders = json.substr(json.find("\"achievement_progress\":{"));
    for (int i = 0; i < kAchievementCount; ++i) {
        const AchievementDef& d = kAchievements[i];
        const std::string id = fmt("\"%s\":", d.id);
        if (d.series == AchSeries::Event) CHECK(ladders.find(id) == std::string::npos);
        else CHECK(ladders.find(id + fmt("{\"value\":%d,\"goal\":%d}", g.achValue(d),
                                         achievementGoal(d))) != std::string::npos);
    }
}

// A creature is met once: a second sighting adds nothing, and neither does one already raised.
void test_pedia_a_creature_is_met_once() {
    Game g{StartMode::Hatched, "paypup"};
    const auto& seen = g.operatorRecord().reveals.seenCreatures;
    g.markCreatureSeen("tadpoll");
    g.markCreatureSeen("berserkernel");
    g.markCreatureSeen("tadpoll");
    CHECK(seen.size() == 2);
    g.markCreatureSeen("paypup");
    CHECK(seen.size() == 2 && !facedInCombat(g, "paypup"));
}
