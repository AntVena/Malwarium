// test_port_knock.cpp: native gates for PORT KNOCK, the board (core/model/port_knock.h) and the
// cabinet it is played on.
#include "test_gates.h"

#include "core/model/port_knock.h"

namespace {

constexpr uint32_t kStep = 400;
constexpr Button kPortButtons[kKnockPorts] = {Button::A, Button::B, Button::C};

void hearItOut(PortKnock& k) {
    for (int i = 0; i < 100000 && k.state() == PortKnock::State::Listening; ++i) k.tick(10);
}

std::vector<int> sequenceOf(PortKnock k) {
    hearItOut(k);
    std::vector<int> out;
    const int n = k.length();
    for (int i = 0; i < n; ++i) {
        out.push_back(k.wanted());
        k.knock(k.wanted());
    }
    return out;
}

void hearItOut(Game& g, uint32_t& t) {
    for (int i = 0; i < 100000 && g.portKnock().state() == PortKnock::State::Listening; ++i)
        g.tick(t += 20);
}

// Repeats sequences until `length` has been repeated.
void knockTo(Game& g, uint32_t& t, int length) {
    while (g.portKnock().best() < length) {
        hearItOut(g, t);
        g.onButton(press(kPortButtons[g.portKnock().wanted()]));
    }
}

void knockWrong(Game& g, uint32_t& t) {
    hearItOut(g, t);
    g.onButton(press(kPortButtons[(g.portKnock().wanted() + 1) % kKnockPorts]));
}

}  // namespace

// What the ports show is the sequence asked for: as many lights, in that order, each with a dark
// gap after it.
void test_port_knock_plays_what_it_asks_for() {
    for (uint32_t seed = 1; seed <= 20; ++seed) {
        PortKnock k;
        k.reset(seed, kStep, KnockOrder::Grown);
        const std::vector<int> want = sequenceOf(k);
        std::vector<int> seen;
        int last = -1;
        while (k.state() == PortKnock::State::Listening) {
            if (k.lit() >= 0 && last < 0) seen.push_back(k.lit());
            last = k.lit();
            k.tick(10);
        }
        CHECK(last == -1);
        CHECK(seen == want);
        CHECK(static_cast<int>(want.size()) == kKnockFirstLength);
    }
}

// A press while the daemon knocks does nothing, and an answer has no clock on it.
void test_port_knock_waits_for_the_player() {
    PortKnock k;
    k.reset(3, kStep, KnockOrder::Grown);
    for (int port = 0; port < kKnockPorts; ++port)
        CHECK(k.knock(port) == PortKnock::Knock::Ignored);
    CHECK(k.running() && k.answered() == 0);
    hearItOut(k);
    k.tick(10u * 60u * 1000u);
    CHECK(k.state() == PortKnock::State::Answering);
    CHECK(k.knock(k.wanted()) == PortKnock::Knock::Right);
}

// Each sequence repeated is a knock longer. GROWN keeps the ones before it and FRESH does not.
void test_port_knock_grows_by_one() {
    for (const KnockOrder order : {KnockOrder::Grown, KnockOrder::Fresh}) {
        PortKnock k;
        k.reset(11, kStep, order);
        int kept = 0;
        for (int n = kKnockFirstLength; n < 12; ++n) {
            const std::vector<int> before = sequenceOf(k);
            CHECK(k.length() == n);
            hearItOut(k);
            for (int i = 0; i < n - 1; ++i)
                CHECK(k.knock(k.wanted()) == PortKnock::Knock::Right);
            CHECK(k.best() == (n == kKnockFirstLength ? 0 : n - 1));
            CHECK(k.knock(k.wanted()) == PortKnock::Knock::Opened);
            CHECK(k.best() == n);
            const std::vector<int> after = sequenceOf(k);
            CHECK(after.size() == before.size() + 1);
            kept += std::equal(before.begin(), before.end(), after.begin());
        }
        CHECK(order == KnockOrder::Grown ? kept == 12 - kKnockFirstLength : kept <= 1);
    }
}

// The first wrong knock ends it, with what was already repeated kept.
void test_port_knock_one_wrong_knock_ends_it() {
    PortKnock k;
    k.reset(5, kStep, KnockOrder::Grown);
    hearItOut(k);
    for (int i = 0; i < kKnockFirstLength; ++i) k.knock(k.wanted());
    hearItOut(k);
    const int wrong = (k.wanted() + 1) % kKnockPorts;
    CHECK(k.knock(wrong) == PortKnock::Knock::Wrong);
    CHECK(!k.running() && k.missed() == wrong && k.best() == kKnockFirstLength);
    CHECK(k.knock(k.wanted()) == PortKnock::Knock::Ignored);
}

// The longest sequence is asked for again and never run past.
void test_port_knock_stops_growing_at_its_longest() {
    PortKnock k;
    k.reset(9, 1, KnockOrder::Fresh);
    for (int i = 0; i < 40000 && k.running(); ++i) {
        hearItOut(k);
        k.knock(k.wanted());
    }
    CHECK(k.running() && k.best() == kKnockMaxLength && k.length() == kKnockMaxLength);
}

// The cabinet: the buttons are the ports, eight repeated is a win, and the run is banked at the
// first wrong knock.
void test_port_knock_cabinet_pays_the_longest_repeated() {
    const int row = arcadeGameIndexById("port_knock");
    CHECK(row >= 0);
    for (const int reached : {0, 5, kArcadeKnockWinLength, kArcadeKnockWinLength + 3}) {
        Game g{StartMode::Hatched, "paypup"};
        g.liveOperator().tallies.hotCabinet = 0;
        const int bits = g.operatorRecord().bits;
        enterArcadeCabinet(g, row, ArcadeDifficulty::Medium);
        tapB(g);
        CHECK(g.nav() == Game::Nav::PortKnock && shows(g, "LISTEN"));
        uint32_t t = 0;
        if (reached) knockTo(g, t, reached);
        hearItOut(g, t);
        CHECK(shows(g, "KNOCK IT BACK"));
        knockWrong(g, t);
        CHECK(shows(g, "PORTS SHUT"));
        CHECK(shows(g, fmt("%d KNOCKS   GOAL %d", reached, kArcadeKnockWinLength).c_str()));
        tapA(g);
        CHECK(g.nav() == Game::Nav::PortKnock);        // only B leaves the verdict
        tapB(g);
        CHECK(g.nav() == Game::Nav::ArcadeResult);
        const int share = std::min(reached, kArcadeKnockWinLength);
        CHECK(g.operatorRecord().bits ==
              bits + kArcadePlayBits + kArcadeScoreBitsMedium * share / kArcadeKnockWinLength);
        CHECK(arcadeTally(g, row).wins == (reached >= kArcadeKnockWinLength ? 1 : 0));
        CHECK(arcadeTally(g, row).best == reached);
    }
}

// The dial is the daemon's pace, and only HARD throws the sequence away.
void test_port_knock_dial_paces_the_daemon() {
    uint32_t took[kArcadeDifficulties] = {};
    for (int d = 0; d < kArcadeDifficulties; ++d) {
        Game g{StartMode::Hatched, "paypup"};
        g.startArcadeRun(arcadeGameIndexById("port_knock"), static_cast<ArcadeDifficulty>(d));
        hearItOut(g, took[d]);
    }
    CHECK(took[0] > took[1] && took[1] > took[2]);
}

// Every port has a note, heard the same whoever knocks it.
void test_port_knock_has_a_note_a_port() {
    Game g{StartMode::Hatched, "paypup"};
    RecordingSound out;
    g.setSoundOut(&out);
    g.setSoundMode(SoundMode::All);
    g.startArcadeRun(arcadeGameIndexById("port_knock"), ArcadeDifficulty::Medium);
    out.cues.clear();
    uint32_t t = 0;
    hearItOut(g, t);
    std::vector<Sound> daemon;
    for (const auto& c : out.cues) daemon.push_back(c.sound);
    CHECK(static_cast<int>(daemon.size()) == kKnockFirstLength);
    for (int i = 0; i + 1 < kKnockFirstLength; ++i) {
        out.cues.clear();
        g.onButton(press(kPortButtons[g.portKnock().wanted()]));
        CHECK(!out.cues.empty() && out.cues.back().sound == daemon[i]);
    }
}

// With the sound off the board can still be won: the lights on the screen are read back off the
// frame and nothing else is used, every knock apart from the one before it, even on the same port.
void test_port_knock_is_won_with_the_sound_off() {
    for (const auto dial : {ArcadeDifficulty::Easy, ArcadeDifficulty::Medium, ArcadeDifficulty::Hard}) {
        Game g{StartMode::Hatched, "paypup"};
        g.setSoundMode(SoundMode::Off);
        g.startArcadeRun(arcadeGameIndexById("port_knock"), dial);
        // A lit port is the only thing that paints its middle in the accent. Read off the frame.
        const auto litOnScreen = [&g] {
            Framebuffer fb(kActiveW, kActiveH);
            g.render(fb);
            int lit = -1;
            for (int port = 0; port < kKnockPorts; ++port)
                if (fb.data()[120 * kActiveW + 16 + port * 68 + 4] == palColor(Pal::ACCENT)) lit = port;
            return lit;
        };
        uint32_t t = 0;
        while (g.portKnock().best() < kArcadeKnockWinLength && g.portKnock().running()) {
            std::vector<int> seen;
            // The player's own last knock may still be fading: wait for the dark first.
            while (litOnScreen() >= 0) g.tick(t += 20);
            int last = -1;
            while (g.portKnock().state() == PortKnock::State::Listening) {
                g.tick(t += 20);
                const int lit = litOnScreen();
                if (lit >= 0 && last < 0) seen.push_back(lit);
                last = lit;
            }
            CHECK(static_cast<int>(seen.size()) == g.portKnock().length());
            for (int port : seen) g.onButton(press(kPortButtons[port]));
        }
        CHECK(g.portKnock().best() == kArcadeKnockWinLength);
    }
}
