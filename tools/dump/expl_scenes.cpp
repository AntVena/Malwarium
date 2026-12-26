#include "scenes.h"

#include "core/app/game_internal.h"
#include "core/content/story.h"

namespace mal::dump {

void deepWebScene(Session& session) {
    Game& game = session.game;
    // DeepWeb Dive: clear every area ("beat the game") so the terminal
    // row unlocks. `list` = the EXPL ladder with "DEEPWEB DIVE  > DIVE" now at the
    // TOP (row 0); otherwise arm the dive → the idle "EXPL DEEPWEB … DEPTH 0" badge.
    clearAreas(game, kExplSectors);
    if (session.on("list")) {
        // The dive is ENDLESS's first row, so opening that category parks the cursor
        // directly on it (no cycling needed).
        session.enterExplCat(ExplCat::Endless);
    } else if (session.on("crawl")) {
        game.startEndlessZone(kDarkWebZone);         // the other zone's badge
    } else {
        game.startEndlessZone(kDeepWebZone);
    }
}

void farmScene(Session& session) {
    Game& game = session.game;
    // re-farm: a CLEARED sub-area stays re-armable. Clear area 0 fully,
    // then arm a cleared sub: stays at the idle habitat so the FARMING badge shows
    // (no misleading WINS/BOSS progress toward an already-beaten boss).
    clearSubAreas(game, 0);
    if (session.on("list"))
        session.enterExplCat(ExplCat::Story);                // the all-CLEARED farmable list
    else
        game.startExplore(0, 2);                  // idle badge: EXPL ... FARMING
}

void divePrepScene(Session& session) {
    Game& game = session.game;
    // DIVE PREP in front of a DeepWeb Dive, the bag stocked with more dive items than
    // the screen has rows; "crawl" is CRAWL PREP over the Crawl's own. "standing" sets a
    // standing pick in each slot and the auto-restart on, and rests on the device slot so
    // its item's effect text shows below the rows.
    for (int a = 0; a < kExplSectors; ++a) game.liveOperator().world.sectorCleared[a] = true;
    for (const char* id : {"backdoor_bell", "rootkit_bell", "kernel_bell",
                           "deep_learning_module", "deep_learning_core", "proxy_spool",
                           "onion_spool", "dual_thread_harness"})
        game.inventory().add(id, 2);
    game.enterEndlessZone(session.on("crawl") ? kDarkWebZone : kDeepWebZone);
    if (session.on("standing")) {
        session.tap(Button::A);
        session.tap(Button::B);         // BELL: BEST
        session.tap(Button::A);
        session.tap(Button::B, 2);      // DEVICE: the first held
        session.tap(Button::A);
        session.tap(Button::B);         // AUTO-REDIVE: ON
        session.tap(Button::A, 3);      // wraps round to DEVICE
    }
}

void explScene(Session& session) {
    Game& game = session.game;
    // Seed a mid-ladder nested state so the EXPL list shows every tag at
    // once: area 0 has subs 1-2 CLEARED, sub 3 BOSS-READY (> FIGHT BOSS), subs 4-5
    // OPEN; area 1 stays LOCKED (its subs "??????"). Grayscale-safe row tags.
    // The list draws one nav LEVEL at a time, so the levels are separate frames:
    // without a flag it's STORY's zone list, "inside" drills into area 0 for that
    // area's own block (its gauntlet row + the five sub-areas), and "cats" stops on
    // EXPL's own ACTIVITY PICKER in front of both.
    // "endgame" is the other end of the same screen: every area CLEARED, so every
    // zone shows its own glyph (or the pending-art frame) and every category is
    // open. The densest the screen ever gets. "bossready" clears
    // area 0's five sub-areas WITHOUT clearing the area, which is the one state that
    // names the area gauntlet's boss on its row.
    const bool rerun = session.on("rerun");
    const bool bossReady = rerun || session.on("bossready");
    if (session.on("endgame")) {
        clearAreas(game, kExplSectors);
    } else if (bossReady) {
        clearSubAreas(game, 0);
        // "rerun" beats the gauntlet too, so its row shows the CLEARED area's
        // re-runnable form ("> RERUN") rather than the first-clear "> AREA BOSS".
        if (rerun) game.liveOperator().world.sectorCleared[0] = true;
    } else {
        game.liveOperator().world.subCleared[0][0] = true;
        game.liveOperator().world.subCleared[0][1] = true;
        game.liveOperator().world.subBossUnlocked[0][2] = true;
    }
    // "read" marks every chapter read, which is what opens the CHAPTERS row.
    if (session.on("read")) markEveryStoryRead(game);
    if (session.on("cats")) {
        session.enterSlot(SubmenuId::Expl);                  // the activity picker itself
    } else {
        session.enterExplCat(ExplCat::Story);
        // ...and B once more drills into the focused AREA, for the level below it.
        if (bossReady || session.on("inside"))
            session.press(Button::B);
    }
}

void storyScene(Session& session) {
    Game& game = session.game;
    // A STORY chapter in the reader (game_story.cpp). Opened directly rather than
    // walked to: what the page looks like does not depend on which milestone handed
    // the chapter over, and walking a gauntlet to its end is a long way round to a
    // screen. "beat:<n>" picks which of the zone's four (StoryBeat order), "area:<n>"
    // which zone, and "scroll:<n>" takes B n times to reach a later window, which
    // is how to see that the last one lands clear of the countdown rule and the
    // hint band. "archive" opens the CHAPTERS list instead, with every chapter this
    // build ships already read, which is the fullest that list ever gets.
    if (session.on("archive")) {
        markEveryStoryRead(game);
        session.enterExplCat(ExplCat::Chapters);
    } else {
        const StoryBeat beat = static_cast<StoryBeat>(session.num("beat:"));
        game.openStoryChapter(storyChapter(session.num("area:"), beat), nullptr,
                              StoryThen::Walk, -1);
        for (int n = session.num("scroll:"); n > 0; --n) session.press(Button::B);
    }
}

// Longer than any bout runs, so a fight that never ends cannot hang the dump.
constexpr int kBoutMaxBeats = 4000;

void dockScene(Session& session) {
    Game& game = session.game;
    // ROCK THE DOCK: the operator bracket (game_tourney.cpp). Clearing area 0 is what
    // reaches The Pirate Bayou and so opens the arena's EXPL row, which is the LAST
    // row of the top level; A walks the cursor to it and B draws a bracket. "fight"
    // runs the operator's first match to a verdict, so the frame lands on the bracket
    // with one round already settled.
    game.liveOperator().world.sectorCleared[0] = true;
    game.addCombatXp(600000);               // a pet that can win a match
    session.enterExplCat(ExplCat::Arena);                // the picker's ARENA row draws it
    // B on the bracket is a TAP/HOLD pair: tap = start the bout, hold = the scout sheet.
    if (session.on("deep")) {
        // Play the bracket forward as far as the pet can take it, so the frame
        // lands on a field that has already collapsed, which is the only way to
        // LOOK at the later rounds' tree and at the room they open up.
        for (int r = 0; r < kTourneyRounds &&
                        game.tourneyRun()->phase == TourneyPhase::Ready; ++r) {
            session.tap(Button::B);
            session.runFight(kBoutMaxBeats);
            if (game.nav() != Game::Nav::Tourney) session.tap(Button::B);   // its verdict
        }
    } else if (session.on("fight")) {
        session.tap(Button::B);
        session.runFight(kBoutMaxBeats);
        session.tap(Button::B);                      // dismiss the verdict
    } else if (session.on("scout")) {
        // Park on a rival rather than on the operator's own row, so the sheet shows
        // somebody else's kit, which is what the gesture is for.
        while (game.arenaScreen().cursor() == game.tourneyRun()->playerSlot())
            session.tap(Button::A);
        session.press(Button::B);   // arm the hold...
        session.run(1, kHeartbeatMs + kTourneyScoutHoldMs);
        session.release(Button::B);
    } else if (session.on("brief")) {
        session.chord();    // the A+C chord
    }
}

} // namespace mal::dump
