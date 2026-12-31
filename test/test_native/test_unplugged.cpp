// test_unplugged.cpp: native gates for power lost while the game waits. Each saves where the
// player stands, boots a second game off that save, and holds it to what the screen said.
#include "test_gates.h"

using namespace mal;
using Nav = Game::Nav;

namespace {

// One press toward winning the hatch board that is up, and the time it takes. The worm steers
// for its byte, so its run is worth something before it ends.
void playToWin(Game& g, uint32_t& t) {
    static constexpr Button kSkins[] = {Button::A, Button::B, Button::C};
    if (g.nav() == Nav::Decryption) {
        const DiskDecryption& d = g.decryption();
        g.onButton(press(d.guess(d.cursor()) == d.codeAt(d.cursor()) ? Button::B : Button::A));
    } else if (g.nav() == Nav::ModalEggPick) {
        const int slot = g.eggPick()->target, round = g.eggPick()->round;
        const int col = slot % kEggPickCols, row = slot / kEggPickCols;
        const bool second = round % 2 == 0 ? col / (kEggPickCols >> (round / 2 + 1)) % 2
                                           : row / (kEggPickRows >> (round / 2 + 1)) % 2;
        g.onButton(press(second ? Button::C : Button::A));
        g.onButton(press(Button::B));
    } else if (g.nav() == Nav::Chroma) {
        g.onButton(press(kSkins[g.chroma().plate()]));
    } else if (g.nav() == Nav::Isolation) {
        const Isolation& w = g.isolation();
        const int dx = w.dot() % kIsolationCols - w.head() % kIsolationCols;
        const int dy = w.dot() / kIsolationCols - w.head() / kIsolationCols;
        const int want = dx > 0 ? 0 : dx < 0 ? 2 : dy > 0 ? 1 : 3;
        const int turn = (want - w.dir() + 4) % 4;
        if (turn) g.onButton(press(turn == 3 ? Button::A : Button::C));
    }
    g.tick(t += kFxAnimMs);
}

bool decided(const Game& g) {
    switch (g.nav()) {
        case Nav::Stacker: return !g.stacker().running();
        case Nav::Fragger: return !g.fragger().running();
        case Nav::Decryption: return !g.decryption().running();
        case Nav::Isolation: return !g.isolation().running();
        case Nav::Chroma: return !g.chroma().running();
        case Nav::ModalEggPick: return g.eggPick()->resolved;
        case Nav::PortKnock: return !g.portKnock().running();
        default: return false;
    }
}

}  // namespace

// What a hatch board won is the egg's from the moment the verdict says so: it is in the next
// save, and B only leaves.
void test_a_hatch_verdict_is_kept_from_the_moment_it_shows() {
    for (const EggLineDef* line : ContentRegistry::embedded().allEggLines()) {
        MemSaveStore store;
        Game g(StartMode::Hatched, "paypup", &store);
        earnEveryLine(g);
        for (const char* id : {ach::kFirstBruteForce, ach::kWormWhisperer, ach::kNeverSeen})
            g.unlockAchievement(id);   // earned before, so only the clock asks for the save
        g.resetToHatch();
        const auto offered = g.operatorRecord().eggLines(g.content());
        while (offered[g.lineSelectScreen().row()] != line) tapA(g);
        tapB(g);
        skipHatchBrief(g);
        const uint32_t whole = g.petRecord().bootHatchRemainMs;
        uint32_t t = 0;
        for (int i = 0; i < 9000 && !decided(g); ++i) {
            CHECK(g.saveNow());
            playToWin(g, t);
        }
        CHECK(decided(g));
        g.tick(t += kSaveDebounceMs);

        const uint32_t left = g.petRecord().bootHatchRemainMs;
        const Game after(StartMode::FreshHatch, "paypup", &store);
        CHECK(after.petRecord().inEggPhase() && left < whole);
        CHECK(after.petRecord().bootHatchRemainMs == left);
        tapB(g);
        CHECK(g.petRecord().bootHatchRemainMs == left);
        CHECK(g.petRecord().hatched() == (left == 0));
    }
}

// The event log is the player's own history, so a restart hands back every row of it, in
// order.
void test_the_event_log_survives_a_restart() {
    MemSaveStore store;
    Game g(StartMode::Hatched, "paypup", &store);
    g.inventory().add("tortilla_chip", 3);
    g.model().setHunger(20);
    useItem(g, "tortilla_chip");
    uint32_t t = 0;
    g.model().setHunger(0);
    g.tick(t += kHeartbeatMs);
    g.tick(t += kLockoutDurationMs + 2 * kHeartbeatMs);
    CHECK(g.log().size() >= 2 && g.saveNow());

    const Game after(StartMode::FreshHatch, "paypup", &store);
    CHECK(after.log().size() == g.log().size());
    for (int i = 0; i < g.log().size(); ++i) {
        CHECK(after.log().at(i).type == g.log().at(i).type);
        CHECK(std::strcmp(after.log().at(i).text, g.log().at(i).text) == 0);
    }
}

// Bandwidth is not saved, so a restart fills the pool to the size the player bought.
void test_a_restart_fills_the_bandwidth_the_rig_holds() {
    MemSaveStore store;
    Game g(StartMode::Hatched, "paypup", &store);
    g.liveOperator().rig.level[kRigRowBandwidth] = 3;
    CHECK(g.rig().bandwidthMax() > kBandwidthMax && g.saveNow());
    const Game after(StartMode::FreshHatch, "paypup", &store);
    CHECK(after.bandwidth() == g.rig().bandwidthMax());
}

// The same boards on a cabinet pay the till and never the egg at home.
void test_a_cabinet_leaves_the_incubating_egg_alone() {
    for (const char* id : {"decryption", "clutch", "isolation", "chroma"}) {
        Game g{StartMode::Hatched, "cryptoshell"};
        CHECK(g.petRecord().inEggPhase());
        const uint32_t whole = g.petRecord().bootHatchRemainMs;
        CHECK(whole > 0 && arcadeGameIndexById(id) >= 0);
        uint32_t t = 0;
        g.startArcadeRun(arcadeGameIndexById(id), ArcadeDifficulty::Easy);
        for (int i = 0; i < 60 && !decided(g); ++i) playToWin(g, t);
        for (int i = 0; i < 9000 && !decided(g); ++i) {
            if (g.nav() == Nav::Decryption || g.nav() == Nav::ModalEggPick) playToWin(g, t);
            else g.tick(t += kFxAnimMs);
        }
        CHECK(decided(g));
        CHECK(g.petRecord().bootHatchRemainMs + t >= whole);   // no more than the time it took
    }
}

// An Ambig-USB is spent by the change it steers. Power lost in the cinematic leaves the pet
// as it was with the drive still in it, and the evolution comes round again.
void test_an_ambig_usb_is_not_lost_with_the_power() {
    MemSaveStore store;
    Game g(StartMode::Hatched, "phishlet", &store);
    g.livePet().usb = {UsbDevice::Ambig};
    g.forceEvolution();
    CHECK(g.nav() == Nav::ModalEvolve && g.saveNow());

    Game after(StartMode::FreshHatch, "paypup", &store);
    CHECK(after.petRecord().usb.holds(UsbDevice::Ambig));
    CHECK(std::strcmp(after.pet()->id, "phishlet") == 0);
    uint32_t t = 0;
    after.forceEvolution();
    advanceToReveal(after, t);
    tapB(after);
    CHECK(std::strcmp(after.pet()->id, "keyloggerhead") == 0);
    CHECK(after.petRecord().usb.empty());
}

// Travel sleep goes down on a save. One that keeps being refused gives the buttons back and says
// so, and any of them leaves; one that lands keeps the notice up until the device is off.
void test_travel_sleep_gives_up_on_a_save_that_will_not_land() {
    for (const Button leave : {Button::A, Button::B, Button::C}) {
        RefusingSaveStore store;
        Game g(StartMode::Hatched, "paypup", &store);
        const auto sayYes = [&g] {
            enterCfgTarget(g, CfgScreen::Travel);
            tapA(g);
            tapB(g);
        };
        sayYes();
        CHECK(g.saveForTravel() && g.deviceStatus().travelSleepRequested());
        store.refuse = true;
        for (int i = 1; i < kTravelSaveTries; ++i) {
            CHECK(!g.saveForTravel() && g.deviceStatus().travelSleepRequested());
        }
        CHECK(says(g, "GOING TO SLEEP...", Pal::INK));
        CHECK(!g.saveForTravel() && !g.deviceStatus().travelSleepRequested());
        CHECK(says(g, "STILL AWAKE - YOUR", Pal::WARN));
        g.onButton(press(leave));
        CHECK(g.cfgScreen() == CfgScreen::Device);
        CHECK(g.deviceStatus().travelSleepState() == TravelSleepState::Idle);
    }
    // One a Lockout covered is spent by coming back, and the next yes has all its tries again.
    RefusingSaveStore store;
    Game g(StartMode::Hatched, "paypup", &store);
    enterCfgTarget(g, CfgScreen::Travel);
    store.refuse = true;
    g.requestTravelSleep();
    for (int i = 0; i < kTravelSaveTries; ++i) g.saveForTravel();
    uint32_t t = 0;
    g.model().setHunger(0);
    g.tick(t += kHeartbeatMs);
    g.tick(t += kLockoutDurationMs);
    CHECK(g.nav() == Nav::Idle);
    enterCfgTarget(g, CfgScreen::Travel);
    CHECK(says(g, "YOUR PET WAITS WITH IT:", Pal::INK));
    g.requestTravelSleep();
    CHECK(!g.saveForTravel() && g.deviceStatus().travelSleepRequested());
}

// A fight that pays or costs closes its own verdict and is saved as it does, with nobody at the
// button; a PRACTISE bout, which does neither, stays up to be read.
void test_a_verdict_that_counts_does_not_wait_to_be_saved() {
    {
        MemSaveStore store;
        Game g(StartMode::Hatched, "bruinforce", &store);
        g.addCombatXp(600000);
        g.startSubAreaBoss(0, 0);
        CHECK(!g.exploreWalk().active);
        for (int round = 0; round < 9 && g.nav() == Nav::Combat; ++round) leaveFightToEnd(g);
        CHECK(g.operatorRecord().world.subCleared[0][0]);
        const Game after(StartMode::FreshHatch, "paypup", &store);
        CHECK(after.operatorRecord().world.subCleared[0][0]);
        CHECK(after.operatorRecord().bits == g.operatorRecord().bits);
    }
    {
        MemSaveStore store;
        Game g(StartMode::Hatched, "bruinforce", &store);
        g.liveOperator().world.sectorCleared[0] = true;
        enterSubmenuId(g, SubmenuId::Expl);
        explPickCategory(g, ExplCat::Arena);
        tapB(g);   // the bracket, on the own row
        tapB(g);
        const uint8_t field = g.tourneyRun()->alive;
        leaveFightToEnd(g);
        CHECK(g.nav() == Nav::Tourney);
        const Game after(StartMode::FreshHatch, "paypup", &store);
        CHECK(after.tourneyRun()->alive != field);
        CHECK(after.tourneyRun()->alive == g.tourneyRun()->alive);
    }
    Game g(StartMode::Hatched, "bruinforce");
    g.startDummyFight(Combat::Stakes::Safe);
    leaveFightToEnd(g);
    CHECK(g.nav() == Nav::Combat);
}

// A cabinet's run that has reached its verdict is paid even when hunger takes the screen
// before B does. One still being played is not.
void test_a_lockout_pays_a_cabinet_already_decided() {
    for (const char* id : {"stacker", "fragger", "clutch", "isolation", "chroma", "port_knock"}) {
        for (const bool finished : {true, false}) {
            Game g{StartMode::Hatched, "paypup"};
            const int row = arcadeGameIndexById(id);
            CHECK(row >= 0);
            uint32_t t = 0;
            g.startArcadeRun(row, ArcadeDifficulty::Easy);
            for (int i = 0; finished && i < 9000 && !decided(g); ++i) {
                if (g.nav() == Nav::ModalEggPick || g.nav() == Nav::PortKnock) tapB(g);
                g.tick(t += kFxAnimMs);
            }
            CHECK(decided(g) == finished);
            g.model().setHunger(0);
            g.tick(t += 1);
            CHECK(g.nav() == Nav::ModalLockout);
            CHECK(arcadeTally(g, row).plays == (finished ? 1 : 0));
        }
    }
}

// Whatever screen a wandering thumb has reached, a boot off the save made there saves the
// same bytes again: nothing is dropped, paid twice or charged twice by coming back.
void test_the_plug_can_be_pulled_anywhere() {
    uint32_t seen[2] = {0, 0};
    const char* const pets[] = {"paypup", "tadpoll", "malbear", "pingcub", "kalico"};
    for (uint32_t seed = 1; seed <= 6; ++seed) {
        MemSaveStore store;
        Game g(seed % 3 ? StartMode::Hatched : StartMode::FreshHatch, pets[seed % 5], &store,
               seed * 77);
        uint32_t rng = seed, t = 0;
        const auto roll = [&rng](int n) {
            lcgAdvance(rng);
            return static_cast<int>((rng >> 16) % static_cast<uint32_t>(n));
        };
        g.liveOperator().bits = 5000;
        for (const ItemDef* d : g.content().allItems()) {
            g.inventory().add(d->id, 2);
            g.liveOperator().shelves.collect(*d);
        }
        if (seed % 2) markEveryStoryRead(g);
        if (seed % 4 == 0) g.model().setHunger(1);
        Nav last = Nav::Idle;
        for (int i = 0; i < 500; ++i) {
            if (g.nav() == Nav::Idle && g.petRecord().hatched() && !g.exploreWalk().active) {
                if (roll(4) == 0) g.startExplore(roll(3), roll(4));
                else if (roll(40) == 0) g.forceEvolution();
            }
            if (g.nav() != last) {
                last = g.nav();
                seen[static_cast<int>(last) / 32] |= 1u << (static_cast<int>(last) % 32);
                CHECK(g.saveNow());
                const std::vector<uint8_t> before = store.bytes();
                Game after(StartMode::FreshHatch, "paypup", &store);
                CHECK(after.saveNow());
                if (store.bytes() != before)
                    std::printf("  screen %d, seed %u comes back different\n",
                                static_cast<int>(last), static_cast<unsigned>(seed));
                CHECK(store.bytes() == before);
            }
            const Button b = roll(5) == 0 ? Button::C : roll(2) ? Button::A : Button::B;
            if (roll(40) == 0) {
                g.onButton(chordAC());
                g.onButton(lift(Button::A));
                g.onButton(lift(Button::C));
            } else {
                g.onButton(press(b));
                g.onButton(lift(b));
            }
            g.tick(t += roll(20) == 0 ? 60000 : kHeartbeatMs);
        }
    }
    int screens = 0;
    for (const uint32_t half : seen)
        for (uint32_t bits = half; bits; bits &= bits - 1) ++screens;
    CHECK(screens >= 20);   // the thumb got about
}
