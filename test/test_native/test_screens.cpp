// test_screens.cpp: native gates for what each screen asks of the clocks around it
// (game_screens.cpp): how long it is left alone, whether the egg under it keeps counting,
// what the chord opens there, and whether a flag chaser may cut in.
//
// One slice of the native suite; see test_gates.h for the shared fixtures and test_main.cpp
// for the roster that runs these.
#include "duel_pair.h"

#include <functional>

namespace {

using Open = std::function<void(Game&)>;
struct Screen {
    Nav nav;
    Open open;
};

// Lets go of A: the shared walk helpers leave it down, and a held A steps a list for ever.
void handsOff(Game& g) { g.onButton(lift(Button::A)); }

// `s`, opened on a fresh device at t = 0 and left alone.
void opened(const Screen& s, const std::function<void(Game&)>& then) {
    Game g{StartMode::Hatched};
    s.open(g);
    handsOff(g);
    CHECK(g.nav() == s.nav);
    then(g);
}

void quiet(Game& g, uint32_t ms) {
    for (uint32_t t = kHeartbeatMs; t <= ms; t += kHeartbeatMs) g.tick(t);
}

void giveAndUse(Game& g, const char* id) {
    g.livePet().level = 2;
    g.livePet().statPoints[1] = 2;
    g.inventory().add(id, 1);
    useItem(g, id);
}

void openExplCategory(Game& g, ExplCat cat) {
    for (int a = 0; a < kExplSectors; ++a) g.liveOperator().world.sectorCleared[a] = true;
    markEveryStoryRead(g);
    enterSubmenuId(g, SubmenuId::Expl);
    explPickCategory(g, cat);
    g.onButton(press(Button::B));
}

// Lays an egg of the line `id`, straight onto the board that comes with it.
void layEgg(Game& g, const char* id) {
    earnEveryLine(g);
    g.resetToHatch();
    const auto offered = g.operatorRecord().eggLines(g.content());
    const int lines = static_cast<int>(offered.size());
    for (int i = 0; i < lines; ++i) {
        if (std::strcmp(offered[g.lineSelectScreen().row()]->id, id) == 0) break;
        tapA(g);
    }
    tapB(g);
    skipHatchBrief(g);
}

Screen board(Nav nav, const char* line) {
    return {nav, [line](Game& g) { layEgg(g, line); }};
}

const Screen kHatchBoards[] = {
    board(Nav::Decryption, "ransomware"),
    board(Nav::ModalEggPick, "phishing"),
    board(Nav::Isolation, "worm"),
    board(Nav::Chroma, "metamorphic"),
};

const Screen kEggChoice = {Nav::ModalLineSelect, [](Game& g) {
    earnEveryLine(g);
    g.resetToHatch();
}};

}  // namespace

// --- Gate: a picker or a notice left alone gives the habitat back ---
void test_screens_pickers_and_notices_put_themselves_away() {
    const Screen screens[] = {
        {Nav::RollbackPicker, [](Game& g) { giveAndUse(g, "rollback"); }},
        {Nav::RepartitionPicker, [](Game& g) { giveAndUse(g, "repartition"); }},
        {Nav::WarpPicker, [](Game& g) {
             enterWalk(g);
             g.inventory().add("safe_mode_key", 1);
             g.onButton(chordAC());
             tapA(g);
             tapB(g);
         }},
        {Nav::GearPrep, [](Game& g) {
             for (int a = 0; a < kExplSectors; ++a) g.liveOperator().world.sectorCleared[a] = true;
             g.inventory().add("backdoor_bell", 1);
             g.enterEndlessZone(kDeepWebZone);
         }},
        {Nav::TipCard, [](Game& g) {
             g.liveOperator().reveals.tipsSeen = {};
             g.model().setFragmentation(kFragCautionMin);
             tapA(g);
         }},
    };
    for (const Screen& s : screens)
        opened(s, [&](Game& g) {
            quiet(g, kAutoDefocusMs - kHeartbeatMs);
            CHECK(g.nav() == s.nav);
            g.tick(kAutoDefocusMs);
            CHECK(g.nav() == Nav::Idle);
        });
}

// --- Gate: a screen that is read, played or decided on waits for its operator ---
void test_screens_that_are_read_wait() {
    std::vector<Screen> screens = {
        kEggChoice,
        {Nav::ExploreControl, [](Game& g) { enterWalk(g); g.onButton(chordAC()); }},
        {Nav::Tourney, [](Game& g) { openExplCategory(g, ExplCat::Arena); }},
        {Nav::StoryArchive, [](Game& g) { openExplCategory(g, ExplCat::Chapters); }},
        {Nav::BulkYield, [](Game& g) {
             g.inventory().add("sealed_cache_common", 200);
             bulkOpenCaches(g, "sealed_cache_common");
         }},
        {Nav::Cryptogram, [](Game& g) {
             g.inventory().add("decryptogram", 1);
             enterHackerSlot(g, HackerSlotId::Vault);
             g.onButton(press(Button::B));
         }},
    };
    screens.insert(screens.end(), std::begin(kHatchBoards), std::end(kHatchBoards));
    for (const Screen& s : screens)
        opened(s, [&](Game& g) {
            // A board is left on its RULES page, so nothing ends the run meanwhile.
            if (g.petRecord().inEggPhase()) g.onButton(chordAC());
            quiet(g, 2 * kAutoDefocusMs);
            CHECK(g.nav() == s.nav);
        });
}

// --- Gate: a shop met on an unwatched walk stays its whole ten seconds ---
void test_screens_an_unwatched_shop_stays_open() {
    for (const Nav shop : {Nav::Shop, Nav::ModShop}) {
        Game g{StartMode::Hatched};
        enterWalk(g);
        handsOff(g);
        uint32_t t = 0;
        for (int i = 0; i < 100000 && g.nav() != shop; ++i) {
            g.model().setFragmentation(0);
            g.model().setHunger(100);
            g.tick(t += kHeartbeatMs);
        }
        CHECK(g.nav() == shop);
        for (int i = 1; i < kExploreDecisionHoldBeats; ++i) g.tick(t += kHeartbeatMs);
        CHECK(g.nav() == shop);
        g.tick(t += kHeartbeatMs);
        CHECK(g.nav() != shop);
    }
}

// --- Gate: every hatch board explains itself, holds the egg's clock where the run is played
// against it, and is not cut into ---
void test_screens_hatch_boards_keep_the_device() {
    for (const Screen& s : kHatchBoards)
        opened(s, [&](Game& g) {
            CHECK(static_cast<const LinkHost&>(g).duelRoom() == DuelRoom::Waits);
            CHECK(!g.gameBriefOpen());
            g.onButton(chordAC());
            CHECK(g.gameBriefOpen() && g.nav() == s.nav);
            const uint32_t left = g.petRecord().bootHatchRemainMs;
            quiet(g, 4 * kHeartbeatMs);
            // The Clutch is no race against the clock, so its egg goes on incubating.
            CHECK((g.petRecord().bootHatchRemainMs == left) == (s.nav != Nav::ModalEggPick));
        });
    opened(kEggChoice, [](Game& g) {
        CHECK(static_cast<const LinkHost&>(g).duelRoom() == DuelRoom::Waits);
    });
}

// --- Gate: a shell cracked with seconds left on it still opens frame by frame ---
void test_screens_the_hatch_plays_through() {
    Game g;
    pickFirstEggLine(g);
    g.tick(1000);
    g.livePet().bootHatchRemainMs = kHeartbeatMs;
    g.onButton(chordAC());
    CHECK(g.nav() == Nav::ModalHatchReveal);
    CHECK(static_cast<const LinkHost&>(g).duelRoom() == DuelRoom::Waits);
    uint32_t t = 1000;
    for (int frame = 1; frame < 4; ++frame) {
        g.tick(t += kHeartbeatMs);
        CHECK(g.nav() == Nav::ModalHatchReveal && g.hatchRevealFrame() == frame);
    }
}

// --- Gate: a screen a walk event moves on to gets its whole hold ---
void test_screens_each_walk_screen_starts_its_own_hold() {
    Game g{StartMode::Hatched};
    enterWalk(g);
    g.startShiboleet();
    uint32_t t = 0;
    while (g.nav() == Nav::ShiboleetHail) g.tick(t += kHeartbeatMs);
    const Nav next = g.nav();                        // the question, or a verdict without one
    CHECK(next == Nav::Shiboleet || next == Nav::ShiboleetVerdict);
    const int hold = next == Nav::Shiboleet ? kShiboleetReplyHoldBeats : kShiboleetVerdictHoldBeats;
    for (int i = 1; i < hold; ++i) g.tick(t += kHeartbeatMs);
    CHECK(g.nav() == next);
    g.tick(t += kHeartbeatMs);
    CHECK(g.nav() != next);
}

// --- Gate: a meal dissolves between heartbeats ---
void test_screens_a_meal_dissolves_smoothly() {
    Game g{StartMode::Hatched};
    g.model().setHunger(40);
    uint32_t t = 0;
    g.tick(t);
    g.inventory().add("ramen", 1);
    useItem(g, "ramen");
    CHECK(g.nav() == Nav::ModalFeeding);
    int repaints = 0;
    while (t < kHeartbeatMs - kFxAnimMs) repaints += g.tick(t += kFxAnimMs);
    CHECK(repaints >= 2);
}

// --- Gate: the rules left open on one board do not pause the next ---
void test_screens_a_board_never_opens_paused() {
    Game g{StartMode::Hatched};
    const int row = arcadeGameIndexById("clutch");
    g.startArcadeRun(row, ArcadeDifficulty::Easy);
    g.onButton(chordAC());
    CHECK(g.gameBriefOpen());
    g.startArcadeRun(row, ArcadeDifficulty::Easy);
    CHECK(!g.gameBriefOpen());
}

// --- Gate: MODS opens on its hub, whichever page was up when it was left ---
void test_screens_mods_opens_on_its_hub() {
    Game g{StartMode::Hatched};
    enterSubmenuId(g, SubmenuId::Mods);
    const Framebuffer hub = rendered(g);
    tapA(g);
    tapB(g);
    CHECK(!fbEqual(rendered(g), hub));
    g.tick(kAutoDefocusMs);                          // left where it stood
    CHECK(g.nav() == Nav::Idle);
    enterSubmenuId(g, SubmenuId::Mods);
    CHECK(fbEqual(rendered(g), hub));
}

// --- Gate: a starving pet comes before any cabinet but the DECRYPTOGRAM's ---
void test_screens_a_lockout_interrupts_every_cabinet() {
    for (int row = 0; row < arcadeGameCount(); ++row) {
        if (arcadeGames()[row].kind == ArcadeGameKind::Cryptogram) continue;
        Game g{StartMode::Hatched};
        earnEveryLine(g);
        g.startArcadeRun(row, ArcadeDifficulty::Easy);
        CHECK(g.inArcadeRun());
        lockOut(g, kHeartbeatMs);
    }
}
