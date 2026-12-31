#include "scenes.h"

#include <cstring>

#include "core/app/game_internal.h"
#include "core/content/content_arcade.h"

namespace mal::dump {

namespace {

// Plays `rows` attempts of a DISK DECRYPTION board, each slot on a different colour.
void playDecryption(Session& session, int rows) {
    for (int r = 0; r < rows; ++r)
        for (int s = 0; s < kDecryptionSlots; ++s) {
            session.tap(Button::A, (r + s) % kDecryptionColours + 1);
            session.press(Button::B);
        }
}

// Which way (Isolation::dir's order: right, down, left, up) the buffer's Hamiltonian cycle
// leaves `cell`. Row 0 is the return corridor, and every column below it is walked down
// when even and up when odd, so a worm that follows it eats rather than crashes and the
// frame shows a coil worth looking at.
int cycleHeading(int cell) {
    const int col = cell % kIsolationCols, row = cell / kIsolationCols;
    enum { Right, Down, Left, Up };
    if (row == 0) return col > 0 ? Left : Down;
    if (col == kIsolationCols - 1 && row == 1) return Up;
    if (col % 2 == 0) return row < kIsolationRows - 1 ? Down : Right;
    return row > 1 ? Up : Right;
}

// The CHROMATOPHORE's three buttons are three skins, in chip order, so a dump that wants a
// particular skin worn presses the button that wears it rather than a cursor.
Button skinButton(int skin) {
    return skin == 0 ? Button::A : skin == 1 ? Button::B : Button::C;
}

} // namespace

void arcadeScene(Session& session) {
    Game& game = session.game;
    // "solved" banks the eight quote wins that unlock the DECRYPTOGRAM cabinet, so
    // the list can be looked at both with the row absent and with it present.
    if (session.on("solved"))
        for (int i = 0; i < kQuoteArcadeUnlockWins; ++i)
            game.setQuoteTier(i, CryptogramTier::Solved);
    session.enterSlot(SubmenuId::Games);
    // cabinet → open the focused cabinet's page (L3); + hard → cycle the dial off
    // MEDIUM so the setting is visible; clutch/worm/... → focus that cabinet first.
    // Walked by ID rather than by a press count, because the A-cycle SKIPS a locked
    // row: counting presses lands on a different cabinet depending on whether the
    // quote board has been unlocked, which is exactly the frame a dump is trying
    // to pin down.
    const char* want = session.on("clutch") ? "clutch"
                       : session.on("worm") ? "isolation"
                       : session.on("decryption") ? "decryption"
                       : session.on("quote") ? "cryptogram"
                       : session.on("chroma") ? "chroma"
                       : session.on("fragger") ? "fragger"
                       : session.on("knock") ? "port_knock"
                       : nullptr;
    for (int i = 0; want && i < arcadeGameCount(); ++i) {
        if (std::strcmp(arcadeGames()[game.arcadeScreen().row()].id, want) == 0) break;
        session.tap(Button::A);
    }
    if (session.on("cabinet")) {
        session.press(Button::B);
        if (session.on("hard")) session.tap(Button::A);
        if (session.on("easy")) session.tap(Button::A, 2);   // MEDIUM -> HARD -> EASY
        // play → start the run and take the board a few steps in.
        if (session.on("play")) {
            session.press(Button::B);
            if (game.inDecryption()) playDecryption(session, 3);
            // PORT KNOCK is caught on the daemon's first knock, with its port lit.
            session.run(game.nav() == Game::Nav::PortKnock ? 2 : 6);
            // result → drop the rest of a FIREWALL board and land on the payout screen.
            if (session.on("result")) {
                for (int i = 0; i < 40 && game.stacker().dropsLeft() > 0; ++i) {
                    session.press(Button::B);
                    session.run(2);
                }
                session.tap(Button::C);
            }
        }
    }
}

void cryptogramScene(Session& session) {
    Game& game = session.game;
    // Cash a Decryptogram at the VAULT, which is the real door in. "open:<n>"
    // places n letters correctly (reading each off the cell the cursor is already
    // on, the way a player who has deduced it would), "win" plays the whole quote
    // out so the attribution and the prize line are on screen, and "lose" misplaces
    // one letter to hold the verdict with its highlighted cell.
    game.inventory().add("decryptogram", 1);
    session.chord();                         // the Hacker face
    session.enterHackerSlot(HackerSlotId::Vault);
    session.press(Button::B);                // cash it -> the board
    const auto board = [&]() -> const Cryptogram* {
        const auto* run = game.cryptogramRun();
        return run && run->board.running() ? &run->board : nullptr;
    };
    // Walks the letter pool until its cursor is on the cell's own letter, or off it.
    enum class Letter { Right, Wrong };
    const auto placeLetter = [&](Letter which) {
        const Cryptogram& c = *board();
        const char want = c.at(c.cellCursor());
        for (int i = 0; i < c.poolSize() &&
                        (c.poolLetter(c.poolCursor()) == want) != (which == Letter::Right);
             ++i)
            session.tap(Button::A);
        session.press(Button::B);            // take it
        session.press(Button::B);            // place it
    };
    const int opens = session.num("open:", session.on("win") ? 64 : 0);
    for (int n = 0; n < opens && board(); ++n) placeLetter(Letter::Right);
    // "take" leaves a letter in hand, which is the OTHER control state: the
    // cell cursor and its own hint band.
    if (session.on("take") && board()) session.press(Button::B);
    if (session.on("lose") && board()) placeLetter(Letter::Wrong);
}

void decryptionScene(Session& session) {
    Game& game = session.game;
    // A Ransomware egg opens straight onto its DISK DECRYPTION board. "rows" plays
    // three attempts first, so the frame lands on a board with history to read;
    // "lost" plays all five, landing on the verdict + the revealed key.
    game.resetToHatch();
    if (game.inLineSelect()) session.press(Button::B);
    const int rows = session.on("lost") ? kDecryptionAttempts
                     : session.on("rows") ? 3 : 0;
    playDecryption(session, rows);
}

void clutchScene(Session& session) {
    Game& game = session.game;
    // Lay a Phishing egg, which opens its Clutch Pick. "aim" flips to the second
    // half; each "round" commits one halving, so "clutch round round round" lands
    // the frame on the reveal.
    game.unlockAchievement(ach::kDeepWebDepth8);   // unlocks Phishing
    game.resetToHatch();
    session.tap(Button::A);   // cycle line-select to Phishing
    session.press(Button::B);   // lay it -> Nav::ModalEggPick
    if (session.on("win")) {
        // Play it perfectly to land on the won reveal: aim at whichever half holds
        // the live egg each round, following game_eggpick.cpp's alternating cut.
        const int col = game.eggPick()->target % kEggPickCols;
        const int row = game.eggPick()->target / kEggPickCols;
        int c0 = 0, cw = kEggPickCols, r0 = 0, rh = kEggPickRows;
        for (int i = 0; i < kEggPickRounds; ++i) {
            bool second;
            if (i % 2 == 0) { cw /= 2; second = col >= c0 + cw; if (second) c0 += cw; }
            else            { rh /= 2; second = row >= r0 + rh; if (second) r0 += rh; }
            session.press(second ? Button::C : Button::A);
            session.press(Button::B);
        }
    } else if (session.on("lose")) {
        // Aim at whichever half does NOT hold the live egg (the mirror of "win"),
        // so the run resolves on round one every time, deterministic regardless of
        // seed. The clutch ends the instant the target leaves the span (see
        // game_eggpick.cpp), so unlike "win" this never needs more than one commit.
        const int col = game.eggPick()->target % kEggPickCols;
        const bool second = col < kEggPickCols / 2;   // wrong half of round 1's column cut
        session.press(second ? Button::C : Button::A);
        session.press(Button::B);
    } else {
        for (const char* word : session.words) {
            // "round" commits the current aim; "aim" flips to the second half, so
            // the two interleave to walk any path through the clutch.
            if (std::strcmp(word, "aim") == 0)
                session.tap(Button::C);
            else if (std::strcmp(word, "round") == 0)
                session.press(Button::B);
        }
    }
}

void isolationScene(Session& session) {
    Game& game = session.game;
    // Lay a Worm egg, which opens its Isolation Protocol on the spot.
    game.unlockAchievement(ach::kSecondInstance);   // unlocks the Worm line
    game.resetToHatch();
    session.tap(Button::A);   // cycle line-select to Worm
    session.press(Button::B);   // lay it -> Nav::Isolation
    if (session.on("crash")) {
        session.tap(Button::A);    // turn into the near wall
        for (int i = 0; i < 4 * kIsolationRows && game.isolation().running(); ++i)
            session.run(1, kIsolationStepMs);
    } else {
        const int steps = session.num("steps:");
        for (int i = 0; i < steps && game.isolation().running(); ++i) {
            // Every corner on this path is a single quarter-turn (the path never
            // reverses on itself), so a turn is left (A) or right (C).
            const int turn = (cycleHeading(game.isolation().head()) -
                              game.isolation().dir() + 4) % 4;
            if (turn == 3) session.tap(Button::A);
            else if (turn == 1) session.tap(Button::C);
            session.run(1, kIsolationStepMs);
        }
    }
    // "bank" takes the verdict's B, which spends the run and leaves the Vermicell
    // egg incubating at idle: the state the whole minigame hands back to.
    if (session.on("bank") && !game.isolation().running())
        session.press(Button::B);
}

void chromaScene(Session& session) {
    Game& game = session.game;
    // Lay a Metamorphic egg, which opens its CHROMATOPHORE on the spot.
    game.unlockAchievement(ach::kHashCollision);   // unlocks the Metamorphic line
    game.resetToHatch();
    for (int i = 0; i < 8; ++i) {
        const auto lines = game.operatorRecord().eggLines(game.content());
        if (!lines.empty() &&
            std::strcmp(lines[game.lineSelectScreen().row() % lines.size()]->id,
                        "metamorphic") == 0)
            break;
        session.tap(Button::A);
    }
    session.press(Button::B);   // lay it -> Nav::Chroma
    // "wear" wears the water and settles into it, which is the frame the board is
    // FOR: the creature standing in the same colours as what is under it.
    // "half" stops the repaint partway, holding the scatter FX_CAMO draws.
    // "spotted" wears the wrong skin and lets the sweep arrive, for the verdict.
    if (session.on("spotted")) {
        session.press(skinButton((game.chroma().plate() + 1) % kChromaSkins));
        while (game.chroma().running()) session.run(1, kFxAnimMs);
    } else if (session.on("wear") || session.on("half")) {
        const bool half = session.on("half");
        session.press(skinButton(game.chroma().plate()));
        while (game.chroma().running() &&
               game.chroma().wearPct() < (half ? 50 : 100))
            session.run(1, kFxAnimMs);
    }
    // "clean" plays every round perfectly and holds the verdict; "bank" then takes
    // the B off it, leaving the Polystaria egg incubating at idle.
    if (session.on("clean")) {
        while (game.chroma().running()) {
            session.press(skinButton(game.chroma().plate()));
            session.run(1, kFxAnimMs);
        }
    }
    if (session.on("bank") && !game.chroma().running())
        session.press(Button::B);
}

} // namespace mal::dump
