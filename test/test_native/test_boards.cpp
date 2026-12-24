// test_boards.cpp: what every minigame board owes whichever screen or till it is played
// for. A Game holds one of each and deals it again for every run, so a second run has to
// start as clean as the first.
//
// One slice of the native suite; see test_gates.h for the shared fixtures and
// test_main.cpp for the roster that runs these.
#include "test_gates.h"

#include "core/model/chromatophore.h"
#include "core/model/disk_decryption.h"
#include "core/model/fragger.h"
#include "core/model/isolation.h"

namespace {

using Reading = std::vector<int>;

Reading read(const Stacker& s) {
    Reading r{s.left(), s.width(), s.row(), s.dropsLeft(), s.calls(), s.destroyed(),
              s.score(), static_cast<int>(s.state())};
    for (int c = 0; c < kStackerCols; ++c) r.push_back(s.height(c));
    for (int i = 0; i < s.threatCount(); ++i) {
        r.push_back(s.threatCol(i));
        r.push_back(s.threatRow(i));
    }
    return r;
}

Reading read(const Fragger& f) {
    Reading r{f.lanes(), f.lane(), f.hits(), f.written(), f.caught(), f.crashLane(),
              static_cast<int>(f.state())};
    for (int row = 0; row < kFraggerRows; ++row)
        for (int l = 0; l < f.lanes(); ++l) r.push_back(static_cast<int>(f.cell(row, l)));
    return r;
}

Reading read(const Isolation& w) {
    Isolation spare = w;   // what it owes the clock, read off a copy: asking spends it
    Reading r{w.goal(), w.dots(), w.dot(), w.dir(), spare.bankDots(),
              static_cast<int>(w.state())};
    for (int i = 0; i < w.length(); ++i) r.push_back(w.segment(i));
    for (int c = 0; c < kIsolationCells; ++c) r.push_back(w.bodyAt(c));
    return r;
}

Reading read(const Chromatophore& c) {
    Chromatophore spare = c;
    return {c.goal(), c.plate(), c.worn(), c.leaving(), c.wearPct(), c.sweepPct(), c.passes(),
            c.round(), spare.bankPasses(), static_cast<int>(c.state())};
}

Reading read(const DiskDecryption& d) {
    Reading r{d.cursor(), d.played(), d.duplicatesAllowed(), d.score(),
              static_cast<int>(d.state())};
    for (int s = 0; s < kDecryptionSlots; ++s) {
        r.push_back(d.codeAt(s));
        r.push_back(d.guess(s));
        r.push_back(d.locked(s));
    }
    return r;
}

// One press and one beat of each board, `n` picking the press.
void play(Stacker& s, uint32_t n) { if (n % 7 == 0) s.drop(); s.step(); }
void play(Fragger& f, uint32_t n) {
    if (n % 4 == 0) f.moveLeft();
    else if (n % 4 == 1) f.moveRight();
    else f.fire();
    if (n % 3 == 0) f.step();
}
// The worm heads for its byte, so a run is long enough to leave growth owed at the end.
void play(Isolation& w, uint32_t n) {
    const int dx = w.dot() % kIsolationCols - w.head() % kIsolationCols;
    const int dy = w.dot() / kIsolationCols - w.head() / kIsolationCols;
    const int want = dx > 0 ? 0 : dx < 0 ? 2 : dy > 0 ? 1 : 3;
    const int turn = (want - w.dir() + 4) % 4;
    if (turn == 1) w.turnRight();
    else if (turn == 3 || (turn == 2 && n % 2)) w.turnLeft();
    else if (turn == 2) w.turnRight();
    if (n % 3) w.step();
}
void play(Chromatophore& c, uint32_t n) {
    c.wear(n % 9 == 0 ? static_cast<int>(n / 9 % kChromaSkins) : c.plate());
    c.tick(150);
}
void play(DiskDecryption& d, uint32_t n) {
    if (n % 4 == 0) d.stepBack();
    else if (n % 4 == 1) d.cycleColour();
    else d.lockIn();
}

// What a board still owes the hatch clock. Asking spends it, so asking again owes nothing.
int bank(Isolation& w) { return w.bankDots(); }
int bank(Chromatophore& c) { return c.bankPasses(); }
template <typename Board> int bank(Board&) { return 0; }

// Play a board out under one set of rules, bank it, and deal it again under another: it
// reads as a board that never saw the first run, then and through every press after.
template <typename Board, typename Deal>
void replaysClean(const char* name, Deal deal) {
    int off = 0;
    for (uint32_t seed = 1; seed <= 12; ++seed) {
        Board used;
        deal(used, seed, /*first=*/true);
        uint32_t rng = seed;
        for (int i = 0; i < 40 * static_cast<int>(seed); ++i) {
            lcgAdvance(rng);
            play(used, rng >> 16);
        }
        bank(used);
        CHECK(bank(used) == 0);

        Board fresh;
        deal(used, seed + 100, /*first=*/false);
        deal(fresh, seed + 100, /*first=*/false);
        if (read(used) != read(fresh)) ++off;
        for (int i = 0; i < 400; ++i) {
            lcgAdvance(rng);
            play(used, rng >> 16);
            play(fresh, rng >> 16);
            if (read(used) != read(fresh)) ++off;
        }
    }
    if (off) std::printf("  %s carries something into its next run\n", name);
    CHECK(off == 0);
}

}  // namespace

void test_every_board_is_dealt_clean() {
    replaysClean<Stacker>("the stacker", [](Stacker& s, uint32_t seed, bool first) {
        s.reset(seed, first ? 3 : 1);
    });
    replaysClean<Fragger>("FRAGGER", [](Fragger& f, uint32_t seed, bool first) {
        f.reset(seed, first ? kFraggerMaxLanes : kFraggerMinLanes);
    });
    replaysClean<Isolation>("the Isolation Protocol", [](Isolation& w, uint32_t seed, bool) {
        w.reset(seed, 30);
    });
    replaysClean<Chromatophore>("the CHROMATOPHORE", [](Chromatophore& c, uint32_t seed,
                                                       bool first) {
        if (first) c.reset(seed, {0, 4000, 400, ChromaWater::Switching});
        else c.reset(seed, {6, 3000, 200, ChromaWater::Steady});
    });
    replaysClean<DiskDecryption>("DISK DECRYPTION", [](DiskDecryption& d, uint32_t seed,
                                                      bool first) {
        d.reset(seed, first ? DecryptKey::MayRepeat : DecryptKey::Distinct);
    });
}

// The buffer's four walls each end the run at their own edge: not a cell short, and not
// a cell through.
void test_isolation_has_four_walls() {
    struct Wall { const char* name; int turns; };
    static const Wall kWalls[] = {{"right", 0}, {"bottom", 1}, {"left", 2}, {"top", 3}};
    for (const Wall& wall : kWalls) {
        Isolation w;
        w.reset(7u, 0);
        w.step();
        for (int i = 0; i < wall.turns; ++i) { w.turnRight(); w.step(); }
        CHECK(w.running() && w.dir() == wall.turns);
        for (int i = 0; i < kIsolationCells && w.running(); ++i) w.step();
        CHECK(w.state() == Isolation::State::Crashed);
        const int col = w.head() % kIsolationCols, row = w.head() / kIsolationCols;
        const bool atEdge = wall.turns == 0   ? col == kIsolationCols - 1
                            : wall.turns == 1 ? row == kIsolationRows - 1
                            : wall.turns == 2 ? col == 0
                                              : row == 0;
        if (!atEdge) std::printf("  the %s wall is not at the edge\n", wall.name);
        CHECK(atEdge);
    }
}

// Every run slides out from the left wall, whichever way the last one was going.
void test_stacker_each_run_starts_at_the_left() {
    Stacker s(kStackerGateSeed, /*calls=*/0);
    for (int i = 0; i < kStackerCols - kStackerStartWidth + 2; ++i) s.step();   // on its way back
    CHECK(s.left() > 0 && s.left() < kStackerCols - kStackerStartWidth);
    s.drop();
    CHECK(s.left() == 0);
    s.step();
    CHECK(s.left() == 1);
}

// A column holds the height of the well and no more, and a lock with nowhere to land is
// not spent.
void test_stacker_a_full_column_takes_no_more() {
    static_assert(kStackerDrops > kStackerRows, "the test fills a column with locks to spare");
    Stacker s;
    // Neither intruder over the hand, which never moves: this is about the walls.
    for (uint32_t seed = 0; seed < 20; ++seed) {
        s.reset(seed, /*calls=*/0);
        if (s.threatCol(0) >= s.width() && s.threatCol(1) >= s.width()) break;
    }
    CHECK(s.threatCol(0) >= s.width() && s.threatCol(1) >= s.width());
    for (int i = 0; i < kStackerRows; ++i) s.drop();
    CHECK(s.height(0) == kStackerRows && s.row() == kStackerRows - 1);
    const int left = s.dropsLeft(), blocks = s.blocks();
    CHECK(left > 0);
    s.drop();
    CHECK(s.dropsLeft() == left && s.blocks() == blocks && s.width() == kStackerStartWidth);
}

// A block cannot land in the cell an intruder is sitting in: on the floor, it is too late.
void test_stacker_no_block_lands_on_an_intruder() {
    Stacker s(kStackerGateSeed, /*calls=*/0);
    const int col = s.threatCol(0);
    while (s.running() && s.threatRow(0) > 0) s.step();
    CHECK(s.running() && s.threatRow(0) == 0);
    while (s.running() && (col < s.left() || col >= s.left() + s.width())) s.step();
    CHECK(s.running());
    s.drop();
    CHECK(s.height(col) == 0);
    CHECK(s.blocks() == kStackerStartWidth - 1 && s.width() == kStackerStartWidth - 1);
}

// Intruders over one column queue up a row apart, and never share a cell on the way down.
void test_stacker_intruders_never_share_a_cell() {
    for (uint32_t seed = 1; seed <= 30; ++seed) {
        Stacker s(seed, /*calls=*/3);
        int shared = 0;
        for (int i = 0; i < 4000 && s.running(); ++i) {
            if (i % 5 == 0) s.drop();
            s.step();
            for (int a = 0; a < s.threatCount(); ++a)
                for (int b = 0; b < a; ++b)
                    if (s.threatCol(a) == s.threatCol(b) && s.threatRow(a) == s.threatRow(b))
                        ++shared;
        }
        CHECK(shared == 0);
    }
}

// What EASY outlines and how corrupt a row is drawn both come off the row as it was played.
void test_decryption_rows_remember_what_was_guessed() {
    DiskDecryption d;
    d.reset(5u, DecryptKey::Distinct);
    int key[kDecryptionSlots], outside = 0;
    for (int s = 0; s < kDecryptionSlots; ++s) key[s] = d.codeAt(s);
    while (outside == key[0] || outside == key[1] || outside == key[2]) ++outside;

    const auto guess = [&d](int a, int b, int c) {
        const int want[] = {a, b, c};
        for (int s = 0; s < kDecryptionSlots; ++s) {
            while (d.guess(s) != want[s]) d.cycleColour();
            d.lockIn();
        }
    };
    guess(outside, outside, outside);           // nothing right
    guess(key[0], key[2], outside);             // one right, one in the wrong place
    guess(key[2], key[2], outside);             // one colour of the key, guessed twice
    CHECK(d.corruption(0) == 2 * kDecryptionSlots);
    CHECK(d.corruption(1) == 3 && d.row(1).exact == 1 && d.row(1).colour == 1);
    CHECK(d.row(2).exact == 0 && d.row(2).colour == 1);
    for (int s = 0; s < kDecryptionSlots; ++s) {
        CHECK(!d.exactAt(0, s) && !d.exactAt(2, s));
        CHECK(d.exactAt(1, s) == (s == 0));
        CHECK(!d.exactAt(3, s));                // not played yet
    }
    CHECK(d.row(1).slots[1] == key[2]);

    // A finished board takes no more rows.
    DiskDecryption lost;
    lost.reset(5u, DecryptKey::Distinct);
    while (lost.running()) lost.lockIn();
    CHECK(lost.played() == kDecryptionAttempts);
    const Reading over = read(lost);
    lost.stepBack();
    lost.cycleColour();
    CHECK(read(lost) == over);
}
