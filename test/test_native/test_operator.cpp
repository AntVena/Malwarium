// test_operator.cpp: native gates for the Operator record (core/app/operator.h): what an old
// or damaged save loads as, what an older build can still read, and the flag locks.
//
// That every field survives a round trip is test_every_operator_field_is_saved
// (test_persistence.cpp). One slice of the native suite; see test_gates.h for the shared
// fixtures and test_main.cpp for the roster that runs these.
#include "test_gates.h"

#include "core/app/operator.h"
#include "core/content/content_recipes.h"

namespace {

const ContentRegistry& reg() {
    static const ContentRegistry r = ContentRegistry::embedded();
    return r;
}
SaveId sid(const char* id) {
    SaveId s;
    std::strncpy(s.id, id, kSaveIdCap - 1);
    return s;
}
// What a save of this build holds before anything is done: the blob each gate then ages or
// damages.
SaveOperator fresh() { return Operator{}.saved(reg(), 0); }
Operator loaded(const SaveOperator& s, const char* installed = "") {
    SaveId active[kModSlots];
    active[0] = sid(installed);
    return Operator::loaded(s, active, reg());
}
SaveStoredPet stored(const char* id) {
    SaveStoredPet p;
    std::strcpy(p.id, id);
    return p;
}

}  // namespace

// --- Gate: a save from before mod counts brings back each spare, but not the installed ones ---
void test_operator_loads_spares_from_before_counts() {
    const char* a = reg().modByWire(1)->id;
    const char* b = reg().modByWire(3)->id;
    SaveOperator s = fresh();
    s.hasModCountData = false;
    s.ownedMods = {sid(a), sid(b), sid(b), sid("no_such_mod")};
    s.hasPermanentModData = true;
    const Operator later = loaded(s, a);
    CHECK(later.modPool.countOf(a) == 1 && later.modPool.countOf(b) == 2);
    CHECK(later.modPool.owned().size() == 2);
    s.hasPermanentModData = false;   // this one still listed the installed mod as a spare
    const Operator earliest = loaded(s, a);
    CHECK(earliest.modPool.countOf(a) == 0 && earliest.modPool.countOf(b) == 2);
}

// --- Gate: a save from before the achievement bitset keeps them, and has them all to tell ---
void test_operator_loads_achievements_from_the_first_mask() {
    SaveOperator s = fresh();
    s.achievementsMask = 0x80402010u;
    CHECK(loaded(s).reveals.achEarned[0] == 0);   // the bitset is there: the mask is history
    s.achievementEarned.clear();
    s.achievementNotified.clear();
    const OperatorReveals v = loaded(s).reveals;
    CHECK(v.achEarned[0] == 0x10 && v.achEarned[1] == 0x20);
    CHECK(v.achEarned[2] == 0x40 && v.achEarned[3] == 0x80);
    for (const uint8_t told : v.achNotified) CHECK(told == 0);
}

// --- Gate: a save from before sub-areas had flags reads a cleared area as cleared through ---
void test_operator_loads_a_world_without_sub_areas() {
    SaveOperator s = fresh();
    s.sectorCleared = {1};
    s.bossUnlocked = {1, 1};
    s.subCleared.clear();
    s.subBossUnlocked.clear();
    const OperatorWorld w = loaded(s).world;
    for (int sub = 0; sub < kSubAreasPerArea; ++sub) {
        CHECK(w.subAreaCleared(0, sub) && w.subBossReady(0, sub));
        CHECK(!w.subAreaCleared(1, sub) && !w.subBossReady(1, sub));
    }
}

// --- Gate: a damaged save hands out nothing that was not earned ---
void test_operator_loads_damage_as_nothing() {
    SaveOperator s = fresh();
    s.bwUpgradeCount = s.rackSlotUpgradeCount = -3;
    s.scrapingClusterLevel = s.dataMiningLevel = -3;
    s.titlesUnlocked = 0xFFFFFFFFu;
    const Operator o = loaded(s);
    for (int row = 0; row < kRigUpgradeCount; ++row) CHECK(o.rig.level[row] == 0);
    CHECK(o.world.titlesUnlocked == (1u << kAreaCount) - 1u);

    s.titlesUnlocked = 0x1;
    s.equippedTitle = 1;
    CHECK(loaded(s).world.equippedTitle == -1);
    s.equippedTitle = 0;
    CHECK(loaded(s).world.equippedTitle == 0);

    // More shakes spent than were ever captured is an empty purse, and none is not a debt.
    s.handshakesSeen = 5;
    s.shakesSpent = 9;
    CHECK(loaded(s).cant.shakesSpent == 5);
    s.shakesSpent = -4;
    CHECK(loaded(s).cant.shakesSpent == 0);

    // A crew needs the home network it was joined over.
    std::strcpy(s.crewId, "shell_smashers");
    CHECK(loaded(s).crewIndex == -1);
    s.homeNetworkKey = 7;
    CHECK(loaded(s).crewIndex == crewIndexById("shell_smashers"));

    s.flagLocks.clear();
    s.flagLocks.push_back({0, 60000});
    for (int i = 1; i <= kFlagLockCap + 3; ++i)
        s.flagLocks.push_back({static_cast<uint64_t>(i), 60000});
    const std::vector<FlagLock> locks = loaded(s).cant.flagLocks;
    CHECK(locks.size() == static_cast<size_t>(kFlagLockCap));
    CHECK(!locks.empty() && locks[0].bssid == 1);
}

// --- Gate: what this build no longer has is dropped, and a renamed thing is counted once ---
void test_operator_loads_what_the_content_still_has() {
    SaveOperator s = fresh();
    // A rename can retire two ids onto one, so a list may name the same creature twice.
    s.seenCreatures = {sid("kalico"), sid("kalico"), sid("no_such_pet"), sid("malbear")};
    s.raisedCreatures = s.seenCreatures;
    s.rack = {stored("no_such_pet"), stored("kalico")};
    SaveRecord gone;
    std::strcpy(gone.id, "no_such_pet");
    s.records = {gone};
    s.arcadeIds = {sid("no_such_game"), sid("fragger")};
    s.arcadePlays = {77, 4};
    s.arcadeWins = {77, 3};
    s.arcadeBest = {77, 2};
    const Operator o = loaded(s);
    CHECK(o.reveals.seenCreatures.size() == 2 && o.shelves.raisedCreatures.size() == 2);
    CHECK(o.arch.rack.size() == 1 && std::strcmp(o.arch.rack[0].id, "kalico") == 0);
    CHECK(o.arch.records.size() == 1);   // the shelf still names a pet it cannot draw
    const int row = arcadeGameIndexById("fragger");
    for (int i = 0; i < kArcadeMaxCabinets; ++i) {
        CHECK(o.tallies.arcadePlays[i] == (i == row ? 4 : 0));
        CHECK(o.tallies.arcadeWins[i] == (i == row ? 3 : 0));
        CHECK(o.tallies.arcadeBest[i] == (i == row ? 2 : 0));
    }
    CHECK(o.tallies.flagsHeld == 0);
}

// --- Gate: an older build still finds what it knows how to read ---
void test_operator_saves_what_an_older_build_reads() {
    Operator o;
    for (uint8_t& b : o.rig.recipesOwned) b = 0;
    o.rig.recipesOwned[0] = 0x21;
    o.rig.recipesOwned[3] = 0x84;
    o.world.subBossUnlocked[2][4] = true;
    o.shelves.speciesDives.push_back({reg().creature("phishlet"), 31});
    const SaveOperator s = o.saved(reg(), 0);
    CHECK(s.recipesUnlocked == 0x84000021u);
    for (int a = 0; a < kAreaCount; ++a) CHECK(s.bossUnlocked[a] == (a == 2 ? 1 : 0));
    CHECK(s.arcadeIds.empty());   // a cabinet nobody has played takes no row
    CHECK(loaded(s).shelves.deepestDive("phishlet") == 31);
}

// --- Gate: a flag lock holds for its time, once per network, and the soonest gives way ---
void test_operator_flag_locks_hold_and_lapse() {
    OperatorCant c;
    c.lockFlag(1, 1000, 0);
    CHECK(c.flagLocked(1, 999) && !c.flagLocked(1, 1000) && !c.flagLocked(2, 0));
    c.lockFlag(1, 5000, 500);   // lost again: the one lock, for longer
    CHECK(c.flagLocks.size() == 1 && c.flagLocked(1, 5000));
    c.lockFlag(2, 1000, 9000);  // the first has run out, and goes
    CHECK(c.flagLocks.size() == 1 && c.flagLocks[0].bssid == 2);

    OperatorCant full;
    for (int i = 0; i < kFlagLockCap; ++i)
        full.lockFlag(static_cast<uint64_t>(i + 1), i == 3 ? 1000u : 5000u + i, 0);
    full.lockFlag(99, 9000, 0);
    CHECK(full.flagLocks.size() == static_cast<size_t>(kFlagLockCap));
    CHECK(full.flagLocked(99, 0) && !full.flagLocked(4, 0) && full.flagLocked(1, 0));
}

// --- Gate: a dive is recorded when it is deeper, and a recipe is learned once ---
void test_operator_records_only_what_is_new() {
    OperatorShelves v;
    const CreatureDef* c = reg().creature("phishlet");
    CHECK(!v.recordDive(c, 0) && !v.recordDive(nullptr, 5) && v.speciesDives.empty());
    CHECK(v.recordDive(c, 5) && !v.recordDive(c, 5) && !v.recordDive(c, 4));
    CHECK(v.deepestDive("phishlet") == 5);
    CHECK(v.recordDive(c, 9) && v.deepestDive("phishlet") == 9 && v.speciesDives.size() == 1);

    RigAccount rig;
    CHECK(!rig.grantRecipe(-1) && !rig.grantRecipe(kMergeRecipeCount));
    CHECK(rig.grantRecipe(0) && rig.recipeOwned(0) && !rig.grantRecipe(0));
}
