// test_achievement_progress.cpp: native gates for what each achievement counts
// (core/app/achievement_progress.h) and the size of the set it counts over
// (core/app/achievement_goals.h). Unlocking and announcing are test_achievements.cpp's.
#include "test_gates.h"

#include "core/app/achievement_goals.h"
#include "core/app/achievement_progress.h"
#include "core/ui/achievement_plate.h"
#include "core/ui/collect_screen.h"

namespace {

const ContentRegistry& reg() {
    static const ContentRegistry r = ContentRegistry::embedded();
    return r;
}

// An operator and a pet with nothing on record, and what any one series counts of them.
struct Counted {
    Operator op;
    Pet pet;
    int peers = 0;
    int of(AchSeries s, const char* key = nullptr, int param = 0) const {
        AchievementDef d{};
        d.series = s;
        d.key = key;
        d.param = param;
        return achievementProgress(d, {op, pet, reg(), peers});
    }
};

}  // namespace

// Each tally reads its own field: every one is given a number no other holds.
void test_achievement_progress_reads_its_own_tally() {
    using S = AchSeries;
    Counted c;
    OperatorTallies& t = c.op.tallies;
    int next = 11;
    const std::pair<S, int*> kTallies[] = {
        {S::BossWins, &t.bossWins},         {S::MergesCooked, &t.mergesCooked},
        {S::StackerWins, &t.stackerWins},   {S::TourneyWins, &t.tourneyWins},
        {S::PvpWins, &t.pvpWins},           {S::FlagsTaken, &t.flagsTaken},
        {S::FlagsDefended, &t.flagsDefended}, {S::FlagsHeld, &t.flagsHeld},
        {S::PetsRaised, &c.op.petsRaised},  {S::BitsHeld, &c.op.bits},
        {S::NetworksSeen, &c.op.networksSeen}, {S::Handshakes, &c.op.cant.handshakesSeen},
        {S::PeersMet, &c.peers},
    };
    for (const auto& [series, field] : kTallies) *field = next++;
    for (const auto& [series, field] : kTallies) CHECK(c.of(series) == *field);
}

// The arcade's rows, over every cabinet or for one.
void test_achievement_progress_counts_the_arcade() {
    using S = AchSeries;
    Counted c;
    CHECK(arcadeGameCount() >= 2);
    const char* second = arcadeGames()[1].id;
    c.op.tallies.arcade[0].plays = 10;
    c.op.tallies.arcade[1].plays = 7;
    c.op.tallies.arcade[0].wins = 4;
    c.op.tallies.arcade[1].wins = 1;
    c.op.tallies.arcade[1].best = 55;
    CHECK(c.of(S::ArcadePlays) == 17 && c.of(S::ArcadeWins) == 5);
    CHECK(c.of(S::ArcadeLosses) == 12);
    CHECK(c.of(S::ArcadeCabinetWins, second) == 1 && c.of(S::ArcadeCabinetBest, second) == 55);
    CHECK(c.of(S::ArcadeCabinetBest, "no_such_cabinet") == 0);
    c.op.tallies.setQuoteTier(1, CryptogramTier::Solved);
    c.op.tallies.setQuoteTier(2, CryptogramTier::Easy);
    CHECK(c.of(S::QuotesSolved) == 1);
}

// The EXPL ladder: areas, sub-areas and Titles are three records, and a malbeast counts
// once it is beaten, not once it is seen.
void test_achievement_progress_counts_the_ladder() {
    using S = AchSeries;
    Counted c;
    c.op.world.sectorCleared[0] = true;
    c.op.world.subCleared[0][0] = c.op.world.subCleared[0][1] = true;
    c.op.world.titlesUnlocked = 0b111;
    CHECK(c.of(S::AreasCleared) == 1 && c.of(S::SubAreasCleared) == 2);
    CHECK(c.of(S::TitlesUnlocked) == 3);
    for (int row = 0; row < 4; ++row) c.op.reveals.malbeastsSeen.add(row);
    for (int row : {0, kWildMalbeastCount - 1}) c.op.reveals.malbeastsDefeated.add(row);
    CHECK(c.of(S::MalbeastsDefeated) == 2);
    c.op.reveals.seenCreatures = {reg().creature("paypup")};
    CHECK(c.of(S::SpeciesSeen) == 1);
}

// What was raised and how deep it went, over every line or for one.
void test_achievement_progress_counts_species() {
    using S = AchSeries;
    Counted c;
    OperatorShelves& shelves = c.op.shelves;
    shelves.raisedCreatures = {reg().creature("paypup"), reg().creature("malbear"),
                               reg().creature("tadpoll")};
    CHECK(c.of(S::SpeciesRaised) == 3);
    CHECK(c.of(S::LineRaised, "ransomware") == 2 && c.of(S::LineRaised, "phishing") == 1);

    // The deepest of a line is not the deepest there is, nor the last one written down.
    shelves.recordDive(reg().creature("malbear"), 90);
    shelves.recordDive(reg().creature("paypup"), 64);
    shelves.recordDive(reg().creature("tadpoll"), 200);
    CHECK(c.of(S::DeepWebDepth) == 200);
    CHECK(c.of(S::DeepWebDepthLine, "ransomware") == 90);
    CHECK(c.of(S::SpeciesAtDepth, nullptr, 64) == 3);    // reaching the depth is enough
    CHECK(c.of(S::SpeciesAtDepth, nullptr, 65) == 2);

    // On the shelf, twins of one species are one of the line.
    c.op.arch.rack.resize(3);
    for (SaveStoredPet& p : c.op.arch.rack) std::strcpy(p.id, "paypup");
    std::strcpy(c.op.arch.rack[2].id, "tadpoll");
    CHECK(c.of(S::RackLineHeld, "ransomware") == 1);
}

// Items and dishes: by kind, by rarity and by name.
void test_achievement_progress_counts_items() {
    using S = AchSeries;
    Counted c;
    const ItemDef* food = nullptr;
    const ItemDef* other = nullptr;
    forEachItem([&](const ItemDef& d) {
        if (d.type == ItemDef::Type::Food && !food) food = &d;
        if (d.type != ItemDef::Type::Food && (!food || d.rarity != food->rarity)) other = &d;
    });
    CHECK(food && other && food->rarity != other->rarity);
    c.op.shelves.collectedItems = {food, other};
    CHECK(c.of(S::FoodsCollected) == 1);
    CHECK(c.of(S::RarityCollected, nullptr, static_cast<int>(food->rarity)) == 1);
    CHECK(c.of(S::ItemCollected, food->id) == 1 && c.of(S::ItemCollected, "nothing") == 0);

    CHECK(c.of(S::PetFoodsEaten) == 0);
    c.pet.foodsEaten.push_back(food);
    CHECK(c.of(S::PetFoodsEaten) == 1);

    // The innate move is one of the moves known, and counts once: the row reads the same
    // number STAT's MOVES page heads itself with.
    const int before = c.of(S::PetMovesKnown);
    c.pet.moves.grant(reg().allMoves().front()->id);
    CHECK(c.of(S::PetMovesKnown) == before + 1);
    const Game g{StartMode::Hatched, "paypup"};
    int known = 0;
    for (const ProseRow& r : buildMoveDexRows(g.content(), g.petRecord().moves,
                                              g.pet()->line, g.pet()->stage))
        if (!isHeading(r.kind) && r.tag[0]) ++known;
    CHECK(g.achValue(*achievementById("REPERTOIRE_10")) == known);
}

// The capped rig rows: a level past its cap and a row with no cap both count for nothing
// extra, so the total is reached only by filling every row.
void test_achievement_progress_counts_the_rig() {
    using S = AchSeries;
    Counted c;
    int capped = -1, uncapped = -1;
    for (int i = 0; i < kRigUpgradeCount; ++i)
        (kRigUpgrades[i].maxLevel == kRigLevelUnlimited ? uncapped : capped) = i;
    CHECK(capped >= 0 && uncapped >= 0);
    c.op.rig.level[capped] = kRigUpgrades[capped].maxLevel + 5;
    c.op.rig.level[uncapped] = 40;
    CHECK(c.of(S::RigCappedLevels) == kRigUpgrades[capped].maxLevel);
    CHECK(c.of(S::RigRowsOwned) == 2);

    for (int i = 0; i < kRigUpgradeCount; ++i)
        c.op.rig.level[i] = i == uncapped ? 0 : kRigUpgrades[i].maxLevel;
    if (c.of(S::RigCappedLevels) != rigCappedLevelTotal())
        std::printf("  rig %d of %d\n", c.of(S::RigCappedLevels), rigCappedLevelTotal());
    CHECK(c.of(S::RigCappedLevels) == rigCappedLevelTotal());
}

// A set's size is exactly what an operator who has all of it counts to.
void test_achievement_totals_are_what_having_everything_counts() {
    using S = AchSeries;
    Counted c;
    forEachItem([&](const ItemDef& d) {
        c.op.shelves.collectedItems.push_back(&d);
        if (d.type == ItemDef::Type::Food) c.pet.foodsEaten.push_back(&d);
    });
    const auto full = [&c](S s, int param = 0) {
        const int total = achievementSeriesTotal(s, nullptr, param);
        return total > 0 && c.of(s, nullptr, param) == total;
    };
    CHECK(full(S::FoodsCollected) && full(S::PetFoodsEaten));
    for (const auto r : {ItemDef::Rarity::Rare, ItemDef::Rarity::Epic})
        CHECK(full(S::RarityCollected, static_cast<int>(r)));
}

// Every prize of one kind is on the plate, whichever slots they sit in.
void test_achievement_plate_adds_its_bits_up() {
    AchievementDef d{};
    d.displayName = "TWICE";
    d.rewards[0] = {AchievementReward::Kind::Bits, 25, nullptr};
    d.rewards[1] = {AchievementReward::Kind::Bits, 40, nullptr};
    CHECK(std::strcmp(achPlateCopy(d, nullptr, 1, reg()).reward, "+65 BITS") == 0);
}
