// test_crisis.cpp: native gates for what neglect costs and how the game says so: the
// Lockout's two ways out, the death and evolution screens, a botched MAINT process, the tip
// cards and the summary of an absence (game_crisis.cpp, game_onboard.cpp, game_maint.cpp).
#include "test_gates.h"

#include "core/model/dying_window.h"
#include "duel_pair.h"

using namespace mal;
using Nav = Game::Nav;
using Tip = Tip;

namespace {

void starve(Game& g, uint32_t& t) {
    g.model().setHunger(0);
    g.tick(t += kHeartbeatMs);
    CHECK(g.nav() == Nav::ModalLockout);
}

void emptyBag(Game& g) {
    for (const ItemDef* d : g.content().allItems())
        g.inventory().remove(d->id, g.inventory().count(d->id));
}

// Run the pet's recovery window out, onto the death screen.
void die(Game& g, uint32_t& t) {
    g.model().setCareMistakes(kCareDying);
    g.tick(t += kHeartbeatMs);
    g.tick(t += kCsfDyingGraceMs);
    CHECK(g.nav() == Nav::ModalCSF);
}

bool explainsTheMark(const Game& g) {
    for (const ProseRow& r : g.tipCardRows())
        if (std::strcmp(r.label, "THE ! MARK") == 0) return true;
    return false;
}

// A calm pet whose operator has met no card but the ones in `met`.
Game newcomer(std::initializer_list<Tip> met) {
    Game g{StartMode::Hatched};
    g.liveOperator().reveals.tipsSeen = {};
    for (const Tip t : met) g.markTipSeen(t);
    g.model().setHunger(100);
    g.model().setHappiness(100);
    g.model().setFragmentation(0);
    return g;
}

}  // namespace

void test_bits_only_end_a_lockout_they_cover() {
    Game g{StartMode::Hatched, "paypup"};
    uint32_t t = 0;
    g.liveOperator().bits = kLockoutBitsCost - 1;
    starve(g, t);
    tapA(g);
    tapB(g);
    CHECK(g.nav() == Nav::ModalLockout && g.petRecord().armed.lockoutActive);
    CHECK(g.operatorRecord().bits == kLockoutBitsCost - 1);
    // Paid off, it is owed a save whether or not anything else is.
    MemSaveStore store;
    Game p(StartMode::Hatched, "paypup", &store);
    p.liveOperator().bits = 2 * kLockoutBitsCost;
    uint32_t u = 0;
    for (int i = 0; i < 2; ++i) {
        starve(p, u);
        CHECK(p.saveNow());
        tapA(p);
        tapB(p);
        CHECK(!p.petRecord().armed.lockoutActive && p.saveSchedule().dirty());
        while (p.nav() != Nav::Idle) tapB(p);
    }
}

void test_the_lockout_screen_says_what_would_end_it() {
    Game g{StartMode::Hatched, "paypup"};
    uint32_t t = 0;
    g.liveOperator().bits = 0;
    starve(g, t);
    char pay[20];
    std::snprintf(pay, sizeof pay, "PAY %d BITS", kLockoutBitsCost);
    const auto inkOf = [&](Pal ink) { return finds(rendered(g), pay, palColor(ink)); };
    CHECK(inkOf(Pal::INK_DIM));
    g.liveOperator().bits = kLockoutBitsCost;
    CHECK(!inkOf(Pal::INK_DIM) && inkOf(Pal::INK));
    CHECK(shows(g, "FEED IT"));
    // The countdown rounds up, so it never reads zero with time still on it.
    g.tick(t += kHeartbeatMs);
    CHECK(finds(rendered(g), "02:00", palColor(Pal::PAPER)));

    emptyBag(g);
    CHECK(shows(g, "NO FOOD - FIND IN EXPL"));
    g.inventory().add("dyno_nuggets", 1);
    g.model().setCareMistakes(kCareDying);
    g.tick(t += kHeartbeatMs);
    CHECK(shows(g, "FEED - WON'T SAVE IT"));
    g.inventory().add("yubi_cookie", 1);
    CHECK(shows(g, "FEED THE YUBI-COOKIE"));
}

void test_a_flawless_daemon_took_no_error() {
    for (const int errors : {0, 1}) {
        Game g{StartMode::Hatched, "malbear"};
        g.model().setCareMistakes(errors);
        g.forceEvolution();
        uint32_t t = 0;
        advanceToReveal(g, t);
        tapB(g);
        CHECK(g.pet()->stage == Stage::Daemon);
        CHECK(earned(g, ach::kFlawlessRun) == (errors == 0));
    }
}

// The cinematic keeps its secret until the reveal, which names the path and what it opened.
void test_a_reveal_holds_then_says_what_changed() {
    struct Case { int errors; const char* path; };
    for (const Case c : {Case{0, "GOOD PATH - 0 ERRORS"}, Case{1, "GOOD PATH - 1 ERROR"},
                         Case{kCareGoodMax + 1, "BAD PATH - 3 ERRORS"}}) {
        Game g{StartMode::Hatched, "paypup"};
        g.model().setCareMistakes(c.errors);
        g.forceEvolution();
        CHECK(shows(g, "EVOLVING") && !shows(g, "CONTINUE"));
        const Framebuffer hold = rendered(g);
        CHECK(hold.get(kActiveW / 2, 45) != palColor(Pal::ACCENT));   // the pet, not the flash
        uint32_t t = 0;
        advanceToReveal(g, t);
        CHECK(shows(g, "CONTINUE") && shows(g, c.path));
        CHECK(!shows(g, "1 ERRORS"));
        const int gained =
            MoveLoadout::slotsForStage(Stage::Script) - MoveLoadout::slotsForStage(Stage::Process);
        char slot[40];
        std::snprintf(slot, sizeof slot, "+%d MOVE SLOT%s - SEE MODS", gained,
                      gained == 1 ? "" : "S");
        CHECK(gained > 0 && shows(g, slot));
    }
}

// The second pet a device loses crashes out as slowly as the first.
void test_each_death_plays_its_crash() {
    Game g{StartMode::Hatched, "paypup"};
    uint32_t t = 0;
    for (int life = 0; life < 2; ++life) {
        die(g, t);
        CHECK(shows(g, "SYSTEM HALTING"));
        tapB(g);
        CHECK(g.nav() == Nav::ModalCSF);
        for (int i = 0; i < kCsfHoldBeats; ++i) g.tick(t += kHeartbeatMs);
        CHECK(shows(g, "ACKNOWLEDGE"));
        tapB(g);
        CHECK(g.nav() != Nav::ModalCSF && g.recordCount() == life + 1);
        g.livePet().creature = g.content().creature("paypup");
        g.livePet().line = nullptr;
        while (g.nav() != Nav::Idle) {
            if (g.nav() == Nav::ModalLineSelect) tapB(g);
            else if (g.nav() == Nav::Decryption) settleDecryption(g);
            else tapB(g);
        }
        g.livePet().creature = g.content().creature("paypup");
    }
}

// A banner that waits for a press waits for one on the screen it is drawn on: a crisis over
// the home screen takes its own presses, and the banner is still there after it.
void test_a_held_banner_takes_no_press_it_is_not_under() {
    Game g{StartMode::Hatched, "paypup"};
    uint32_t t = 0;
    g.unlockAchievement(ach::kHashCollision);
    for (int i = 0; i < 40 && !g.achBannerHeld(); ++i) g.tick(t += kHeartbeatMs);
    CHECK(g.achBannerHeld());
    g.liveOperator().bits = kLockoutBitsCost;
    starve(g, t);
    tapA(g);
    tapB(g);
    CHECK(!g.petRecord().armed.lockoutActive && g.achBannerHeld());
}

// Between a pet that died and the egg chosen next there is no pet: nothing fails, nothing
// replicates, though the old pet's errors are still on the empty record.
void test_nobody_out_is_nobody_failing() {
    Game g{StartMode::Hatched, "nodeatode"};
    uint32_t t = 0;
    CHECK(g.idleCompanionCount() == 1);
    g.unlockAchievement(ach::kDeepWebDepth8);
    die(g, t);
    for (int i = 0; i < kCsfHoldBeats; ++i) g.tick(t += kHeartbeatMs);
    tapB(g);
    CHECK(g.nav() == Nav::ModalLineSelect && !g.pet());
    CHECK(g.petRecord().failingLeftMs() < 0 && g.idleCompanionCount() == 0);
}

// Set aside for an egg not chosen yet, the save holds no pet, and a boot asks again.
void test_a_vacated_save_comes_back_to_the_egg_line() {
    MemSaveStore store;
    {
        Game g(StartMode::Hatched, "paypup", &store);
        earnEveryLine(g);
        enterArchNewEgg(g);
        CHECK(g.nav() == Nav::ModalLineSelect && g.saveNow());
    }
    Game g(StartMode::Hatched, "paypup", &store);
    CHECK(g.nav() == Nav::ModalLineSelect && !g.pet() && g.rackCount() == 1);
    tapC(g);                                      // back out to the pet on the shelf
    CHECK(g.nav() == Nav::Submenu && carouselSlots()[g.cursor()].id == SubmenuId::Arch);
}

void test_a_botched_process_costs_and_says_so() {
    MemSaveStore store;
    Game g(StartMode::Hatched, "nodeatode", &store);
    g.model().setFragmentation(kFragCriticalMin);
    CHECK(g.saveNow() && !g.saveSchedule().dirty());
    g.forceDefragFailure();
    CHECK(g.saveSchedule().dirty());
    CHECK(logged(g, "FAILED DEFRAG") && logged(g, "REPLICATION GHOST"));
    CHECK(g.model().fragmentation() == kFragCriticalMin + kMaintFailPenalty);
    CHECK(g.saveNow());
    g.forceDefragSuccess();                          // and a clean one is as much news
    CHECK(g.saveSchedule().dirty());
    g.model().setFragmentation(kFragCriticalMin);
    // One phantom at a time: a second botch on the same disk is only a botch.
    const int before = g.log().size();
    g.forceDefragFailure();
    CHECK(g.log().size() == before + 1 && std::strcmp(g.log().at(0).text, "FAILED DEFRAG") == 0);
}

// An AV scan asks for no Bits, and one that fails leaves its mark and its line.
void test_a_scan_is_free() {
    bool failed = false;
    for (uint32_t seed = 1; seed < 60 && !failed; ++seed) {
        Game g{StartMode::Hatched, "nodeatode"};
        g.seedRng(seed * 7919u);
        g.liveOperator().bits = 0;
        g.model().setGhost(true);
        g.model().setFragmentation(60);
        enterSlot(g, SubmenuId::Maint);
        tapA(g);                                     // DEFRAG -> AV SCAN
        tapB(g);
        tapB(g);
        CHECK(g.nav() == Nav::Process);
        uint32_t t = 0;
        for (int i = 0; i <= kProcessBeats; ++i) g.tick(t += kHeartbeatMs);
        if (!g.model().hasGhost()) continue;
        failed = true;
        CHECK(g.model().fragmentation() == 60 + kMaintFailPenalty);
        CHECK(g.model().careMistakes() == 1 && logged(g, "FAILED AV SCAN"));
        CHECK(g.maintRun() && g.maintRun()->fragRemoved == 0);
    }
    CHECK(failed);
}

// A played scan reports what came off the disk, not what its blocks were worth, and one
// quit with a single course up is no breach.
void test_a_played_scan_says_what_it_took() {
    Game g{StartMode::Hatched, "paypup"};
    g.model().setGhost(true);                        // work for a scan on a near-clean disk
    g.model().setFragmentation(1);
    startPlayedMaint(g, MaintKind::Av, ArcadeGameKind::Stacker);
    tapB(g);
    CHECK(g.stacker().running() && g.stacker().row() == 1);
    tapC(g);
    CHECK(g.nav() == Nav::Process && g.maintRun()->fragRemoved == 1);
    CHECK(shows(g, "PARTIAL SCAN  -1 FRAG") && g.model().hasGhost());
    CHECK(!earned(g, ach::kStackOverflow));
    tapB(g);
    startPlayedMaint(g, MaintKind::Av, ArcadeGameKind::Stacker);
    tapB(g);
    tapC(g);
    CHECK(shows(g, "SCAN CUT SHORT.  NO CHANGE."));
}

// A scan won on the board is a full one: it cleans the ghost and says so, and pays no Bits.
void test_a_scan_won_by_hand_is_a_full_scan() {
    Game g{StartMode::Hatched, "paypup"};
    g.model().setGhost(true);
    g.model().setFragmentation(60);
    startPlayedMaint(g, MaintKind::Av, ArcadeGameKind::Stacker);
    CHECK(playStackerBoard(g, [&](int k) { return stackerHoldLine(g.stacker(), k); }));
    if (g.nav() == Nav::Stacker) tapB(g);
    CHECK(g.nav() == Nav::Process && g.maintRun()->success);
    CHECK(!g.model().hasGhost() && g.model().fragmentation() == 60 - kAvReduction);
    CHECK(g.maintRun()->bitsEarned == 0);
}

// "THE ! MARK" leads the first care card and no other card, and never where no "!" is drawn.
void test_the_mark_is_explained_once_and_only_where_it_shows() {
    const auto cardFor = [](std::initializer_list<Tip> met, bool alerts, int errors) {
        Game g = newcomer(met);
        if (!alerts) g.setCareAlerts(false);
        g.model().setCareMistakes(errors);
        if (!errors) g.model().setFragmentation(kFragCautionMin);
        tapA(g);
        CHECK(g.nav() == Nav::TipCard);
        return explainsTheMark(g);
    };
    CHECK(cardFor({}, true, 0));
    CHECK(!cardFor({}, false, 0));
    CHECK(!cardFor({}, true, 1));                    // an error's card is not a care card
    CHECK(!cardFor({Tip::CareFed}, true, 0));
    CHECK(!cardFor({Tip::CareHappy}, true, 0));
}

void test_a_card_for_each_need_that_is_there() {
    const auto summons = [](Game& g) {
        tapA(g);
        return g.nav() == Nav::TipCard ? std::optional<Tip>(g.tipCardScreen().tip()) : std::nullopt;
    };
    Game ghost = newcomer({});                       // a ghost on a clean disk is MAINT's too
    ghost.model().setGhost(true);
    CHECK(summons(ghost) == Tip::CareFrag);
    Game lost = newcomer({Tip::FirstError});         // past the line, "one more" is no advice
    lost.model().setCareMistakes(kCareDying);
    CHECK(!summons(lost));
    Game bored = newcomer({});
    bored.model().setHappiness(0);
    CHECK(summons(bored) == Tip::CareHappy && explainsTheMark(bored));
    Game found = newcomer({});
    found.inventory().add("decryptogram", 1);
    CHECK(summons(found) == Tip::FirstCache);

    MemSaveStore store;
    Game g(StartMode::Hatched, "paypup", &store);
    g.liveOperator().reveals.tipsSeen = {};
    CHECK(g.saveNow() && !g.saveSchedule().dirty());
    g.markTipSeen(Tip::FirstWalk);
    CHECK(g.saveSchedule().dirty());
}

// The summary is for a player coming back to a pet at rest: not over a crisis, not over the
// operator's own side, and not twice.
void test_the_summary_waits_its_turn() {
    const auto absent = [](uint32_t& t) {
        Game g{StartMode::Hatched, "paypup"};
        g.enableAwayDigest();
        starve(g, t);
        g.tick(t += kLockoutDurationMs);
        CHECK(g.nav() == Nav::Idle && !g.awayRows().empty());
        return g;
    };
    for (const Button out : {Button::B, Button::C}) {
        uint32_t t = 0;
        Game g = absent(t);
        g.tick(t += kAwayDigestMs);
        tapA(g);
        CHECK(g.nav() == Nav::AwayDigest);
        CHECK(shows(g, fmt("%u:%02u AWAY (DEVICE ON)", t / 3600000u, t / 60000u % 60u).c_str()));
        const Framebuffer fb = rendered(g);
        CHECK(titled(fb, "WHILE YOU WERE AWAY") && hints(g, "B CONTINUE", Pal::INK));
        int last = 0;
        for (const AwayRow& r : g.awayRows()) {
            int y = 0;
            CHECK(finds(fb, r.label, palColor(Pal::INK), nullptr, &y) && y > last + kFontH);
            CHECK(onRow(fb, r.value, r.tone == AwayRowTone::Cost ? Pal::WARN : Pal::INK_DIM, y));
            last = y;
        }
        g.onButton(press(out));
        g.onButton(lift(out));
        CHECK(g.nav() == Nav::Idle && g.awayRows().empty());
    }
    {
        uint32_t t = 0;                              // a Lockout is up: the press answers it
        Game g = absent(t);
        g.tick(t += kAwayDigestMs);
        starve(g, t);
        tapA(g);
        CHECK(g.nav() == Nav::ModalLockout);
    }
    {
        uint32_t t = 0;                              // failing: the summary keeps
        Game g = absent(t);
        g.tick(t += kAwayDigestMs - kLockoutDurationMs);
        g.model().setCareMistakes(kCareDying);
        g.tick(t += kLockoutDurationMs);
        tapA(g);
        CHECK(g.nav() == Nav::Cursor && !g.awayRows().empty());
    }
    {
        uint32_t t = 0;
        Game g{StartMode::Hatched, "paypup"};
        g.enableAwayDigest();
        g.onButton(chordAC());
        CHECK(g.face() == Game::Face::Hacker);
        starve(g, t);
        g.tick(t += kLockoutDurationMs);
        g.tick(t += kAwayDigestMs);
        if (g.face() == Game::Face::Hacker) {
            tapA(g);
            CHECK(g.nav() != Nav::AwayDigest);
        }
    }
}

// Everything that can happen while nobody is there has its row, and what cost the pet
// something is inked as a warning.
void test_the_summary_has_a_row_for_everything() {
    AwayTally t;
    CHECK(AwayDigestScreen::rows(t, 0).empty());
    t.hungry = 3; t.missed = 2; t.errors = 1; t.won = 9; t.lost = 4; t.caches = 5;
    const ContentRegistry reg = ContentRegistry::embedded();
    t.hatched = reg.creature("tadpoll");
    t.evolved = reg.creature("paypup");
    const struct { const char* label; std::string value; AwayRowTone tone; } want[] = {
        {"HATCHED INTO", t.hatched->displayName, AwayRowTone::Plain},
        {"EVOLVED INTO", t.evolved->displayName, AwayRowTone::Plain},
        {"WENT HUNGRY", "3X", AwayRowTone::Cost},
        {"LOCKOUTS MISSED", "2", AwayRowTone::Cost},
        {"ERRORS", "+1, NOW 6", AwayRowTone::Cost},
        {"FIGHTS WON", "9", AwayRowTone::Plain},
        {"FIGHTS LOST", "4", AwayRowTone::Plain},
        {"CACHES FOUND", "5", AwayRowTone::Plain},
    };
    const std::vector<AwayRow> rows = AwayDigestScreen::rows(t, 6);
    CHECK(rows.size() == std::size(want));
    for (std::size_t i = 0; i < rows.size() && i < std::size(want); ++i)
        CHECK(want[i].value == rows[i].value && std::strcmp(rows[i].label, want[i].label) == 0 &&
              rows[i].tone == want[i].tone);
}

void test_a_spent_cookie_saves_nothing() {
    Game g{StartMode::Hatched, "paypup"};
    g.inventory().add("yubi_cookie", 1);
    g.model().setCareMistakes(kCareDying);
    g.tick(kHeartbeatMs);
    CHECK(g.yubiWouldSave());
    g.livePet().grants.yubiSpent = true;
    CHECK(!g.yubiReady() && !g.yubiWouldSave());
}

void test_the_recovery_window_forgets_once_and_rings_in_time() {
    // Back from a save part-spent, then pulled clear before a tick at 5/5: all of it is back.
    DyingWindow w;
    w.elapsedMs = 5000;
    CHECK(w.tick(false, 100).saveNow && w.leftMs() == kCsfDyingGraceMs);
    CHECK(!w.tick(false, 200).saveNow);
    // The tick that ends the window is the death's to sound, not another warning.
    CHECK(w.tick(true, 300).alert);
    const DyingWindow::Step last = w.tick(true, 300 + kCsfDyingGraceMs);
    CHECK(last.expired && !last.alert);
}

void test_happiness_keeps_its_part_minute() {
    PetModel m;
    m.setHappiness(50);
    const uint32_t step = kHappinessMinutesPerPoint * 60u * 1000u;
    m.tick(step + step / 2);
    m.tick(step / 2);
    CHECK(m.happiness() == 48);
}
