// test_arcade.cpp (native gates for the GAMES arcade): the till, the difficulty dial,
// and the promise that a cabinet run never touches what the game's own context owns.
#include "test_gates.h"

#include <map>
#include <set>

#include "core/content/items/pools.h"
#include "core/model/lcg.h"
#include "core/ui/arcade_screen.h"

namespace {

// Roster positions the gates below drive. Read from the table rather than typed, so a
// reordered roster moves the tests with it instead of quietly testing the wrong game.
int arcadeRowOf(const char* id) { return arcadeGameIndexById(id); }

// A STACKER run played badly: every drop let go where it is, and the board left once none remain.
void playOutTheDrops(Game& g) {
    while (g.stacker().running() && g.stacker().dropsLeft() > 0) {
        g.onButton(press(Button::B));
        g.stepStacker();
    }
    if (g.stacker().running()) tapC(g);           // nothing left to do but watch
    else tapB(g);
}

}  // namespace

// The flat half of the payout is for a run that was PLAYED, not for winning it: ten drops let fall
// wherever they were bank it, however little they held.
void test_arcade_pays_the_attempt() {
    Game g{StartMode::Hatched};
    g.model().setHappiness(40);
    const int bits = g.operatorRecord().bits;
    const int bond = g.petRecord().upgrades.bondBp[static_cast<int>(BondSource::Games)];
    const int row = arcadeRowOf("stacker");
    CHECK(row >= 0);
    CHECK(arcadeTally(g, row).plays == 0);

    enterArcadeCabinet(g, row, ArcadeDifficulty::Medium);
    g.onButton(press(Button::B));                 // START
    CHECK(g.nav() == Game::Nav::Stacker);
    CHECK(g.inArcadeRun());
    playOutTheDrops(g);

    CHECK(g.nav() == Game::Nav::ArcadeResult);
    CHECK(!g.inArcadeRun());
    const int paid = g.arcadeScreen().result().bits;
    CHECK(paid >= kArcadePlayBits);
    CHECK(g.operatorRecord().bits == bits + paid);
    CHECK(g.model().happiness() == 50);
    CHECK(g.petRecord().upgrades.bondBp[static_cast<int>(BondSource::Games)] ==
          bond + kBondGameBp);
    CHECK(arcadeTally(g, row).plays == 1);
    CHECK(arcadeTally(g, row).wins == 0);

    // The payout screen is informational: any press returns to the cabinet list, and
    // the run cannot be banked twice by pressing again.
    g.onButton(press(Button::B));
    CHECK(g.nav() == Game::Nav::Submenu);
    CHECK(g.operatorRecord().bits == bits + paid);
}

// Quitting is not playing: back to the cabinet with nothing paid, raised or counted, whether or
// not a block was dropped first.
void test_arcade_quitting_pays_nothing() {
    for (const int drops : {0, 3}) {
        Game g{StartMode::Hatched};
        g.model().setHappiness(40);
        const int bits = g.operatorRecord().bits;
        const auto bond = [&] {
            return g.petRecord().upgrades.bondBp[static_cast<int>(BondSource::Games)];
        };
        const int bondBefore = bond();
        const int row = arcadeRowOf("stacker");
        enterArcadeCabinet(g, row, ArcadeDifficulty::Medium);
        tapB(g);                                  // START
        for (int i = 0; i < drops; ++i) tapB(g);
        CHECK(g.stacker().running() && g.stacker().dropsLeft() > 0);
        CHECK(hints(g, "B DROP    C QUIT", Pal::INK));
        tapC(g);

        CHECK(g.nav() == Game::Nav::Detail && !g.inArcadeRun());
        CHECK(g.operatorRecord().bits == bits);
        CHECK(g.model().happiness() == 40);
        CHECK(bond() == bondBefore);
        CHECK(arcadeTally(g, row).plays == 0);
        tapB(g);                                  // and START opens a fresh board
        CHECK(g.inArcadeRun() && g.stacker().dropsLeft() == kStackerDrops);
    }
}

// A cleared board takes the whole bonus, and a won run counts on the cabinet's record.
void test_arcade_perfect_board_pays_the_bonus() {
    Game g{StartMode::Hatched};
    const int bits = g.operatorRecord().bits;
    const int row = arcadeRowOf("stacker");
    enterArcadeCabinet(g, row, ArcadeDifficulty::Medium);
    g.onButton(press(Button::B));                 // START
    // A held line is the maximum score the cabinet advertises.
    CHECK(playStackerBoard(g, [&](int k) { return stackerHoldLine(g.stacker(), k); }));
    CHECK(g.stacker().won());
    CHECK(g.stacker().score() == kStackerMaxScore);
    g.onButton(press(Button::B));                 // park -> finish

    CHECK(g.nav() == Game::Nav::ArcadeResult);
    CHECK(g.operatorRecord().bits == bits + kArcadePlayBits + kArcadeScoreBitsMedium);
    CHECK(arcadeTally(g, row).wins == 1);
}

// The contract that makes the arcade safe to reuse a real minigame: a cabinet run is
// off the pet entirely. No Fragmentation cleaned, no process cleaned, no played-by-hand
// tally, and none of its achievements: a played board in MAINT does all four.
void test_arcade_stacker_leaves_the_disk_alone() {
    Game g{StartMode::Hatched};
    g.model().setFragmentation(60);
    g.model().setGhost(true);
    const int wins = g.operatorRecord().tallies.stackerWins;

    enterArcadeCabinet(g, arcadeRowOf("stacker"), ArcadeDifficulty::Medium);
    const int bitsAtStart = g.operatorRecord().bits;
    g.onButton(press(Button::B));                 // START: costs nothing
    CHECK(g.operatorRecord().bits == bitsAtStart);
    CHECK(playStackerBoard(g, [&](int k) { return stackerHoldLine(g.stacker(), k); }));
    g.onButton(press(Button::B));

    CHECK(g.model().fragmentation() == 60);       // the disk is untouched
    CHECK(g.model().hasGhost());                  // ...and so is the process table
    CHECK(g.operatorRecord().tallies.stackerWins == wins);  // the by-hand ladder isn't this one
    CHECK(!earned(g, ach::kPerfectDefrag));
}

// The dial actually moves the paced games: the same elapsed time yields strictly more
// steps on HARD than on MEDIUM, and strictly fewer on EASY. Counted off the run's own
// position, since a step is the only thing that moves it.
void test_arcade_difficulty_paces_the_run() {
    auto stepsInOneSecond = [](ArcadeDifficulty d) {
        Game g{StartMode::Hatched};
        enterArcadeCabinet(g, arcadeRowOf("stacker"), d);
        g.onButton(press(Button::B));
        int steps = 0, last = g.stacker().left();
        for (uint32_t ms = 1; ms <= 1000; ++ms) {
            g.tick(ms);
            if (g.stacker().left() != last) { ++steps; last = g.stacker().left(); }
        }
        return steps;
    };
    const int easy = stepsInOneSecond(ArcadeDifficulty::Easy);
    const int medium = stepsInOneSecond(ArcadeDifficulty::Medium);
    const int hard = stepsInOneSecond(ArcadeDifficulty::Hard);
    CHECK(easy > 0);
    CHECK(easy < medium);
    CHECK(medium < hard);
}

// The Clutch has no clock to speed up, so its dial is how many times the raft halves. A run ends as
// soon as the egg falls out of the span, so the dial is a ceiling, asserted on the perfect path.
void test_arcade_clutch_rounds_follow_the_dial() {
    auto roundsToResolvePerfect = [](ArcadeDifficulty d) {
        Game g{StartMode::Hatched};
        enterArcadeCabinet(g, arcadeRowOf("clutch"), d);
        g.onButton(press(Button::B));             // START
        CHECK(g.nav() == Game::Nav::ModalEggPick);
        // Mirror game_eggpick.cpp's splitsColumns: columns halve first, alternating
        // with rows.
        const int col = g.eggPick()->target % kEggPickCols;
        const int row = g.eggPick()->target / kEggPickCols;
        int c0 = 0, cw = kEggPickCols, r0 = 0, rh = kEggPickRows;
        int commits = 0;
        while (!g.eggPick()->resolved && commits < 16) {
            const bool byColumn = commits % 2 == 0;
            bool second;
            if (byColumn) { cw /= 2; second = col >= c0 + cw; if (second) c0 += cw; }
            else          { rh /= 2; second = row >= r0 + rh; if (second) r0 += rh; }
            g.onButton(press(second ? Button::C : Button::A));
            g.onButton(press(Button::B));
            ++commits;
        }
        CHECK(g.eggPick()->won);   // the egg was kept in span every round, never lost early
        return commits;
    };
    CHECK(roundsToResolvePerfect(ArcadeDifficulty::Easy) == kArcadeClutchRoundsEasy);
    CHECK(roundsToResolvePerfect(ArcadeDifficulty::Medium) == kArcadeClutchRoundsMedium);
    CHECK(roundsToResolvePerfect(ArcadeDifficulty::Hard) == kArcadeClutchRoundsHard);
}

// An Isolation cabinet run has no egg behind it: it must not shave the incubation clock
// (there is none) and must not fire the hatch's own achievement, however clean it is.
// Driven to a crash, which is the run every player will actually see.
void test_arcade_isolation_is_off_the_clock() {
    Game g{StartMode::Hatched};
    const int bits = g.operatorRecord().bits;
    const int row = arcadeRowOf("isolation");
    enterArcadeCabinet(g, row, ArcadeDifficulty::Medium);
    g.onButton(press(Button::B));                 // START
    CHECK(g.nav() == Game::Nav::Isolation);
    // ENDLESS off a cabinet: no byte count finishes it, so the run is only ever ended by
    // the player. kArcadeIsolationWinBytes is the till's win line, not the board's.
    CHECK(g.isolation().endless() && g.isolation().goal() == 0);
    // With no finish to count down to, the board names the line it is paid at instead.
    CHECK(says(g, fmt("0 BYTES   GOAL %d", kArcadeIsolationWinBytes).c_str(), Pal::INK));
    CHECK(!g.petRecord().inEggPhase());                       // a raised pet, playing for fun

    // Steer nothing: the worm starts heading right and walks into the far wall, which
    // is the fastest honest end (turning every step just cycles it forever. See
    // test_isolation_cycle_run_finishes_clean).
    for (int i = 0; i < 400 && g.isolation().running(); ++i)
        g.tick(static_cast<uint32_t>((i + 1) * 400));
    CHECK(!g.isolation().running());
    const int dots = g.isolation().dots();
    CHECK(says(g, fmt("%d BYTES   GOAL %d", dots, kArcadeIsolationWinBytes).c_str(),
               dots > 0 ? Pal::ACCENT : Pal::INK_DIM));   // lit only if it scored
    g.onButton(press(Button::B));                 // park -> finish

    CHECK(g.nav() == Game::Nav::ArcadeResult);
    CHECK(g.operatorRecord().bits >= bits + kArcadePlayBits);
    CHECK(arcadeTally(g, row).plays == 1);
    CHECK(!earned(g, ach::kWormWhisperer));
}

// The three ladders read off the same two tallies, so the gate that matters is that
// they read them DIFFERENTLY: a losing run must move plays and losses but not wins.
void test_arcade_ladders_split_plays_wins_losses() {
    Game g{StartMode::Hatched};
    const int row = arcadeRowOf("stacker");
    CHECK(!earned(g, "ARCADE_FIRST"));

    // Dropped anywhere: a play and a loss, and not a win.
    enterArcadeCabinet(g, row, ArcadeDifficulty::Medium);
    g.onButton(press(Button::B));
    playOutTheDrops(g);
    g.onButton(press(Button::B));                 // dismiss the payout
    g.tick(kAchSweepIntervalMs + 1);
    CHECK(earned(g, "ARCADE_FIRST"));      // the plays ladder moved
    CHECK(!earned(g, "TOWER_OF_FRAGGLE")); // the cabinet's win row did not

    // A cleared board on the same cabinet is the win that row is waiting for.
    enterArcadeCabinet(g, row, ArcadeDifficulty::Medium);
    g.onButton(press(Button::B));
    CHECK(playStackerBoard(g, [&](int k) { return stackerHoldLine(g.stacker(), k); }));
    g.onButton(press(Button::B));
    g.tick(2 * kAchSweepIntervalMs + 2);
    CHECK(earned(g, "TOWER_OF_FRAGGLE"));
}

// The board's own joke, and the one arcade row that is a SHAPE rather than a tally:
// a breach over a single course. Fires wherever the board is played, so it
// is asserted through a MAINT run: the context the arcade borrowed it from.
void test_stack_overflow_fires_on_the_second_row() {
    Game g{StartMode::Hatched};
    g.model().setFragmentation(60);
    startPlayedMaint(g, MaintKind::Av, ArcadeGameKind::Stacker);
    // One course, then the intruders left to drop onto it.
    CHECK(playStackerBoard(g, [](int k) { return k == 0 ? 0 : -1; }));
    CHECK(g.stacker().breached() && g.stacker().row() == 1);
    g.onButton(press(Button::B));
    CHECK(earned(g, ach::kStackOverflow));

    // A board built higher does not earn it: the course is the first one, exactly.
    Game n{StartMode::Hatched};
    n.model().setFragmentation(60);
    startPlayedMaint(n, MaintKind::Av, ArcadeGameKind::Stacker);
    CHECK(playStackerBoard(n, [](int k) { return k < 2 ? 0 : -1; }));
    CHECK(n.stacker().breached() && n.stacker().row() == 2);
    n.onButton(press(Button::B));
    CHECK(!earned(n, ach::kStackOverflow));
}

// The per-cabinet tallies survive a reboot, keyed by the cabinet's id and not by its row.
void test_arcade_tallies_persist() {
    MemSaveStore store;
    const int row = arcadeGameIndexById("stacker");
    {
        Game g(StartMode::Hatched, "malbear", &store);
        enterArcadeCabinet(g, row, ArcadeDifficulty::Medium);
        g.onButton(press(Button::B));
        CHECK(playStackerBoard(g, [&](int k) { return stackerHoldLine(g.stacker(), k); }));
        g.onButton(press(Button::B));             // finish -> banked
        CHECK(arcadeTally(g, row).plays == 1 && arcadeTally(g, row).wins == 1);
        g.tick(kSaveAutosaveMs + kHeartbeatMs);   // autosave
    }
    {
        Game g(StartMode::Hatched, "malbear", &store);
        CHECK(arcadeTally(g, row).plays == 1);
        CHECK(arcadeTally(g, row).wins == 1);
        // A cabinet nobody played writes no row at all, and reads back as untouched.
        CHECK(arcadeTally(g, arcadeGameIndexById("clutch")).plays == 0);
    }
}

// A cabinet run is live only from START to the till, which drops it and hands the payout
// screen what it settled into. settled() is the till's arithmetic: a scored cabinet pays
// its share of the ceiling (clamped), a win-or-lose one all or nothing, and only a scored
// run can set a best.
void test_arcade_run_settles_at_the_till_and_is_dropped() {
    const ArcadeRun run = ArcadeRun::started(2, ArcadeDifficulty::Hard);
    CHECK(run.cabinet == 2 && run.difficulty == ArcadeDifficulty::Hard);
    const ArcadeResult half = run.settled(false, 5, 10, 7);
    CHECK(half.cabinet == 2 && half.bits == kArcadePlayBits + kArcadeScoreBitsHard / 2);
    CHECK(!half.newBest);                          // 5 does not beat 7
    CHECK(run.settled(true, 30, 10, 0).bits == kArcadePlayBits + kArcadeScoreBitsHard);
    CHECK(run.settled(true, 0, 0, 0).bits == kArcadePlayBits + kArcadeScoreBitsHard);
    CHECK(run.settled(false, 0, 0, 0).bits == kArcadePlayBits);
    CHECK(run.settled(true, 9, 10, 8).newBest && !run.settled(true, 9, 0, 0).newBest);

    Game g{StartMode::Hatched, "malbear"};
    const int row = arcadeGameIndexById("stacker");
    CHECK(!g.inArcadeRun());
    enterArcadeCabinet(g, row, ArcadeDifficulty::Medium);
    g.onButton(press(Button::B));
    CHECK(g.inArcadeRun());
    CHECK(playStackerBoard(g, [&](int k) { return stackerHoldLine(g.stacker(), k); }));
    g.onButton(press(Button::B));                 // finish -> the till
    CHECK(g.nav() == Game::Nav::ArcadeResult && !g.inArcadeRun());
}

// The skill half climbs with the dial, so no setting is the best at every skill, and the flat half
// does not.
void test_arcade_a_harder_dial_pays_more_for_playing_well() {
    int last = 0;
    for (const auto d : {ArcadeDifficulty::Easy, ArcadeDifficulty::Medium, ArcadeDifficulty::Hard}) {
        const ArcadeRun run = ArcadeRun::started(0, d);
        CHECK(run.settled(false, 0, 10, 0).bits == kArcadePlayBits);
        CHECK(run.settled(true, 10, 10, 0).bits == kArcadePlayBits + arcadeSkillBits(d));
        CHECK(arcadeSkillBits(d) > last);
        last = arcadeSkillBits(d);

        Game g{StartMode::Hatched, "paypup"};
        g.liveOperator().tallies.hotCabinet = arcadeRowOf("chroma");
        enterArcadeCabinet(g, arcadeRowOf("stacker"), d);
        CHECK(shows(g, fmt("UP TO %d MORE ON SCORE", last).c_str()));
        CHECK(!shows(g, "HOT: WIN COMMON CACHE"));
    }
}

// A win on the HOT cabinet pays the dial's cache once and moves the mark. A loss there, or a win
// anywhere else, leaves both alone.
void test_arcade_the_hot_cabinet_pays_a_cache_and_moves_on() {
    const int stacker = arcadeRowOf("stacker");
    const struct { ArcadeDifficulty dial; const char* id; const char* offer; const char* paid; }
        kDials[] = {
            {ArcadeDifficulty::Easy, "sealed_cache_common", "HOT: WIN Common Cache",
             "+1 Common Cache"},
            {ArcadeDifficulty::Medium, "sealed_cache_uncommon", "HOT: WIN Uncommon Cache",
             "+1 Uncommon Cache"},
            {ArcadeDifficulty::Hard, "sealed_cache_rare", "HOT: WIN Rare Cache",
             "+1 Rare Cache"},
        };
    for (const auto& c : kDials) {
        Game g{StartMode::Hatched, "paypup"};
        CHECK(g.operatorRecord().tallies.hotCabinet == stacker);   // a new operator's first
        const auto win = [&] {
            g.startArcadeRun(stacker, c.dial);
            CHECK(playStackerBoard(g, [&](int k) { return stackerHoldLine(g.stacker(), k); }));
            tapB(g);
            CHECK(g.arcadeScreen().result().won);
        };
        enterArcadeCabinet(g, stacker, c.dial);
        CHECK(shows(g, c.offer));
        g.startArcadeRun(stacker, c.dial);
        playOutTheDrops(g);
        CHECK(g.inventory().count(c.id) == 0);
        CHECK(g.operatorRecord().tallies.hotCabinet == stacker);
        CHECK(!g.arcadeScreen().result().cacheId);

        win();
        CHECK(g.inventory().count(c.id) == 1);
        const int next = g.operatorRecord().tallies.hotCabinet;
        CHECK(next != stacker && g.operatorRecord().tallies.cabinetOffered(next));
        CHECK(shows(g, c.paid));
        CHECK(shows(g, fmt("HOT NOW: %s", arcadeGames()[next].displayName).c_str()));

        win();
        CHECK(g.inventory().count(c.id) == 1);
        CHECK(g.operatorRecord().tallies.hotCabinet == next);
    }
}

// The mark visits every offered cabinet, never the one it leaves and never a locked one.
void test_arcade_the_hot_mark_goes_round_the_offered_cabinets() {
    OperatorTallies t;
    std::set<int> visited;
    uint32_t rng = 7;
    for (int i = 0; i < 200; ++i) {
        const int from = t.hotCabinet;
        t.moveHotCabinet(lcgAdvance(rng) >> 16);
        CHECK(t.hotCabinet != from && t.cabinetOffered(t.hotCabinet));
        visited.insert(t.hotCabinet);
    }
    int rows[kArcadeMaxCabinets] = {0};
    CHECK(static_cast<int>(visited.size()) == t.cabinetsOffered(rows));

    // The pet's favourite comes up about twice as often as any other.
    std::map<int, int> landed;
    const int favourite = 1;
    for (int i = 0; i < 6000; ++i) {
        t.hotCabinet = 0;
        t.moveHotCabinet(lcgAdvance(rng) >> 16, favourite);
        ++landed[t.hotCabinet];
    }
    for (const auto& [row, times] : landed)
        if (row != favourite) CHECK(landed[favourite] > times * 3 / 2);
}

// Every win finds one food that lifts Happiness, and a loss finds none.
void test_arcade_a_win_finds_a_treat() {
    const ContentRegistry reg = ContentRegistry::embedded();
    for (const LootEntry& e : kArcadeTreatPool) {
        const ItemDef* d = reg.item(e.id);
        bool lifts = false;
        CHECK(d);
        for (const ItemEffect& fx : d->effects)
            lifts = lifts || (fx.kind == ItemEffect::Kind::Happy && fx.magnitude > 0);
        CHECK(lifts);
    }

    Game g{StartMode::Hatched, "paypup"};
    const int stacker = arcadeRowOf("stacker");
    g.startArcadeRun(stacker, ArcadeDifficulty::Medium);
    playOutTheDrops(g);
    CHECK(!g.arcadeScreen().result().treat);

    g.startArcadeRun(stacker, ArcadeDifficulty::Medium);
    CHECK(playStackerBoard(g, [&](int k) { return stackerHoldLine(g.stacker(), k); }));
    tapB(g);
    const ItemDef* treat = g.arcadeScreen().result().treat;
    CHECK(treat && g.inventory().count(treat->id) > 0);
    CHECK(treat && shows(g, fmt("+1 %s", treat->displayName).c_str()));
}

// Hidden until it is played, then on the list, the cabinet's page and the pet's own, and happier
// to play than any other from the first run.
void test_arcade_a_pet_has_a_favourite_cabinet() {
    const int stacker = arcadeRowOf("stacker");
    for (const bool likes : {true, false}) {
        Game g{StartMode::Hatched, "paypup"};
        g.liveOperator().tallies.hotCabinet = arcadeRowOf("fragger");
        PetUpgrades& palate = g.livePet().upgrades;
        palate.favouriteCabinet = &arcadeGames()[likes ? stacker : arcadeRowOf("clutch")];
        CHECK(!g.petRecord().foundFavouriteCabinet());
        g.model().setHappiness(40);
        g.startArcadeRun(stacker, ArcadeDifficulty::Medium);
        playOutTheDrops(g);
        CHECK(g.model().happiness() == 40 + arcadeHappy(likes));
        CHECK(palate.cabinetFound == likes);
        CHECK(shows(g, fmt("+%d HAPPINESS: FAVOURITE!", arcadeHappy(true)).c_str()) == likes);
        tapB(g);
        enterArcadeCabinet(g, stacker, ArcadeDifficulty::Medium);
        CHECK(shows(g, fmt("PAYS %d BITS + %d HAPPY", kArcadePlayBits,
                           arcadeHappy(likes)).c_str()));
        g.onButton(press(Button::C));
        CHECK(shows(g, "FAV") == likes);
    }

    // Rolled at the first run where there is none, and never one behind an unlock.
    Game g{StartMode::Hatched, "paypup"};
    g.startArcadeRun(stacker, ArcadeDifficulty::Medium);
    playOutTheDrops(g);
    const ArcadeGameDef* rolled = g.petRecord().upgrades.favouriteCabinet;
    CHECK(rolled && favouriteCabinetEligible(*rolled));
}

// What keeps the device's beats coming with the panel dark.
void test_a_walk_needs_its_beats_until_it_waits_for_a_defrag() {
    Game g{StartMode::Hatched, "paypup"};
    CHECK(!g.walksOn());
    enterWalk(g);
    CHECK(g.walksOn());
    uint32_t t = kHeartbeatMs * 40;
    g.tick(t);
    CHECK(g.msToNextBeat() == static_cast<uint32_t>(kHeartbeatMs) || g.highFrameRate());
    g.tick(t += 100);
    CHECK(g.msToNextBeat() == static_cast<uint32_t>(kHeartbeatMs) - 100 || g.highFrameRate());
    g.model().setFragmentation(kBattleFatigueAutoPauseFrag);
    CHECK(!g.walksOn());
}

// --- The two ENDLESS cabinets ----------------------------------------------

// The button that wears skin `s` on the CHROMATOPHORE, in the order the chips draw.
static Button chromaSkinButton(int skin) {
    return skin == 0 ? Button::A : skin == 1 ? Button::B : Button::C;
}

// A cabinet run of the CHROMATOPHORE has no finish line: the till's line decides what a
// WIN is, and the score is free to leave it behind. What comes back is a high score,
// which is the only thing an endless board can be proud of.
void test_arcade_endless_chroma_records_a_high_score() {
    Game g{StartMode::Hatched};
    const int row = arcadeRowOf("chroma");
    uint32_t t = 0;
    // `passes` played perfectly, then a miss on purpose, up to the payout screen. What it paid.
    const auto runOf = [&](int passes) {
        enterArcadeCabinet(g, row, ArcadeDifficulty::Medium);
        g.onButton(press(Button::B));                 // START
        CHECK(g.nav() == Game::Nav::Chroma);
        CHECK(g.chroma().endless() && g.chroma().goal() == 0);
        CHECK(shows(g, fmt("PASS 1   GOAL %d", kArcadeChromaWinPasses).c_str()));
        while (g.chroma().running() && g.chroma().passes() < passes) {
            g.onButton(press(chromaSkinButton(g.chroma().plate())));
            g.tick(t += kFxAnimMs);
        }
        g.onButton(press(chromaSkinButton((g.chroma().plate() + 1) % kChromaSkins)));
        while (g.chroma().running()) g.tick(t += kFxAnimMs);
        CHECK(g.chroma().passes() == passes);
        const int held = g.operatorRecord().bits;
        g.onButton(press(Button::B));                 // bank it
        CHECK(g.nav() == Game::Nav::ArcadeResult);
        return g.operatorRecord().bits - held;
    };

    CHECK(runOf(0) == kArcadePlayBits);
    CHECK(arcadeTally(g, row).plays == 1 && arcadeTally(g, row).wins == 0);
    CHECK(arcadeTally(g, row).best == 0);
    CHECK(showsBig(g, "RUN ENDED"));
    CHECK(shows(g, fmt("SCORE 0 / %d", kArcadeChromaWinPasses).c_str()));
    CHECK(showsBig(g, fmt("+%d BITS", kArcadePlayBits).c_str()));
    g.onButton(press(Button::B));                     // dismiss the payout
    CHECK(g.nav() == Game::Nav::Submenu);

    // Past the line is a win, the best is uncapped, and the payout says what was banked.
    const int best = kArcadeChromaWinPasses + 2;
    CHECK(runOf(best) == kArcadePlayBits + kArcadeScoreBitsMedium);
    CHECK(arcadeTally(g, row).wins == 1 && arcadeTally(g, row).best == best);
    CHECK(showsBig(g, "CLEARED") && shows(g, fmt("SCORE %d - NEW BEST", best).c_str()));
    CHECK(showsBig(g, fmt("+%d BITS", kArcadePlayBits + kArcadeScoreBitsMedium).c_str()));
    g.onButton(press(Button::B));

    // A win short of it is measured against it.
    runOf(best - 1);
    CHECK(arcadeTally(g, row).wins == 2 && arcadeTally(g, row).best == best);
    CHECK(shows(g, fmt("SCORE %d   BEST %d", best - 1, best).c_str()));
}

// The high score is player-level and survives a power cycle (save v55): a run with no
// finish line has a number and nothing else to come back for, so the number has to last.
void test_arcade_high_score_survives_a_reboot() {
    MemSaveStore store;
    int scored = 0;
    const int row = arcadeRowOf("chroma");
    {
        Game g{StartMode::Hatched, "paypup", &store};
        uint32_t t = 0;
        enterArcadeCabinet(g, row, ArcadeDifficulty::Medium);
        g.onButton(press(Button::B));
        while (g.chroma().running() && g.chroma().passes() < 3) {
            g.onButton(press(chromaSkinButton(g.chroma().plate())));
            g.tick(t += kFxAnimMs);
        }
        g.onButton(press(chromaSkinButton((g.chroma().plate() + 1) % kChromaSkins)));
        while (g.chroma().running()) g.tick(t += kFxAnimMs);
        scored = g.chroma().passes();
        CHECK(scored >= 3);
        g.onButton(press(Button::B));                 // bank -> the till records it
        CHECK(arcadeTally(g, row).best == scored);
        g.tick(t + kSaveAutosaveMs + kHeartbeatMs);   // force the autosave
    }
    Game back{StartMode::Hatched, "paypup", &store};
    CHECK(arcadeTally(back, row).best == scored);
    CHECK(arcadeTally(back, row).plays == 1);
}

// A failed trial boot puts the PREVIOUS firmware back under a save the new one has rewritten, so a
// blob loads on a build that has never heard of its tail. Stamping the older version in place is
// what that build sees: every field before the tail intact, and the tail not read.
void test_arcade_high_score_tail_is_rollback_safe() {
    MemSaveStore store;
    Game g{StartMode::Hatched, "paypup", &store};
    CHECK(g.setHackerTag("ROLLBACK_9"));
    g.tick(kSaveAutosaveMs + kHeartbeatMs);         // force the write
    std::vector<uint8_t> blob = store.bytes();
    CHECK(!blob.empty());

    SaveData now;
    CHECK(deserializeSave(blob, now));
    CHECK(now.op.arcadeBest.size() == now.op.arcadeIds.size());

    // The version stamp is a u16 right after the 4-byte magic (serializeSaveInto).
    CHECK(blob[4] == static_cast<uint8_t>(kSaveVersion & 0xFF));
    blob[4] = static_cast<uint8_t>(54 & 0xFF);
    blob[5] = static_cast<uint8_t>((54 >> 8) & 0xFF);

    SaveData older;
    CHECK(deserializeSave(blob, older));            // the old build still loads it...
    CHECK(older.op.arcadeBest.empty());                // ...and only loses what v55 added
    CHECK(std::strcmp(older.op.hackerTag, now.op.hackerTag) == 0);
    CHECK(older.op.arcadeIds.size() == now.op.arcadeIds.size());
    CHECK(older.op.bits == now.op.bits);
}

// What a run on somebody's bill settled is asked onto the medium as it is paid. A hatch board
// pays earlier, with its verdict (test_unplugged.cpp).
void test_every_paid_game_saves_what_it_settled() {
    const auto settlesOwed = [](Game& g, const char* what) {
        uint32_t t = 0;
        for (int i = 0; i < 4000 && g.stacker().running(); ++i) g.tick(t += kFxAnimMs);
        CHECK(!g.stacker().running());
        g.saveNow();
        CHECK(!g.saveSchedule().dirty());
        g.onButton(press(Button::B));
        if (!g.saveSchedule().dirty()) std::printf("  %s does not ask for a save\n", what);
        CHECK(g.saveSchedule().dirty());
    };
    MemSaveStore arcade, maint;
    Game a(StartMode::Hatched, "paypup", &arcade);
    a.startArcadeRun(arcadeRowOf("stacker"), ArcadeDifficulty::Easy);
    settlesOwed(a, "a cabinet");
    Game m(StartMode::Hatched, "paypup", &maint);
    m.model().setFragmentation(60);
    startPlayedMaint(m, MaintKind::Av, ArcadeGameKind::Stacker);
    settlesOwed(m, "a played scan");
}

// What the CHROMATOPHORE draws is the whole game: the water to match, the skin worn, how long
// is left, and whether it is hidden yet.
void test_chroma_screen_shows_the_water_the_skin_and_the_sweep() {
    constexpr int kWaterX = 16, kWaterY = 46, kWaterW = kActiveW - 32, kWaterH = 96;
    constexpr int kChipY = 150, kChipStep = 66, kChipW = 60;
    const Rgb565 ink = palColor(Pal::INK);
    Game g{StartMode::Hatched};
    enterArcadeCabinet(g, arcadeRowOf("chroma"), ArcadeDifficulty::Medium);
    g.onButton(press(Button::B));
    CHECK(shows(g, "CHROMATOPHORE"));

    // The water, in a corner the creature and an early sweep are clear of. Three tones each, and a
    // pattern of its own: weed runs down, a bloom runs across, silt does neither.
    bool seen[kChromaSkins] = {};
    uint32_t t = 0;
    const auto seenAll = [&] { return seen[0] && seen[1] && seen[2]; };
    for (int guard = 0; !seenAll() && guard < 4000; ++guard) {
        const int plate = g.chroma().plate();
        g.onButton(press(chromaSkinButton(plate)));
        const Framebuffer fb = rendered(g);
        const int sweepX = kWaterX + (kWaterW - 3) * g.chroma().sweepPct() / 100;
        for (int y = 0; y < kWaterH; ++y) CHECK(fb.get(sweepX + 1, kWaterY + y) == ink);
        if (g.chroma().sweepPct() < 40) {
            seen[plate] = true;
            std::set<uint16_t> tones;
            bool down = true, across = true;
            for (int y = kWaterY + 8; y < kWaterY + 24; ++y)
                for (int x = 170; x < 206; ++x) {
                    tones.insert(fb.get(x, y));
                    down = down && fb.get(x, y) == fb.get(x, kWaterY + 8);
                    across = across && fb.get(x, y) == fb.get(170, y);
                }
            CHECK(tones.size() == 3 && !tones.count(palColor(Pal::PAPER)));
            CHECK(down == (plate == 0) && across == (plate == 2));
        }
        CHECK(g.chroma().running());
        g.tick(t += kFxAnimMs);
    }
    CHECK(seenAll());

    // The frame is on the worn chip only, and the words say whether it hides you.
    for (int skin = 0; skin < kChromaSkins; ++skin) {
        g.onButton(press(chromaSkinButton(skin)));
        const Framebuffer fb = rendered(g);
        for (int i = 0; i < kChromaSkins; ++i) {
            const int x = kWaterX + i * kChipStep;
            CHECK((fb.get(x, kChipY) == ink) == (i == skin));
            CHECK(fb.get(x + kChipW / 2, kChipY + 3) != palColor(Pal::PAPER));
        }
        CHECK(shows(g, g.chroma().hidden() ? "HIDDEN" : "SHOWING"));
    }
    CHECK(hints(rendered(g), "A KELP  B SILT  C BLOOM", Pal::INK_DIM));

    // The creature is there, and repaints into what it was told to wear.
    g.onButton(press(chromaSkinButton(g.chroma().plate())));
    const Framebuffer changing = rendered(g);
    g.tick(t += kChromaSettleMs);
    CHECK(regionDiffers(changing, rendered(g), 100, 80, 124, 110));

    // Spotted: the sweep stands at the far edge, and nothing spills out of the water.
    g.onButton(press(chromaSkinButton((g.chroma().plate() + 1) % kChromaSkins)));
    while (g.chroma().running()) g.tick(t += kFxAnimMs);
    const Framebuffer over = rendered(g);
    for (int y = kWaterY; y < kWaterY + kWaterH; ++y)
        for (int x = 0; x < kActiveW; ++x)
            CHECK((x >= kWaterX && x < kWaterX + kWaterW) ||
                  over.get(x, y) == palColor(Pal::PAPER));
    CHECK(shows(g, "SPOTTED - RUN ENDED") && hints(over, "B CONTINUE", Pal::INK_DIM));
    const int n = g.chroma().passes();
    const char* es = n == 1 ? "" : "ES";
    CHECK(says(g, fmt("%d PASS%s   GOAL %d", n, es, kArcadeChromaWinPasses).c_str(),
               n > 0 ? Pal::ACCENT : Pal::INK_DIM));
}

// A cabinet starts nothing while it is locked, and leaves no run behind.
void test_a_locked_cabinet_does_not_start() {
    Game g{StartMode::Hatched};
    const int row = arcadeRowOf("cryptogram");
    CHECK(row >= 0 && !g.operatorRecord().tallies.cabinetOffered(row));
    const auto before = g.nav();
    // Solved quotes to play, but not yet the number that opens it.
    for (int i = 0; i < kQuoteArcadeUnlockWins - 1; ++i) g.setQuoteTier(i, CryptogramTier::Solved);
    g.startArcadeRun(row, ArcadeDifficulty::Easy);
    CHECK(!g.inArcadeRun() && g.nav() == before);
    g.setQuoteTier(kQuoteArcadeUnlockWins - 1, CryptogramTier::Solved);
    g.startArcadeRun(row, ArcadeDifficulty::Easy);
    CHECK(g.inArcadeRun() && g.nav() != before);
}

// The payout screen is about the run that just ended, not the one before it or none.
void test_the_payout_screen_shows_the_run_that_ended() {
    Game g{StartMode::Hatched};
    const int row = arcadeRowOf("chroma");
    uint32_t t = 0;
    int best = 0;
    for (const int passes : {3, 1, 3}) {
        enterArcadeCabinet(g, row, ArcadeDifficulty::Medium);
        g.onButton(press(Button::B));
        while (g.chroma().running() && g.chroma().passes() < passes) {
            g.onButton(press(chromaSkinButton(g.chroma().plate())));
            g.tick(t += kFxAnimMs);
        }
        g.onButton(press(chromaSkinButton((g.chroma().plate() + 1) % kChromaSkins)));
        while (g.chroma().running()) g.tick(t += kFxAnimMs);
        CHECK(g.chroma().passes() == passes);
        g.onButton(press(Button::B));
        CHECK(g.nav() == Game::Nav::ArcadeResult);
        const ArcadeResult& r = g.arcadeScreen().result();
        CHECK(r.cabinet == row && r.score == passes && !r.won);
        CHECK(r.scoreMax == kArcadeChromaWinPasses);
        CHECK(r.newBest == (passes > best));           // matching the best is not beating it
        best = std::max(best, passes);
        CHECK(r.bits == kArcadePlayBits + kArcadeScoreBitsMedium * passes / kArcadeChromaWinPasses);
        Framebuffer fb(kActiveW, kActiveH);
        g.render(fb);
        char line[32];
        std::snprintf(line, sizeof(line), "SCORE %d / %d", passes, kArcadeChromaWinPasses);
        CHECK(finds(fb, line, palColor(Pal::INK_DIM)));
        std::snprintf(line, sizeof(line), "+%d HAPPINESS", kArcadePlayHappy);
        CHECK(finds(fb, line, palColor(Pal::INK)));
        g.onButton(press(Button::B));
    }
    // The cabinet's own page keeps the record: three runs, none of them won.
    enterArcadeCabinet(g, row, ArcadeDifficulty::Medium);
    Framebuffer fb(kActiveW, kActiveH);
    g.render(fb);
    CHECK(finds(fb, "BEST 3   0-3", palColor(Pal::INK_DIM)));
}

// Reaching the win line is a win: the score that lands exactly on it counts.
void test_a_score_on_the_line_wins() {
    Game g{StartMode::Hatched};
    const int row = arcadeRowOf("chroma");
    uint32_t t = 0;
    enterArcadeCabinet(g, row, ArcadeDifficulty::Medium);
    g.onButton(press(Button::B));
    while (g.chroma().running() && g.chroma().passes() < kArcadeChromaWinPasses) {
        g.onButton(press(chromaSkinButton(g.chroma().plate())));
        g.tick(t += kFxAnimMs);
    }
    g.onButton(press(chromaSkinButton((g.chroma().plate() + 1) % kChromaSkins)));
    while (g.chroma().running()) g.tick(t += kFxAnimMs);
    CHECK(g.chroma().passes() == kArcadeChromaWinPasses);
    g.onButton(press(Button::B));
    CHECK(arcadeTally(g, row).wins == 1);
    CHECK(g.arcadeScreen().result().won);
    // From the line up the score is told against the best and not the line.
    char line[32];
    std::snprintf(line, sizeof(line), "SCORE %d - NEW BEST", kArcadeChromaWinPasses);
    Framebuffer fb(kActiveW, kActiveH);
    g.render(fb);
    CHECK(finds(fb, line, palColor(Pal::INK_DIM)));
}

// The RULES page over the stacker takes the presses: nothing is dropped underneath it.
void test_the_rules_page_holds_the_stacker() {
    Game g{StartMode::Hatched};
    g.startArcadeRun(arcadeRowOf("stacker"), ArcadeDifficulty::Easy);
    g.onButton(chordAC());
    CHECK(g.gameBriefOpen());
    g.onButton(press(Button::B));
    CHECK(g.stacker().row() == 0 && g.stacker().running());
    CHECK(g.nav() == Game::Nav::Stacker);
}

// The result card shows a score against its line until the line is passed, then against the best.
void test_the_result_card_measures_a_score_against_what_is_left() {
    const ArcadeGameDef& def = arcadeGames()[0];
    const struct { int score, scoreMax, best; bool newBest; const char* says; } kRuns[] = {
        {4, 10, 4, true, "SCORE 4 / 10"},
        {10, 10, 10, true, "SCORE 10 - NEW BEST"},
        {12, 10, 30, false, "SCORE 12   BEST 30"},
        {12, 10, 0, false, "SCORE 12 / 10"},          // no best kept: nothing else to show
    };
    for (const auto& r : kRuns) {
        ArcadeResultView v;
        v.score = r.score;
        v.scoreMax = r.scoreMax;
        v.best = r.best;
        v.newBest = r.newBest;
        Framebuffer fb(kActiveW, kActiveH);
        drawArcadeResult(fb, def, v);
        CHECK(finds(fb, r.says, palColor(Pal::INK_DIM)));
    }
    Framebuffer fb(kActiveW, kActiveH);
    drawArcadeResult(fb, def, ArcadeResultView{});    // win or lose: a verdict and no score
    CHECK(!finds(fb, "SCORE 0 / 0", palColor(Pal::INK_DIM)));
}

// The cabinet list says how often each one has been played.
void test_the_cabinet_list_counts_your_plays() {
    Game g{StartMode::Hatched, "paypup"};
    g.liveOperator().tallies.arcade[arcadeRowOf("fragger")].plays = 7;
    enterSubmenuId(g, SubmenuId::Games);
    CHECK(shows(g, "x7") && shows(g, "NEW"));
    CHECK(says(g, "HOT", Pal::ACCENT));               // and which one is HOT
}

// Every offered cabinet fits above the button hints, however many are unlocked.
void test_the_cabinet_list_scrolls_to_the_last_one() {
    Game g{StartMode::Hatched, "paypup"};
    for (int i = 0; i < kQuoteArcadeUnlockWins; ++i) g.setQuoteTier(i, CryptogramTier::Solved);
    enterSubmenuId(g, SubmenuId::Games);
    const char* last = arcadeGames()[arcadeGameCount() - 1].displayName;
    CHECK(!shows(g, last));
    for (int i = 1; i < arcadeGameCount(); ++i) tapA(g);
    CHECK(g.arcadeScreen().row() == arcadeGameCount() - 1);
    CHECK(shows(g, last));
    CHECK(!shows(g, arcadeGames()[0].displayName));
}

// A board's footer is its context's: a score at a cabinet, Fragmentation in MAINT, and Bits only
// where a DEFRAG plays a game that has a Bits unit.
void test_a_board_says_what_it_is_worth_here() {
    Game a{StartMode::Hatched, "paypup"};
    a.startArcadeRun(arcadeRowOf("stacker"), ArcadeDifficulty::Easy);
    CHECK(shows(a, "SCORE 0") && !shows(a, "-0 FRAG"));
    tapB(a);                                          // one course up, and worth something
    CHECK(a.stacker().score() > 0);
    char line[24];
    std::snprintf(line, sizeof(line), "SCORE %d", a.stacker().score());
    CHECK(shows(a, line));

    for (const MaintKind kind : {MaintKind::Defrag, MaintKind::Av}) {
        for (const ArcadeGameKind game : {ArcadeGameKind::Stacker, ArcadeGameKind::Fragger}) {
            Game g{StartMode::Hatched, "paypup"};
            g.model().setFragmentation(60);
            startPlayedMaint(g, kind, game);
            const bool bits = kind == MaintKind::Defrag && arcadeGameByKind(game)->bitsUnitName;
            CHECK(shows(g, "FRAG 60"));
            CHECK(shows(g, "+0 B") == bits && shows(g, "-0 FRAG") == !bits);
        }
    }
}

// Each halving of the raft that keeps the egg sounds, and the last says which way it went.
void test_the_clutch_sounds_its_halvings_and_its_end() {
    bool won = false, lost = false;
    for (int seed = 1; seed <= 40 && !(won && lost); ++seed) {
        Game g{StartMode::Hatched, "paypup"};
        g.seedRng(seed);
        g.startArcadeRun(arcadeGameIndexById("clutch"), ArcadeDifficulty::Easy);
        RecordingSound out;
        g.setSoundOut(&out);
        g.setSoundMode(SoundMode::All);
        int halvings = 0;
        for (; !g.eggPick()->resolved; ++halvings) tapB(g);
        (g.eggPick()->won ? won : lost) = true;
        CHECK(out.count(Sound::Point) == halvings - 1);
        CHECK(out.count(Sound::Clear) == (g.eggPick()->won ? 1 : 0));
        CHECK(out.count(Sound::Crash) == (g.eggPick()->won ? 0 : 1));
    }
    CHECK(won && lost);
}

// A won cabinet shows on the pet at home, and a lost one does not.
void test_a_won_cabinet_leaves_the_pet_singing() {
    for (const bool win : {true, false}) {
        for (int seed = 1; seed <= 60; ++seed) {
            Game g{StartMode::Hatched, "paypup"};
            g.seedRng(seed);
            g.startArcadeRun(arcadeGameIndexById("clutch"), ArcadeDifficulty::Easy);
            while (!g.eggPick()->resolved) tapB(g);
            if (g.eggPick()->won != win) continue;
            tapB(g);                              // the till
            tapC(g);                              // ...and off it
            std::set<Emote> seen;
            uint32_t t = g.nowMs();
            for (uint32_t end = kAutoDefocusMs + 60 * kHeartbeatMs; t < end;) {
                g.tick(t += kHeartbeatMs);        // the menu tucks away on its own
                seen.insert(g.home().playingEmote());
            }
            CHECK((seen.count(Emote::Tune) == 1) == win);
            break;
        }
    }
}

// The dial set on a MAINT page paces its board as it does a cabinet's.
void test_a_maint_board_runs_at_its_dials_pace() {
    const auto steps = [](ArcadeDifficulty d) {
        Game g{StartMode::Hatched};
        g.model().setFragmentation(60);
        startPlayedMaint(g, MaintKind::Defrag, ArcadeGameKind::Stacker, d);
        int moved = 0, last = g.stacker().left();
        for (uint32_t ms = 1; ms <= 1000; ++ms) {
            g.tick(ms);
            if (g.stacker().left() != last) { ++moved; last = g.stacker().left(); }
        }
        return moved;
    };
    CHECK(steps(ArcadeDifficulty::Easy) < steps(ArcadeDifficulty::Hard));
}

// Hunger falls every few minutes. That is not worth a write to flash, and it earns XP only
// with the Rig row that pays for it.
void test_passing_time_alone_owes_no_save() {
    for (const int row : {0, 1}) {
        MemSaveStore store;
        Game g{StartMode::Hatched, "paypup", &store};
        g.liveOperator().rig.level[kRigRowHungerXpRate] = row;
        g.model().setHunger(100);
        uint32_t t = 1;
        g.tick(t);
        CHECK(g.saveNow() && !g.saveSchedule().dirty());
        g.tick(t += 10);
        CHECK(!g.saveSchedule().dirty());
        while (g.model().hunger() == 100) {
            g.saveNow();                          // so no older debt is due
            g.tick(t += 250);
        }
        CHECK(g.saveSchedule().dirty() == (row == 1));
    }
}

// MAINT's page reads the pet, the bag and the game it is paid in, and its dial starts at EASY
// each time round.
void test_maint_page_reads_the_pet_and_the_bag() {
    Game g{StartMode::Hatched};
    g.model().setFragmentation(60);
    g.livePet().defragCount = 7;
    g.inventory().add(kDefragToolId, 3);
    g.setMaintPlayedGame(MaintKind::Defrag, ArcadeGameKind::Fragger);
    g.setMaintPlayedGame(MaintKind::Av, ArcadeGameKind::Stacker);
    enterSubmenuId(g, SubmenuId::Maint);
    tapB(g);
    CHECK(says(g, "DEFRAGS DONE: 7", Pal::INK_DIM));
    CHECK(says(g, "HELD DEFRAG TOOLS: 3", Pal::INK_DIM));
    const auto toPlayed = [&](ArcadeDifficulty d) {
        const std::string dial = fmt("%s x%d", arcadeDifficultyName(d), arcadeRewardMult(d));
        for (int i = 0; i < 9 && !says(g, dial.c_str(), Pal::INK_DIM); ++i) tapA(g);
        CHECK(says(g, dial.c_str(), Pal::INK_DIM));
    };
    const ArcadeGameDef& fragger = *arcadeGameByKind(ArcadeGameKind::Fragger);
    toPlayed(ArcadeDifficulty::Hard);
    CHECK(shows(g, fragger.unitName) && shows(g, fragger.bitsUnitName));
    tapA(g);                                      // off the row, and round to it again
    CHECK(g.maintScreen().difficulty() == ArcadeDifficulty::Easy);
    CHECK(!shows(g, fragger.unitName));

    tapC(g);
    g.model().setFragmentation(0);
    tapB(g);
    CHECK(says(g, "- NOTHING TO DEFRAGMENT -", Pal::INK_DIM));
    tapC(g);
    tapA(g);
    tapB(g);
    CHECK(says(g, "REMOVES ROGUE PROCESSES.", Pal::INK));
}

// A MAINT process fills its bar as it runs, and either way out dismisses the result.
void test_a_maint_process_is_seen_to_run() {
    for (const Button out : {Button::B, Button::C}) {
        Game g{StartMode::Hatched};
        g.model().setFragmentation(60);
        g.liveOperator().bits = 9999;
        enterSubmenuId(g, SubmenuId::Maint);
        tapB(g);
        tapB(g);
        CHECK(shows(g, "DEFRAGMENTING..."));
        const Framebuffer start = rendered(g);
        g.tick(g.nowMs() + kHeartbeatMs);
        g.tick(g.nowMs() + kHeartbeatMs);
        g.tick(g.nowMs() + kHeartbeatMs);
        CHECK(!sameFrame(start, rendered(g)));
        for (int i = 0; i < 100 && !g.maintRun()->resolved; ++i) g.tick(g.nowMs() + kHeartbeatMs);
        g.onButton(press(out));
        CHECK(!g.maintRun());
    }
}
