// test_loot.cpp: native gates for the weighted draws (core/app/loot.h, core/model/
// weighted_pick.h) and for what a find does once it is taken (game_loot.cpp,
// game_caches.cpp). What each area's pool may hold is test_combat.cpp's.
#include "test_gates.h"

#include "core/content/content_tournament.h"
#include "core/content/content_backgrounds.h"

#include <map>

#include "core/app/loot.h"
#include "core/content/items/pools.h"
#include "core/model/move_learning.h"
#include "core/model/weighted_pick.h"

namespace {

const ContentRegistry& reg() {
    static const ContentRegistry r = ContentRegistry::embedded();
    return r;
}
int modsHeld(const Game& g) {
    int n = 0;
    for (const auto& s : g.operatorRecord().modPool.owned()) n += s.count;
    return n;
}
bool logged(const Game& g, const std::string& line) {
    for (int i = 0; i < g.log().size(); ++i)
        if (line == g.log().at(i).text) return true;
    return false;
}
// Fight whatever is up to its verdict, then dismiss it on `seed`'s rolls.
void winOn(Game& g, uint32_t seed) {
    fightOut(g);
    CHECK(g.combat().outcome() == Combat::Outcome::Win);
    g.seedRng(seed);
    g.onButton(press(Button::B));
}
Game strongPet() {
    Game g{StartMode::Hatched, "bruinforce"};
    g.addCombatXp(600000);
    setAutoProgress(g, false);
    return g;
}

}  // namespace

// Rows come up as often as they weigh, and one that weighs nothing never does.
void test_weighted_pick_follows_the_weights() {
    const int weights[] = {1, 0, 1, 2};
    int hits[4] = {};
    uint32_t rng = 7;
    for (int i = 0; i < 4000; ++i) ++hits[weightedPick(rng, 4, [&](int r) { return weights[r]; })];
    CHECK(hits[1] == 0);
    CHECK(hits[0] > 850 && hits[0] < 1150 && hits[2] > 850 && hits[2] < 1150);

    const uint32_t before = rng;
    CHECK(weightedPick(rng, 4, [](int) { return 0; }) == -1);
    CHECK(weightedPick(rng, 0, [](int) { return 1; }) == -1);
    CHECK(rng == before);                             // nothing to draw spends no roll
}

// A pool's own number beats the item's, a row naming nothing is never drawn, and a chip
// leaves the pool once it is in, where any other item stays.
void test_loot_draw_reads_the_pool_then_the_item() {
    OperatorShelves shelves;
    uint32_t rng = 7;
    const LootEntry pool[] = {{"spam", 1}, {"boolean_cubes", 99}, {"no_such_item"}};
    CHECK(itemDropWeight(*reg().item("spam")) > 1);
    int spam = 0;
    for (int i = 0; i < 1000; ++i) {
        const ItemDef* d = drawLoot(pool, 3, shelves, reg(), rng);
        CHECK(d != nullptr);
        spam += d == reg().item("spam");
    }
    CHECK(spam > 0 && spam < 40);

    const LootEntry chip[] = {{"sunset_rom", 5}}, food[] = {{"spam", 5}};
    CHECK(drawLoot(chip, 1, shelves, reg(), rng) == reg().item("sunset_rom"));
    CHECK(shelves.collect(*reg().item("sunset_rom")) && shelves.collect(*reg().item("spam")));
    CHECK(!shelves.collect(*reg().item("spam")));
    CHECK(drawLoot(chip, 1, shelves, reg(), rng) == nullptr);
    CHECK(drawLoot(food, 1, shelves, reg(), rng) == reg().item("spam"));
}

// Over every mod there is, one of a rarer kind comes up less often than one of a commoner.
void test_mod_draw_makes_the_rarer_scarcer() {
    std::map<std::string, int> hits;
    uint32_t rng = 7;
    constexpr int kDraws = 40000;
    for (int i = 0; i < kDraws; ++i) ++hits[drawAnyMod(reg(), rng)];
    double each[4] = {};
    int kinds[4] = {};
    for (const ModDef* m : reg().allMods()) {
        if (arenaOnlyMod(m->id)) continue;   // the dock's own, which no draw but its own has
        CHECK(hits[m->id] > 0);
        each[static_cast<int>(m->rarity)] += hits[m->id];
        ++kinds[static_cast<int>(m->rarity)];
    }
    for (int r = 0; r < 4; ++r) each[r] = kinds[r] ? each[r] / kinds[r] : 0;
    for (int r = 1; r < 4; ++r) CHECK(each[r] < each[r - 1]);

    // A sector that names nothing has no pool, rather than the first area's.
    for (const int nowhere : {-1, 9999}) CHECK(drawAreaMod(nowhere, reg(), rng) == nullptr);
}

// A find is in the bag, on the shelf and in the log together.
void test_a_find_is_taken_whole() {
    Game g{StartMode::Hatched};
    g.liveOperator().bits = 1000000;
    g.buyRigUpgrade(kRigRowDataMining);
    const ItemDef& cache = *reg().item("sealed_cache_common");
    g.inventory().add(cache.id, 1);
    const int bits = g.operatorRecord().bits;
    openCache(g, cache.id);
    const CacheReveal& r = *g.vaultScreen().reveal();
    CHECK(g.operatorRecord().bits == bits + r.bits);
    CHECK(r.bits == g.rig().applyCacheBitsBonus(cache.cache.bits) && r.bits > cache.cache.bits);
    CHECK(r.cache == &cache && r.itemCount == 1);
    CHECK(g.inventory().count(r.items[0]->id) > 0);
    CHECK(g.operatorRecord().shelves.itemCollected(r.items[0]->id));
    CHECK(logged(g, std::string("GOT ") + r.items[0]->displayName));
    CHECK(logged(g, std::string("OPENED ") + cache.displayName));
}

// A stack's reveal has one row for each thing it gave, and a cache's own odds hold over it:
// the one that may be empty sometimes is, and a rich one sometimes hides a mod.
void test_a_stack_of_caches_keeps_its_odds() {
    constexpr int kStack = 60;
    const auto opened = [](Game& g, const char* id) {
        g.inventory().add(id, kStack);
        bulkOpenCaches(g, id);
        const BulkReveal& r = *g.vaultScreen().bulkReveal();
        int items = 0;
        for (size_t i = 0; i < r.tally.size(); ++i) {
            items += r.tally[i].count;
            for (size_t j = 0; j < i; ++j) CHECK(r.tally[i].def != r.tally[j].def);
        }
        return items;
    };
    const CacheDef& chancy = reg().item("sealed_cache")->cache;
    CHECK(chancy.drawChancePct < 100);
    Game g{StartMode::Hatched};
    const int items = opened(g, "sealed_cache");
    CHECK(items > 0 && items < kStack * chancy.draws * 2 * chancy.drawChancePct / 100);
    CHECK(logged(g, "BULK OPENED " + std::to_string(kStack) + " " +
                        rarityName(reg().item("sealed_cache")->rarity)));

    int rich = 0;
    for (const ItemDef* d : reg().allItems()) {
        const CacheDef& c = d->cache;
        if (d->use != ItemDef::Use::OpenContainer) continue;
        CHECK(c.draws >= 1 && c.draws <= kMaxCacheDraws);
        Game h{StartMode::Hatched};
        const int before = modsHeld(h);
        opened(h, d->id);
        const int mods = modsHeld(h) - before;
        CHECK((mods > 0) == (c.modChancePct > 0));
        CHECK(mods <= kStack * 2 * c.modChancePct / 100);
        rich += mods > 0;
    }
    CHECK(rich > 0);
}

// A granted mod is logged and owed a save; one there is no room for is logged and not kept.
void test_a_granted_mod_says_whether_it_fit() {
    MemSaveStore store;
    Game g{StartMode::Hatched, "paypup", &store};
    const ModDef& m = *reg().mod("heat_sink");
    CHECK(g.saveNow() && !g.saveSchedule().dirty());
    g.grantMod(nullptr);
    g.grantMod("no_such_mod");
    CHECK(!g.saveSchedule().dirty());
    while (g.operatorRecord().modPool.countOf(m.id) < g.rig().modStorageCap()) g.grantMod(m.id);
    CHECK(g.saveSchedule().dirty());
    CHECK(logged(g, "MOD " + std::string(m.displayName) + " L" +
                        std::to_string(modEquipLevel(m))));
    CHECK(!logged(g, std::string("NO ROOM ") + m.displayName));
    g.grantMod(m.id);
    CHECK(g.operatorRecord().modPool.countOf(m.id) == g.rig().modStorageCap());
    CHECK(logged(g, std::string("NO ROOM ") + m.displayName));
}

// A walk's finds say what they were: Bits with or without an item, or a key by name.
void test_a_walks_finds_say_what_they_were() {
    int bare = 0, withItem = 0;
    std::map<std::string, int> keys;
    for (uint32_t seed = 1; seed < 400; ++seed) {
        Game g{StartMode::Hatched};
        g.startExplore(0, 0);
        g.seedRng(seed * 2654435761u);
        pingExplore(g);
        const std::string said = g.exploreWalk().flavor;
        const std::string bits = "+" + std::to_string(kLootBitsReward) + " BITS";
        if (said == bits) {
            ++bare;
            CHECK(logged(g, "+BITS FROM CACHE"));
        } else if (said == bits + " + ITEM") {
            ++withItem;
            CHECK(std::strncmp(g.log().at(0).text, "GOT ", 4) == 0);
        }
        int caches = 0;
        for (const ItemDef* d : reg().allItems())
            if (d->use == ItemDef::Use::OpenContainer) caches += g.inventory().count(d->id);
        CHECK(g.awayTally().caches == caches);
        for (const ItemDef* d : reg().allItems())
            if (d->walkWarp != ItemDef::WalkWarp::None && g.inventory().count(d->id) > 0) {
                ++keys[d->id];
                CHECK(said == std::string(d->displayName) + " - SHORTCUT (A+C)");
                CHECK(logged(g, std::string("GOT ") + d->displayName));
            }
    }
    CHECK(withItem > 0 && bare > withItem && keys.size() > 1);
}

// A boss pays a mod for its FIRST clear alone: a sub-area's sometimes, an area's always. The
// arena pays one with every bracket.
void test_a_boss_pays_its_mod_once() {
    constexpr int kTries = 30;
    int paid = 0;
    for (uint32_t i = 1; i <= kTries; ++i) {
        Game g = strongPet();
        const int before = modsHeld(g);
        g.startSubAreaBoss(0, 0);
        winOn(g, i * 2654435761u);
        CHECK(g.operatorRecord().world.subAreaCleared(0, 0));
        paid += modsHeld(g) > before;
    }
    CHECK(paid > 0 && paid < kTries * 2 * kModSubBossDropPct / 100);

    Game g = strongPet();
    markEveryStoryRead(g);
    for (bool& s : g.liveOperator().world.subCleared[0]) s = true;
    for (int i = 1; i <= kTries; ++i) {                  // farmed ground
        const int before = modsHeld(g);
        g.startSubAreaBoss(0, 0);
        winOn(g, i * 2654435761u);
        CHECK(modsHeld(g) == before);
    }
    for (const int wantMods : {1, 0}) {
        const int before = modsHeld(g);
        enterStoryLadder(g);
        for (int i = 0; i < kAreaCount && explRowArea(g.explScreen().row()) != 0; ++i) tapA(g);
        tapB(g);                                         // into area 0
        for (int i = 0; i < kSubAreasPerArea && explRowSub(g.explScreen().row()) >= 0; ++i)
            tapA(g);
        tapB(g);                                         // its AREA BOSS
        CHECK(g.gauntlet() && g.nav() == Game::Nav::Combat);
        for (int i = 0; i < kSubAreasPerArea && g.nav() == Game::Nav::Combat; ++i) winOn(g, 5);
        CHECK(g.operatorRecord().world.areaCleared(0));
        CHECK(modsHeld(g) == before + wantMods);
        CHECK(g.nav() == Game::Nav::Idle);
    }

    enterSubmenuId(g, SubmenuId::Expl);
    explPickCategory(g, ExplCat::Arena);
    tapB(g);
    const int before = modsHeld(g);
    g.crownTourneyChampion();
    CHECK(modsHeld(g) == before + 1);
}

// The endless zones drop a mod and their own gear now and then. No other wild win does.
void test_only_an_endless_zone_drops_mods_in_the_wild() {
    constexpr int kWins = 200;
    for (const bool dive : {true, false}) {
        Game g = strongPet();
        for (bool& s : g.liveOperator().world.sectorCleared) s = true;
        if (dive) g.startEndlessZone(kDeepWebZone);
        else g.startExplore(0, 0);
        const auto gearHeld = [&] {
            int n = 0;
            for (int i = 0; i < kDeepWebDive.gearLootCount; ++i)
                n += g.inventory().count(kDeepWebDive.gearLoot[i].id);
            return n;
        };
        const int gearBefore = gearHeld();
        int mods = 0;
        for (int i = 1; i <= kWins; ++i) {
            g.liveOperator().modPool = {};               // always room for one more
            CombatEnemy weak = wildMalbeast(1, 0);
            weak.maxHealth = 1;
            g.startFightVs(weak, Combat::Stakes::Live);
            winOn(g, i * 2654435761u);
            mods += modsHeld(g);
        }
        CHECK(dive ? mods > 0 && mods < kWins * 3 * kModDeepWebDropPct / 100 : mods == 0);
        CHECK(dive == (gearHeld() > gearBefore));
    }
}

// The bag's own changes: a use and a spoiled dish are both told and saved, and an item that
// arrived some other way is on the shelf by the next sweep.
void test_the_bags_changes_are_told_and_saved() {
    MemSaveStore store;
    Game g{StartMode::Hatched, "paypup", &store};
    g.tick(kHeartbeatMs);
    CHECK(g.saveNow());
    g.inventory().add("sunset_rom", 1);
    g.tick(kHeartbeatMs + kAchSweepIntervalMs);
    CHECK(g.operatorRecord().shelves.itemCollected("sunset_rom") && g.saveSchedule().dirty());

    useItem(g, "backup_drive");
    CHECK(logged(g, std::string("USED ") + reg().item("backup_drive")->displayName));

    g.inventory().add("fresh_macrol", 200);
    int fresh = 200, turns = 0;
    for (int i = 0; i < 200; ++i) {
        g.inventory().add("dyno_nuggets", 1);
        useItem(g, "dyno_nuggets");
        const int now = g.inventory().count("fresh_macrol");
        if (now < fresh) CHECK(std::strstr(g.log().at(0).text, " SPOILED"));
        turns += now < fresh;
        fresh = now;
    }
    CHECK(turns > 0 && turns < 200 * 3 * reg().item("fresh_macrol")->spoil.pct / 100);
}

// A boss meets the pet near its level. Beaten, it pays Bits and XP and counts; a lost gauntlet
// fragments the pet and is written down, and pays nothing.
void test_a_boss_pays_and_a_lost_gauntlet_costs() {
    Game g{StartMode::Hatched, "bruinforce"};
    g.addCombatXp(100000);
    setAutoProgress(g, false);
    const int bits = g.operatorRecord().bits, wins = g.operatorRecord().tallies.bossWins;
    const int level = g.petRecord().level, xp = g.petRecord().xp;
    g.startSubAreaBoss(0, 0);
    Game young{StartMode::Hatched, "bruinforce"};
    young.startSubAreaBoss(0, 0);
    CHECK(g.combat().enemy().level > young.combat().enemy().level);   // it bands to the pet
    winOn(g, 5);
    CHECK(g.operatorRecord().bits > bits);
    CHECK(g.petRecord().level > level || g.petRecord().xp > xp);
    CHECK(g.operatorRecord().tallies.bossWins == wins + 1);
    CHECK(logged(g, "SUB-AREA CLEARED"));

    Game lost{StartMode::Hatched, "paypup"};
    const int had = lost.operatorRecord().bits, frag = lost.model().fragmentation();
    lost.livePet().moves = MoveLoadout{};                // nothing to win with
    lost.startSubAreaBoss(kAreaCount - 1, 0);
    fightOut(lost);
    CHECK(lost.combat().lostOrDrawn());
    lost.onButton(press(Button::B));
    CHECK(lost.model().fragmentation() > frag && lost.operatorRecord().bits == had);
    CHECK(logged(lost, "GAUNTLET FAILED") && !lost.gauntlet());
}

// An area's gauntlet opens on its own sound, and taking it is told: the area, and the place it
// wins as a background.
void test_an_area_cleared_is_told() {
    RecordingSound out;
    Game g = strongPet();
    g.setSoundOut(&out);
    g.setSoundMode(SoundMode::All);
    markEveryStoryRead(g);
    CHECK(!g.backgroundOwned(area(0).scene));
    g.startAreaBoss(0);
    CHECK(out.count(Sound::BossStart) == 1);
    for (int round = 0; round < 8 && g.nav() == Game::Nav::Combat; ++round) winOn(g, 5);
    CHECK(g.operatorRecord().world.sectorCleared[0]);
    CHECK(logged(g, "AREA CLEARED"));
    CHECK(logged(g, std::string("BG: ") + backgroundFor(area(0).scene)->name));
}

// What one wild fight leaves behind: the level it earned is on the readout, and a Backup Drive
// that fired is spent.
void test_a_wild_fight_settles_the_whole_pet() {
    Game g = strongPet();
    g.livePet().xp = g.petRecord().xpToNextLevel() - 1;
    const int level = g.petRecord().level;
    walkToEncounter(g);
    winOn(g, 5);
    int gained = 0;
    for (const int n : g.fight().result.statGain) gained += n;
    CHECK(gained == 1 && g.petRecord().level == level + 1);
    CHECK(g.fight().result.levelAfter == level + 1);

    using Use = Combatant::BackupUse;
    bool fired = false;
    for (uint32_t seed = 1; seed < 60 && !fired; ++seed) {
        Game weak{StartMode::Hatched, "paypup"};
        weak.seedRng(seed * 2654435761u);
        weak.livePet().moves = MoveLoadout{};
        weak.livePet().armed.backupShield =
            Deadline::in(weak.lifetimeUptimeMs(), 24u * 60u * 60u * 1000u);
        walkToEncounter(weak);
        fightOut(weak);
        fired = weak.combat().player().backupUse != Use::None;
        CHECK(weak.backupShieldArmed());
        weak.onButton(press(Button::B));
        CHECK(weak.backupShieldArmed() == !fired);
    }
    CHECK(fired);
}

// A kit teaches what the pet lacks, each move once. One with nothing new hands over the rest of
// the pet's own line, and an egg is told of nothing left to learn.
void test_what_a_pet_can_still_learn() {
    const ContentRegistry content = ContentRegistry::embedded();
    Pet pet;
    pet.creature = content.creature("paypup");
    const MoveDef *mine = nullptr, *theirs = nullptr, *anyones = nullptr;
    int line = 0;
    for (const MoveDef* m : content.allMoves()) {
        if (!m->line) anyones = m;
        else if (std::strcmp(m->line, pet.creature->line) == 0) { mine = m; ++line; }
        else theirs = m;
    }
    CHECK(mine && theirs && anyones && line > 1);
    if (!mine || !theirs || !anyones) return;
    CHECK(canLearn(pet, *mine) && canLearn(pet, *anyones) && !canLearn(pet, *theirs));

    const std::vector<const MoveDef*> kit = {anyones, nullptr, theirs, anyones};
    CHECK(movesTaughtBy(kit, pet, content) == std::vector<const MoveDef*>{anyones});
    pet.moves.grant(anyones->id);
    pet.moves.grant(mine->id);
    const std::vector<const MoveDef*> rest = movesTaughtBy(kit, pet, content);
    CHECK(static_cast<int>(rest.size()) == line - 1);
    for (const MoveDef* m : rest) CHECK(m != mine && m != theirs && m->line);

    const std::vector<const char*> pool = {anyones->id, mine->id, theirs->id, rest[0]->id};
    CHECK(movesLeftToLearn(pool, pet, content) == 1);
    CHECK(movesLeftToLearn(pool, Pet{}, content) == 0);
}
