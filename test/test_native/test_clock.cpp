// test_clock.cpp: native gates for what time does with nobody pressing anything (Game::tick):
// which screens close by themselves, which clocks an egg is spared, how long a process bar
// and a meal stay up, and when the device is asked to draw fast.
//
// One slice of the native suite; see test_gates.h for the shared fixtures and test_main.cpp
// for the roster that runs these.
#include "test_gates.h"

#include "core/render/canvas.h"
#include "core/render/palette.h"
#include "core/ui/modals.h"

// --- Gate: an egg does not tire, and does none of its line's tricks before it hatches ---
void test_an_egg_rests() {
    for (const EggLineDef* line : ContentRegistry::embedded().allEggLines()) {
        Game g{StartMode::Hatched, line->eggCreatureId};
        CHECK(g.petRecord().bootHatchRemainMs == kBootHatchMs);
        const int hunger = g.model().hunger();
        g.livePet().usb.hold = true;
        bool played = false;
        uint32_t t = 0;
        for (int i = 0; i < 3000; ++i) {
            g.livePet().bootHatchRemainMs = kBootHatchMs;      // held in its shell
            g.tick(t += kHeartbeatMs * 40);
            const HomeHabitat& h = g.home();
            played = played || h.camo().level() > 0 ||
                     h.disguise().stage() != DisguiseStage::Rest ||
                     h.fork().stage() != ForkStage::Rest || h.feeding().active() ||
                     h.lure().active();
        }
        CHECK(g.petRecord().inEggPhase() && !played);
        CHECK(g.model().hunger() == hunger);
    }
}

// --- Gate: a gesture waits until the pet is on screen to make it ---
void test_a_gesture_waits_for_the_habitat() {
    const struct { bool hacker; Nav nav; bool plays; } kWhere[] = {
        {false, Nav::Idle, true}, {false, Nav::Cursor, true}, {true, Nav::Idle, false}};
    for (const auto& w : kWhere) {
        Game g{StartMode::Hatched};
        uint32_t t = 0;
        g.tick(t += kHeartbeatMs);
        if (w.hacker) g.onButton(chordAC());
        if (w.nav == Nav::Cursor) tapA(g);
        CHECK(g.nav() == w.nav);
        g.playEmote(Emote::None);
        g.cueEmote(Emote::Sparkle);
        g.tick(t += kHeartbeatMs);
        CHECK((g.home().playingEmote() == Emote::Sparkle) == w.plays);
    }
}

// --- Gate: a meal and a MAINT process each hold the screen for their whole length ---
void test_meals_and_processes_hold_their_screen() {
    Game g{StartMode::Hatched};
    g.model().setHunger(40);
    g.inventory().add("ramen", 2);
    useItem(g, "ramen");
    CHECK(g.nav() == Nav::ModalFeeding);
    uint32_t t = 0;
    for (int i = 0; i < feedingHoldBeats() - 1; ++i) g.tick(t += kHeartbeatMs);
    CHECK(g.nav() == Nav::ModalFeeding);
    g.tick(t += kHeartbeatMs);
    CHECK(g.nav() != Nav::ModalFeeding);
}

// --- Gate: an idle menu closes, but never under a Lockout or a device going down ---
void test_what_keeps_an_idle_menu_open() {
    // A B whose release was lost is not a reason: it would pin the menu open for good.
    enum Held { Nothing, Lockout, HeldB, Travel };
    for (const Held held : {Nothing, Lockout, HeldB, Travel}) {
        Game g{StartMode::Hatched};
        uint32_t t = 0;
        g.tick(t += kHeartbeatMs);
        if (held == Lockout) {
            g.model().setHunger(0);
            g.tick(t += kHeartbeatMs);
            tapB(g);                                  // Feed: the ITEMS list
        } else {
            enterSlot(g, SubmenuId::Mods);
            tapA(g);
            tapB(g);                                  // the hub's second row, MOVES
            g.livePet().moves = MoveLoadout{};        // an empty slot has no sheet to hold for
        }
        CHECK(g.nav() == Nav::Submenu);
        if (held == HeldB) g.onButton(press(Button::B));
        if (held == Travel) g.requestTravelSleep();
        const Nav up = g.nav();
        g.tick(t += kAutoDefocusMs + kHeartbeatMs);
        CHECK((g.nav() == up) == (held == Lockout || held == Travel));
    }
}

// --- Gate: a Lockout does not nag an owner who is already choosing the food ---
void test_no_reminder_while_answering_a_lockout() {
    for (const bool answering : {false, true}) {
        Game g{StartMode::Hatched};
        RecordingSound snd;
        g.setSoundOut(&snd);
        g.setSoundMode(SoundMode::All);
        g.model().setHunger(0);
        uint32_t t = 0;
        g.tick(t += kHeartbeatMs);
        if (answering) tapB(g);
        snd.cues.clear();
        g.tick(t += kLockoutDurationMs - kLockoutReminderMs);
        CHECK(snd.count(Sound::Lockout) == (answering ? 0 : 1));
        // Back on the modal without having fed it, the reminder is due again.
        if (answering) {
            tapC(g);
            CHECK(g.nav() == Nav::ModalLockout);
            g.tick(t += kHeartbeatMs);
            CHECK(snd.count(Sound::Lockout) == 1);
        }
    }
}

// --- Gate: the device is asked for fast frames exactly while something moves fast ---
void test_fast_frames_only_while_a_fast_clock_runs() {
    Game g{StartMode::Hatched};
    uint32_t t = 5000;
    g.tick(t);
    g.tick(t += kHeartbeatMs);
    CHECK(!g.highFrameRate());
    g.startDummyFight(Combat::Stakes::Safe);
    g.tick(t += 1);
    CHECK(g.highFrameRate());
    // Between steps it is still fast, and asks for no repaint.
    g.tick(t += kCombatAnimMs);
    CHECK(!g.tick(t + 1) && g.highFrameRate());
}

// --- Gate: a dissolve starts from its first frame, however long the device had been idle ---
void test_a_sweep_starts_at_its_first_frame() {
    // The same bite, on a device that waited a minute for it and one that just woke.
    Game waited{StartMode::Hatched}, woke{StartMode::Hatched};
    const uint32_t late = 60000, soon = kHeartbeatMs;
    waited.tick(late);
    woke.tick(soon);
    for (Game* g : {&waited, &woke}) {
        g->model().setHunger(40);
        g->inventory().add("ramen", 1);
        useItem(*g, "ramen");
    }
    waited.tick(late + 1);
    CHECK(!waited.tick(late + 2));                    // nothing moved: no repaint asked for
    woke.tick(soon + 1);
    Framebuffer a(kActiveW, kActiveH), b(kActiveW, kActiveH);
    for (uint32_t at = 0; at < 10 * kFxAnimMs; at += kFxAnimMs) {
        waited.render(a);
        woke.render(b);
        CHECK(fbEqual(a, b));
        waited.tick(late + at + kFxAnimMs);
        woke.tick(soon + at + kFxAnimMs);
    }
}

// --- Gate: counters that pay an achievement are swept twice a second, not every tick ---
void test_achievement_sweep_keeps_its_interval() {
    Game g{StartMode::Hatched};
    g.tick(1000);
    g.liveOperator().petsRaised = 100;
    const auto earned = [&g] {
        return g.operatorRecord().reveals.achEarned.size();
    };
    const int before = earned();
    g.tick(1000 + kAchSweepIntervalMs - 1);
    CHECK(earned() == before);
    g.tick(1000 + kAchSweepIntervalMs);
    CHECK(earned() > before);
}

// --- Gate: a new game starts in its own theme, not the last one drawn ---
void test_a_new_game_states_its_theme() {
    const int was = palThemeIndex();
    palThemeIndex() = 1;
    const Game g{StartMode::Hatched};
    CHECK(palThemeIndex() == g.settingsRecord().theme);
    palThemeIndex() = was;
}

// --- Gate: the pet on the shelf is still saved while the next egg's line is being chosen ---
void test_autosave_with_no_pet_out() {
    MemSaveStore store;
    Game g(StartMode::Hatched, "paypup", &store);
    g.unlockAchievement(ach::kDeepWebDepth8);
    enterArchNewEgg(g);
    CHECK(g.nav() == Nav::ModalLineSelect && !g.pet());
    g.liveOperator().bits = 4321;
    g.tick(1000);
    g.tick(1000 + kSaveAutosaveMs);
    CHECK(Game(StartMode::Hatched, "tadpoll", &store).operatorRecord().bits == 4321);
}

// --- Gate: a pet too fragmented to walk stops, and the walk says why ---
void test_a_fragmented_walk_says_why_it_stopped() {
    Game g{StartMode::Hatched};
    enterWalk(g);
    g.model().setFragmentation(kBattleFatigueAutoPauseFrag);
    uint32_t t = 0;
    for (int i = 0; i < 2 * kWalkAutoStepBeats; ++i) g.tick(t += kHeartbeatMs);
    CHECK(std::strstr(g.exploreWalk().flavor, "TOO FRAGMENTED"));
}

// --- Gate: a flag lockout that has run out leaves the record ---
void test_flag_lockouts_lapse() {
    Game g{StartMode::Hatched};
    g.tick(1000);
    g.liveOperator().cant.lockFlag(7, 500, g.lifetimeUptimeMs());
    g.tick(1400);
    CHECK(g.operatorRecord().cant.flagLocks.size() == 1);
    g.tick(1600);
    CHECK(g.operatorRecord().cant.flagLocks.empty());
}

// Every roll there is, 0 to 99, lands on the right side of the line.
void test_a_percent_roll_is_as_likely_as_it_says() {
    bool seen[100] = {};
    for (uint32_t seed = 1; seed <= 5000; ++seed) {
        uint32_t s = seed;
        const int roll = static_cast<int>((lcgAdvance(s) >> 16) % 100);
        seen[roll] = true;
        for (const int pct : {0, 1, roll, roll + 1, 100}) {
            uint32_t r = seed;
            CHECK(rollsPct(r, pct) == (roll < pct));
            CHECK(r == s);
        }
    }
    for (const bool roll : seen) CHECK(roll);
}
