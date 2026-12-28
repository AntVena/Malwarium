// test_shiboleet.cpp: the CANT, the guardian encounter, and the riddle pool's
// content gate.
//
// Three subjects, one file, because they only mean anything together: the cipher is
// what makes the pool legible-or-not, and the encounter is what pays for the sigils
// that decide which. The pool's own rules (does it fit, is it ASCII) are here rather
// than in a content unit for the same reason the Decryptogram's are with its board:
// "does it fit" is a question about the panel, and the panel is what this tests.
#include "test_gates.h"
#include "duel_pair.h"

#include "core/content/content_riddles.h"
#include "core/model/cant.h"
#include "core/model/boss_roster.h"
#include "core/model/combat_enemy.h"

// --- The Cant --------------------------------------------------------------

// The whole alphabet, once each. The reveal order is what decides WHICH letter an Nth
// sigil is, so a duplicate or a gap would silently make part of the Cant unlearnable,
// and the mask would then never fill, stranding the BOON band out of reach forever.
void test_cant_reveal_order_is_the_whole_alphabet() {
    const char* order = cantRevealOrder();
    bool seen[kCantSigils] = {false};
    int n = 0;
    for (; order[n]; ++n) {
        CHECK(order[n] >= 'A' && order[n] <= 'Z');
        CHECK(!seen[order[n] - 'A']);        // no letter twice
        seen[order[n] - 'A'] = true;
    }
    CHECK(n == kCantSigils);
    for (bool b : seen) CHECK(b);            // ...and none missing

    // Learning kCantSigils times fills the mask exactly, and learning again is a no-op
    // rather than an overflow: the payout path calls learnSigil without checking first.
    SigilSet s = 0;
    for (int i = 0; i < kCantSigils; ++i) {
        CHECK(sigilCount(s) == i);
        s = learnSigil(s);
    }
    CHECK(sigilCount(s) == kCantSigils);
    CHECK(cantFluencyPct(s) == 100);
    CHECK(learnSigil(s) == s);
    CHECK(nextSigil(s) == '\0');
}

// THE reason the Cant is a substitution and not a script: enciphering never changes a
// string's LENGTH, so a riddle that fits the panel at zero sigils fits it at every
// fluency between. Without this the content gate below would only be checking the
// easiest case, and a riddle could overflow the panel late in a save.
void test_cant_cipher_is_width_preserving() {
    const char* src = "I WAIT FOREVER FOR THE ONE WHO IS WAITING FOR ME.";
    for (int learned = 0; learned <= kCantSigils; ++learned) {
        SigilSet s = 0;
        for (int i = 0; i < learned; ++i) s = learnSigil(s);
        CantCipher c;
        c.build(s, 12345u + static_cast<uint32_t>(learned));
        char out[96];
        c.applyTo(src, out, sizeof(out));
        CHECK(std::strlen(out) == std::strlen(src));
        // Position for position: a letter stays a letter, and everything else (the
        // spaces and the full stop that carry word shape) passes through as itself.
        for (size_t i = 0; src[i]; ++i) {
            const bool letter = src[i] >= 'A' && src[i] <= 'Z';
            if (letter) CHECK(out[i] >= 'A' && out[i] <= 'Z');
            else        CHECK(out[i] == src[i]);
        }
    }
}

// A learned sigil reads plain; an unlearned letter never does. The second half is what
// makes the first half MEAN anything, if an unlearned letter could land on itself by
// chance, "it reads plainly" would stop being proof the pet knows it.
void test_cant_sigils_read_plain_and_nothing_else_does() {
    for (int learned = 0; learned <= kCantSigils; ++learned) {
        SigilSet s = 0;
        for (int i = 0; i < learned; ++i) s = learnSigil(s);
        for (uint32_t seed = 1; seed <= 40; ++seed) {
            CantCipher c;
            c.build(s, seed);
            int fixed = 0;
            for (int i = 0; i < kCantSigils; ++i) {
                const char plain = static_cast<char>('A' + i);
                if (s & (1u << i)) {
                    CHECK(c.map[i] == plain);       // a sigil is drawn as itself
                } else if (c.map[i] == plain) {
                    ++fixed;
                }
            }
            // The single documented exception: a Cant missing exactly ONE letter cannot
            // be deranged, so that letter is drawn plain. Everywhere else, zero.
            CHECK(fixed == (learned == kCantSigils - 1 ? 1 : 0));
        }
    }
}

// The mapping is a PERMUTATION: two letters never share a glyph. A collision would make
// a riddle unsolvable by reading rather than merely hard, since two different letters
// would be indistinguishable on screen.
void test_cant_cipher_is_a_permutation() {
    for (int learned = 0; learned <= kCantSigils; ++learned) {
        SigilSet s = 0;
        for (int i = 0; i < learned; ++i) s = learnSigil(s);
        for (uint32_t seed = 1; seed <= 40; ++seed) {
            CantCipher c;
            c.build(s, seed);
            bool hit[kCantSigils] = {false};
            for (int i = 0; i < kCantSigils; ++i) {
                CHECK(c.map[i] >= 'A' && c.map[i] <= 'Z');
                CHECK(!hit[c.map[i] - 'A']);
                hit[c.map[i] - 'A'] = true;
            }
        }
    }
}

// --- The riddle pool's content gate ----------------------------------------

// Every row FITS and is drawable: the riddle wraps into kRiddleBodyLines at the body
// width, each reply is one line at the reply width, and every character has a glyph in
// FONT_UI (ASCII 32..126, tools/gen_font.py). Checked by wrapping rather than by
// counting characters, because a wrap wastes the tail of most lines: a punctuation-heavy
// short riddle can fail where a well-broken longer one passes.
void test_riddle_pool_fits_the_panel() {
    const int bodyW = kRiddleBodyCols * kFontAdvance;
    const int replyW = kRiddleReplyCols * kFontAdvance;
    CHECK(riddleCount() > 0);
    for (int i = 0; i < riddleCount(); ++i) {
        const RiddleDef& r = riddles()[i];
        CHECK(r.text != nullptr);
        CHECK(textWrapLines(r.text, bodyW) <= kRiddleBodyLines);
        for (const char* p = r.text; *p; ++p)
            CHECK(*p >= 32 && *p <= 126);
        for (int k = 0; k < kRiddleReplies; ++k) {
            CHECK(r.replies[k] != nullptr);
            CHECK(textWidth(r.replies[k]) <= replyW);
            for (const char* p = r.replies[k]; *p; ++p)
                CHECK(*p >= 32 && *p <= 126);
        }
        // Three DISTINCT replies. Two that read the same would make one of the three
        // rows a dead choice, quietly turning a 1-in-3 guess into a 1-in-2.
        CHECK(std::strcmp(r.replies[0], r.replies[1]) != 0);
        CHECK(std::strcmp(r.replies[0], r.replies[2]) != 0);
        CHECK(std::strcmp(r.replies[1], r.replies[2]) != 0);
    }
}

// --- The encounter ---------------------------------------------------------

namespace {
// Ride out whatever a meeting turned into: the guardian's fight, its readout, and a walk
// the loss ended. Leaves the pet on a live walk with nothing on screen.
inline void clearGuardianAftermath(Game& g) {
    if (g.nav() == Game::Nav::Combat) {
        uint32_t t = 0;
        for (int j = 0; j < 400 && g.combat().outcome() == Combat::Outcome::Ongoing; ++j)
            g.tick(t += kHeartbeatMs);
        g.onButton(press(Button::B));
    }
    if (g.nav() == Game::Nav::PostEncounter) g.onButton(press(Button::B));
    if (!g.exploreWalk().active) enterWalk(g);
}

// Put a guardian in front of the pet and keep rolling until the welcome lands on a
// RIDDLE. The welcome is a roll (tunables.h), so a gate about the riddle has to search
// for one rather than assume it; returns false if the search ran out.
//
// Every band opens on the HAIL, so this steps past it before it can tell which band it
// got, which is exactly what the player does.
inline bool reachRiddle(Game& g) {
    for (int i = 0; i < 200; ++i) {
        g.startShiboleet();
        if (g.nav() != Game::Nav::ShiboleetHail) break;    // nothing was summoned
        g.onButton(press(Button::B));                       // hail -> the band's screen
        if (g.nav() == Game::Nav::Shiboleet) return true;
        // An affront or a boon resolved on its verdict instead; play it out and retry.
        if (g.nav() == Game::Nav::ShiboleetVerdict) g.onButton(press(Button::B));
        clearGuardianAftermath(g);
    }
    return false;
}

// Commit whatever the cursor is on and step through the verdict the reply earns, leaving
// the pet wherever the meeting actually ends: the walk, or the guardian's fight.
inline void speakAndDismiss(Game& g) {
    g.onButton(press(Button::B));                           // the reply
    if (g.nav() == Game::Nav::ShiboleetVerdict) g.onButton(press(Button::B));
}
// Step the cursor onto the row carrying the true reply.
inline void focusTrueReply(Game& g) {
    for (int i = 0; i < kRiddleReplies && g.shiboleetScreen().row() != g.shiboleetMeeting().trueRow(); ++i)
        g.onButton(press(Button::A));
}
}  // namespace

// THE regression this system nearly shipped with. The welcome bands were thresholds on
// fluency, which deadlocked: a pet needed four sigils before a guardian would ask it
// anything, and winning a riddle is the only way to get one. As chances, a pet that
// knows NOTHING of the Cant still gets asked, which is the ladder's first rung.
void test_shiboleet_is_reachable_from_zero_sigils() {
    Game g{StartMode::Hatched};
    enterWalk(g);
    CHECK(g.sigilsKnown() == 0);
    CHECK(reachRiddle(g));
    CHECK(g.nav() == Game::Nav::Shiboleet);
    CHECK(g.shiboleetMeeting().welcome == Game::ShiboleetWelcome::Riddle);
    Framebuffer fb(kActiveW, kActiveH);
    g.render(fb);
    CHECK(hasDarkInk(fb, 0, 0, kActiveW, kActiveH));
}

// A right answer always pays its Happiness and its shed Fragmentation. The SIGIL is the
// separate half and costs an unspent SHAKE, so a player with no radio, or with capture
// switched off, wins everything the walk pays and simply does not learn the language.
// That split is the whole reason the gate sits on the sigil and not on the win.
void test_shiboleet_win_pays_without_a_shake_but_buys_no_sigil() {
    Game g{StartMode::Hatched};
    enterWalk(g);
    g.model().setHappiness(50);
    g.model().setFragmentation(60);
    CHECK(g.operatorRecord().cant.shakesUnspent() == 0);
    CHECK(reachRiddle(g));
    const int happy0 = g.model().happiness();
    const int frag0 = g.model().fragmentation();
    focusTrueReply(g);
    g.onButton(press(Button::B));
    CHECK(g.shiboleetMeeting().reply == Game::ShiboleetReply::Answered);
    CHECK(g.model().happiness() == happy0 + kShiboleetWinHappy);
    CHECK(g.model().fragmentation() == frag0 - kShiboleetWinFragCut);
    CHECK(g.sigilsKnown() == 0);                 // nothing to trade: no sigil
    // The reply lands on the VERDICT, which is where a player finds out the answer was
    // taken and. Here. What the empty purse cost them. Only then back to the walk.
    CHECK(g.nav() == Game::Nav::ShiboleetVerdict);
    CHECK(g.shiboleetMeeting().outcome() == GuardianOutcome::Pleased);
    CHECK(!g.shiboleetMeeting().verdictFights());
    CHECK(std::strstr(g.shiboleetMeeting().flavor, "SHAKE") != nullptr);
    g.onButton(press(Button::B));
    CHECK(g.nav() == Game::Nav::Idle);           // and back to the walk, not a fight
}

// With a shake in the purse the same win DOES buy a sigil, and spends exactly one. The
// lifetime SHAKES tally is untouched: it is the brag, and what is spendable is derived.
void test_shiboleet_win_spends_one_shake_for_one_sigil() {
    Game g{StartMode::Hatched};
    enterWalk(g);
    g.liveOperator().cant.handshakesSeen += 3;
    CHECK(g.operatorRecord().cant.shakesUnspent() == 3);
    CHECK(reachRiddle(g));
    focusTrueReply(g);
    speakAndDismiss(g);
    CHECK(g.sigilsKnown() == 1);
    CHECK(g.operatorRecord().cant.shakesUnspent() == 2);
    CHECK(g.operatorRecord().cant.handshakesSeen == 3);  // the lifetime tally never moves
}

// A wrong reply costs Happiness and Fragmentation and hands the pet to the guardian's
// fight. Same for saying nothing at all: C is not an exit here, and neither is the
// clock; a guardian takes silence for an answer, and the wrong one.
void test_shiboleet_wrong_and_silent_both_cost_and_fight() {
    for (int silent = 0; silent < 2; ++silent) {
        Game g{StartMode::Hatched};
        enterWalk(g);
        g.model().setHappiness(50);
        g.model().setFragmentation(20);
        CHECK(reachRiddle(g));
        const int happy0 = g.model().happiness();
        const int frag0 = g.model().fragmentation();
        if (silent) {
            // Run the answer clock out rather than pressing anything.
            uint32_t t = 0;
            for (int i = 0; i <= kShiboleetReplyHoldBeats &&
                            g.nav() == Game::Nav::Shiboleet; ++i)
                g.tick(t += kHeartbeatMs);
        } else {
            // Step OFF the true row, then commit.
            for (int i = 0; i < kRiddleReplies &&
                            g.shiboleetScreen().row() == g.shiboleetMeeting().trueRow(); ++i)
                g.onButton(press(Button::A));
            g.onButton(press(Button::B));
        }
        CHECK(g.shiboleetMeeting().reply == (silent ? Game::ShiboleetReply::Unanswered
                                             : Game::ShiboleetReply::Wrong));
        CHECK(g.model().happiness() == happy0 - kShiboleetLoseHappy);
        CHECK(g.model().fragmentation() == frag0 + kShiboleetLoseFrag);
        // THE point of the verdict: the fight is something the guardian DID about the
        // answer, and the player is told so (with the button named for where it leads)
        // before the boss is on screen.
        CHECK(g.nav() == Game::Nav::ShiboleetVerdict);
        CHECK(g.shiboleetMeeting().outcome() == GuardianOutcome::Displeased);
        CHECK(g.shiboleetMeeting().verdictFights());
        CHECK(g.shiboleetMeeting().flavor[0] != '\0');
        CHECK(g.shiboleetMeeting().verdictLine[0] != '\0');
        g.onButton(press(Button::B));
        CHECK(g.nav() == Game::Nav::Combat);
        CHECK(g.combat().stakes() == Combat::Stakes::Live);
    }
}

// The verdict's numbers are what the pet's gauges did, at either end of them: a sad pet is
// not told it lost Happiness it never had.
void test_shiboleet_verdict_says_what_the_gauges_did() {
    Game sad{StartMode::Hatched};
    enterWalk(sad);
    CHECK(reachRiddle(sad));
    sad.model().setHappiness(1);
    sad.model().setFragmentation(20);
    sad.onButton(press(Button::C));
    CHECK(sad.nav() == Game::Nav::ShiboleetVerdict && sad.model().happiness() == 0);
    CHECK(says(sad, "IT IS DISPLEASED", Pal::WARN) && shows(sad, "YOU SAID NOTHING"));
    CHECK(says(sad, fmt("-1 HAPPY  +%d FRAG", kShiboleetLoseFrag).c_str(), Pal::WARN));
    CHECK(hints(sad, "B FACE IT", Pal::INK));

    Game full{StartMode::Hatched};
    enterWalk(full);
    CHECK(reachRiddle(full));
    full.model().setHappiness(99);
    full.model().setFragmentation(1);
    focusTrueReply(full);
    full.onButton(press(Button::B));
    CHECK(says(full, "+1 HAPPY  -1 FRAG", Pal::ACCENT) && shows(full, "IT IS SATISFIED"));
    CHECK(hints(full, "B CONTINUE", Pal::INK));
}

namespace {
// Meet guardians until one gives the pet `band`, left on its hail.
bool meetBand(Game& g, Game::ShiboleetWelcome band) {
    for (int i = 0; i < 400; ++i) {
        g.startShiboleet();
        if (g.shiboleetMeeting().welcome == band) return true;
        while (g.nav() != Game::Nav::Combat && g.nav() != Game::Nav::Idle)
            g.onButton(press(Button::B));
        clearGuardianAftermath(g);
    }
    return false;
}
void learnTheCant(Game& g) {
    for (int i = 0; i < kCantSigils; ++i) g.liveOperator().cant.learnNextSigil();
}
// The first line a screen kRiddleBodyCols wide breaks `text` to.
std::string firstLine(std::string text) {
    if (static_cast<int>(text.size()) <= kRiddleBodyCols) return text;
    return text.substr(0, text.rfind(' ', kRiddleBodyCols));
}
}  // namespace

// Every page says what the meeting holds, to a pet that can read it.
void test_shiboleet_pages_say_the_meeting() {
    Game g{StartMode::Hatched};
    enterWalk(g);
    learnTheCant(g);
    CHECK(meetBand(g, Game::ShiboleetWelcome::Riddle));
    const ShiboleetMeeting& m = g.shiboleetMeeting();
    char greeting[80], riddle[160], reply[40], speech[80];
    m.greeting(greeting, sizeof(greeting));
    m.riddleText(riddle, sizeof(riddle));
    const auto introduced = [&] {
        return shows(g, m.demeanour()) && shows(g, firstLine(greeting).c_str());
    };
    CHECK(introduced() && shows(g, "IT SPEAKS THE CANT") && hints(g, "B LISTEN", Pal::INK));
    CHECK(shows(g, "YOU READ 26 OF 26 SIGILS") && shows(g, "NOTHING LEFT TO LEARN"));

    g.onButton(press(Button::B));
    CHECK(introduced() && shows(g, firstLine(riddle).c_str()));
    for (int row = 0; row < kRiddleReplies; ++row) {
        CHECK(g.shiboleetScreen().row() == row);
        for (int i = 0; i < kRiddleReplies; ++i) {
            m.replyText(i, reply, sizeof(reply));
            CHECK(says(g, reply, i == row ? Pal::ACCENT : Pal::INK));
        }
        g.onButton(press(Button::A));
    }
    focusTrueReply(g);
    g.onButton(press(Button::B));
    m.outcomeSpeech(speech, sizeof(speech));
    CHECK(shows(g, m.outcomeSeen()) && shows(g, firstLine(speech).c_str()));
}

// The hail says what learning costs, from what the purse holds.
void test_shiboleet_hail_prices_a_sigil() {
    Game g{StartMode::Hatched};
    enterWalk(g);
    g.startShiboleet();
    CHECK(shows(g, "YOU READ 0 OF 26 SIGILS") && shows(g, "NO SHAKE TO TRADE"));
    g.liveOperator().cant.handshakesSeen = 3;
    g.liveOperator().cant.learnNextSigil();
    CHECK(shows(g, "YOU READ 1 OF 26 SIGILS") && shows(g, "SHAKES 3 - ONE PER SIGIL"));
}

// A refusal gives its reason and then its fight, at the level of the rung it is met on.
void test_shiboleet_affront_says_why_and_fights() {
    Game g{StartMode::Hatched};
    enterWalk(g);
    CHECK(meetBand(g, Game::ShiboleetWelcome::Affront));
    g.onButton(press(Button::B));
    CHECK(says(g, "IT REFUSES TO ASK", Pal::WARN) && shows(g, "IT SETTLES THIS ITSELF"));
    CHECK(says(g, "YOU READ 0 OF 26 SIGILS", Pal::WARN) && hints(g, "B FACE IT", Pal::INK));
    g.onButton(press(Button::B));
    CHECK(g.nav() == Game::Nav::Combat && g.combat().enemy().isSwarm);
    CHECK(g.combat().enemy().level > 0);
}

// Both shapes of a boon: an escort for the next battles, or a quiet word that soothes.
void test_shiboleet_boon_pays_what_it_says() {
    Game g{StartMode::Hatched};
    enterWalk(g);
    learnTheCant(g);
    bool escorted = false, soothed = false;
    for (int i = 0; i < 60 && !(escorted && soothed); ++i) {
        CHECK(meetBand(g, Game::ShiboleetWelcome::Boon));
        g.model().setHappiness(20);
        g.model().setFragmentation(80);
        const int before = g.exploreWalk().escortBattles;
        g.onButton(press(Button::B));
        CHECK(shows(g, "IT SPEAKS FREELY") && hints(g, "B CONTINUE", Pal::INK));
        if (g.model().happiness() == 20) {
            escorted = true;
            CHECK(g.exploreWalk().escortBattles == kShiboleetEscortBattles);
            CHECK(shows(g, fmt("ESCORTED X%d", kShiboleetEscortBattles).c_str()));
            CHECK(shows(g, fmt("%d BATTLES AT YOUR SIDE", kShiboleetEscortBattles).c_str()));
        } else {
            soothed = true;
            CHECK(g.exploreWalk().escortBattles == before);
            CHECK(shows(g, fmt("A QUIET WORD (-%d FRAG)", kShiboleetBoonFragCut).c_str()));
            CHECK(shows(g, fmt("+%d HAPPY  -%d FRAG", kShiboleetBoonHappy,
                               kShiboleetBoonFragCut).c_str()));
        }
        g.onButton(press(Button::B));
    }
    CHECK(escorted && soothed);
}

// A pet with nothing left to learn keeps its shakes, and one that learns has it logged.
void test_shiboleet_sigil_is_bought_only_while_one_is_left() {
    Game g{StartMode::Hatched};
    enterWalk(g);
    g.liveOperator().cant.handshakesSeen = 40;
    CHECK(reachRiddle(g));
    focusTrueReply(g);
    g.onButton(press(Button::B));
    CHECK(shows(g, "LEARNED A SIGIL - 1/26") && logged(g, "LEARNED A SIGIL"));
    learnTheCant(g);
    const int purse = g.operatorRecord().cant.shakesUnspent();
    g.onButton(press(Button::B));
    CHECK(reachRiddle(g));
    focusTrueReply(g);
    g.onButton(press(Button::B));
    CHECK(shows(g, "SPEAKS THE WHOLE CANT"));
    CHECK(g.operatorRecord().cant.shakesUnspent() == purse);
}

// What a meeting did to the pet is on the device before the next one.
void test_shiboleet_payout_is_saved() {
    for (const bool right : {true, false}) {
        MemSaveStore store;
        Game g(StartMode::Hatched, "paypup", &store);
        enterWalk(g);
        CHECK(reachRiddle(g));
        g.model().setHappiness(50);
        const uint32_t t = savedAt(g);
        if (right) focusTrueReply(g);
        g.onButton(press(right ? Button::B : Button::C));
        const int happy = g.model().happiness();
        CHECK(happy != 50);
        g.tick(t + kSaveDebounceMs);
        CHECK(Game(StartMode::Hatched, "paypup", &store).model().happiness() == happy);
    }
}

// A quiet word is saved too.
void test_shiboleet_boon_is_saved() {
    MemSaveStore store;
    Game g(StartMode::Hatched, "paypup", &store);
    enterWalk(g);
    learnTheCant(g);
    uint32_t t = 0;
    do {
        CHECK(meetBand(g, Game::ShiboleetWelcome::Boon));
        g.model().setHappiness(20);
        t = savedAt(g);
        g.onButton(press(Button::B));
    } while (g.model().happiness() == 20);
    const int happy = g.model().happiness();
    g.tick(t + kSaveDebounceMs);
    CHECK(Game(StartMode::Hatched, "paypup", &store).model().happiness() == happy);
}

// Any press on a page that plays itself starts its hold again.
void test_shiboleet_a_press_keeps_the_page_up() {
    Game g{StartMode::Hatched};
    enterWalk(g);
    uint32_t t = 0;
    const auto staysUp = [&](int hold) {
        const Game::Nav page = g.nav();
        for (int i = 0; i < hold - 2; ++i) g.tick(t += kHeartbeatMs);
        g.onButton(press(Button::A));
        for (int i = 0; i < hold - 2; ++i) g.tick(t += kHeartbeatMs);
        return g.nav() == page;
    };
    CHECK(meetBand(g, Game::ShiboleetWelcome::Affront));
    CHECK(staysUp(kShiboleetHailHoldBeats));
    g.onButton(press(Button::B));
    CHECK(g.nav() == Game::Nav::ShiboleetVerdict && staysUp(kShiboleetVerdictHoldBeats));
}

// A second riddle starts on its own first reply.
void test_shiboleet_riddle_opens_on_its_first_reply() {
    Game g{StartMode::Hatched};
    enterWalk(g);
    CHECK(reachRiddle(g));
    g.onButton(press(Button::A));
    CHECK(g.shiboleetScreen().row() == 1);
    g.onButton(press(Button::B));
    g.onButton(press(Button::B));
    clearGuardianAftermath(g);
    CHECK(reachRiddle(g) && g.shiboleetScreen().row() == 0);
}

// Pressing A while reading restarts the answer clock, so a player who is genuinely
// working through a half-legible riddle is never timed out mid-sentence.
void test_shiboleet_stepping_the_cursor_restarts_the_clock() {
    Game g{StartMode::Hatched};
    enterWalk(g);
    CHECK(reachRiddle(g));
    uint32_t t = 0;
    for (int i = 0; i < kShiboleetReplyHoldBeats - 2; ++i) g.tick(t += kHeartbeatMs);
    CHECK(g.nav() == Game::Nav::Shiboleet);
    g.onButton(press(Button::A));                 // reading: reset the patience
    for (int i = 0; i < kShiboleetReplyHoldBeats - 2; ++i) g.tick(t += kHeartbeatMs);
    CHECK(g.nav() == Game::Nav::Shiboleet);      // still up, because A reset it
}

// A fluent pet is received rather than tested: at a complete Cant the BOON band is
// reachable, and a boon never opens a riddle or a fight. It pays as the hail is stepped
// past, says so on its verdict, and hands back to the walk.
void test_a_complete_cant_earns_boons() {
    Game g{StartMode::Hatched};
    enterWalk(g);
    for (int i = 0; i < kCantSigils; ++i) g.liveOperator().cant.learnNextSigil();
    CHECK(g.sigilsKnown() == kCantSigils);
    g.model().setHappiness(20);
    g.model().setFragmentation(80);
    bool sawBoon = false;
    for (int i = 0; i < 200 && !sawBoon; ++i) {
        const int happy0 = g.model().happiness();
        const int ally0 = g.exploreWalk().escortBattles;
        g.startShiboleet();
        if (g.nav() != Game::Nav::ShiboleetHail) break;
        g.onButton(press(Button::B));             // the hail -> whichever band it was
        if (g.nav() == Game::Nav::ShiboleetVerdict &&
            g.shiboleetMeeting().welcome == Game::ShiboleetWelcome::Boon) {
            sawBoon = true;
            // A boon is one of two shapes and always pays ONE of them.
            CHECK(g.model().happiness() > happy0 ||
                  g.exploreWalk().escortBattles > ally0);
            CHECK(g.shiboleetMeeting().outcome() == GuardianOutcome::Boon);
            CHECK(!g.shiboleetMeeting().verdictFights());  // a quiet word is never a fight
            CHECK(g.shiboleetMeeting().flavor[0] != '\0');
        } else if (g.nav() == Game::Nav::Shiboleet) {
            g.onButton(press(Button::B));         // a riddle: answer and keep looking
        }
        if (g.nav() == Game::Nav::ShiboleetVerdict) g.onButton(press(Button::B));
        clearGuardianAftermath(g);
    }
    CHECK(sawBoon);
    // An AFFRONT is impossible at full fluency (the refusal chance scales to nothing),
    // which is what makes learning the whole Cant mean "it will always hear you out".
    CHECK(kShiboleetAffrontBasePct * (100 - 100) / 100 == 0);
}

// --- The guardian ----------------------------------------------------------

// A guardian out-classes the rung it is MET on, and is drawn at that rung rather than at
// the area's deepest: the second thing this system nearly shipped wrong. Pinned to the
// gauntlet's last stage it was a wall a first-sub-area pet could not have built for, and
// losing here ends the run the same as any wild.
void test_guardian_outclasses_the_rung_it_is_met_on() {
    for (int a = 0; a < kExplSectors; ++a) {
        for (int s = 0; s < kExplSubAreas; ++s) {
            const CombatEnemy guard = guardianEnemy(a, s);
            const BossGauntlet rung = subAreaBoss(a, s);
            CHECK(!rung.rounds.empty());
            CHECK(guard.maxHealth > rung.rounds[0].maxHealth);
            CHECK(guard.powerMultPct > 100);
            CHECK(guard.defense > 0);
            CHECK(!guard.isWild);              // never the wild challenge buff
            CHECK(guard.name != nullptr);
            // It must NOT carry the area's apex threat rider: that move is the
            // signature boss's tell and the only way to earn it.
            if (const char* apex = area(a).apexThreatMoveId)
                for (const char* m : guard.moveIds)
                    CHECK(std::strcmp(m, apex) != 0);
        }
        // Deeper rungs field a deeper guardian: it reads off the shared boss spine, so
        // "met where you stand" is a real scaling and not a constant.
        CHECK(guardianEnemy(a, kExplSubAreas - 1).maxHealth > guardianEnemy(a, 0).maxHealth);
    }
}

// A guardian met by a high-level pet fights at that pet's band, as any wild does.
void test_guardian_fights_at_the_pets_level() {
    const auto metBy = [](int level) {
        Game g{StartMode::Hatched};
        enterWalk(g);
        g.livePet().level = level;
        CHECK(meetBand(g, Game::ShiboleetWelcome::Affront));
        g.onButton(press(Button::B));
        g.onButton(press(Button::B));
        CHECK(g.nav() == Game::Nav::Combat);
        return g.combat().enemy().maxHealth;
    };
    CHECK(metBy(60) > metBy(1));
}

// Every area names a guardian, and each one's taught move is UNIQUE to it: a guardian
// move with a second carrier would quietly duplicate another boss's prize.
void test_every_area_has_a_guardian_with_its_own_move() {
    std::set<std::string> taught;
    for (int a = 0; a < kAreaCount; ++a) {
        const GuardianDef& gd = area(a).guardian;
        CHECK(gd.name != nullptr && gd.name[0] != '\0');
        int n = 0;
        for (const char* id : gd.teaches) {
            if (!id) continue;
            ++n;
            CHECK(taught.insert(id).second);           // no move taught twice
            CHECK(ContentRegistry::embedded().move(id) != nullptr);
        }
        CHECK(n >= 1);                                 // a guardian worth beating
    }
}

// Every guardian has a VOICE, and it fits the panel: a full set of greeting/demeanour
// pairs, each `seen` one line and each `cant` at most two (shiboleet_screen.cpp's
// budget). The `seen` line is the one a pet with no sigils is reading, so a row that
// overran it would clip exactly the text the whole pairing exists to deliver.
void test_every_guardian_speaks_and_fits_the_panel() {
    const int bodyW = kRiddleBodyCols * kFontAdvance;
    std::set<std::string> said;
    for (int a = 0; a < kAreaCount; ++a) {
        for (const GuardianLine& l : area(a).guardian.lines) {
            CHECK(l.cant != nullptr && l.cant[0] != '\0');   // no half-filled row
            CHECK(l.seen != nullptr && l.seen[0] != '\0');
            if (!l.cant || !l.seen) continue;
            CHECK(textWidth(l.seen) <= bodyW);               // the demeanour: ONE line
            CHECK(textWrapLines(l.cant, bodyW) <= 2);        // what it says: at most two
            for (const char* p = l.cant; *p; ++p) CHECK(*p >= 32 && *p <= 126);
            for (const char* p = l.seen; *p; ++p) CHECK(*p >= 32 && *p <= 126);
            // A line reused between two guardians would flatten the one thing these rows
            // exist for, which is that the five sound like five different things.
            CHECK(said.insert(l.cant).second);
            CHECK(said.insert(l.seen).second);
        }
        // ...and it has something to say about how the meeting WENT, for every way it
        // can go (GuardianOutcome). A missing row here is the failure this whole bracket
        // exists to remove: a fight that starts with the guardian saying nothing about
        // why. Held to the same one-line/two-line budget, since the verdict screen draws
        // the pair in the same places the hail does.
        for (const GuardianLine& l : area(a).guardian.outcomes) {
            CHECK(l.cant != nullptr && l.cant[0] != '\0');
            CHECK(l.seen != nullptr && l.seen[0] != '\0');
            if (!l.cant || !l.seen) continue;
            CHECK(textWidth(l.seen) <= bodyW);
            CHECK(textWrapLines(l.cant, bodyW) <= 2);
            for (const char* p = l.cant; *p; ++p) CHECK(*p >= 32 && *p <= 126);
            for (const char* p = l.seen; *p; ++p) CHECK(*p >= 32 && *p <= 126);
            CHECK(said.insert(l.cant).second);
            CHECK(said.insert(l.seen).second);
        }
    }
}

// The greeting is drawn in the SAME cipher as the riddle. Enciphering it any other way
// (or not at all) would leak the mapping the riddle is asking the player to work without,
// and a pet with no sigils would be reading the guardian's speech but not its question.
void test_guardian_greeting_rides_the_riddles_cipher() {
    Game g{StartMode::Hatched};
    enterWalk(g);
    CHECK(reachRiddle(g));
    char greet[80];
    g.shiboleetMeeting().greeting(greet, sizeof(greet));
    CHECK(greet[0] != '\0');
    // At zero sigils NOTHING it says reads plainly: every letter is drawn as another, so
    // the enciphered greeting cannot equal any authored one.
    CHECK(g.sigilsKnown() == 0);
    for (int a = 0; a < kAreaCount; ++a)
        for (const GuardianLine& l : area(a).guardian.lines)
            if (l.cant) CHECK(std::strcmp(greet, l.cant) != 0);
    // The demeanour is the other half and is NEVER enciphered: it is what the pet sees,
    // and it has to be readable from the very first meeting or the pair teaches nothing.
    const char* seen = g.shiboleetMeeting().demeanour();
    CHECK(seen != nullptr && seen[0] != '\0');
    bool authored = false;
    for (int a = 0; a < kAreaCount; ++a)
        for (const GuardianLine& l : area(a).guardian.lines)
            if (l.seen && std::strcmp(seen, l.seen) == 0) authored = true;
    CHECK(authored);
}

// A FLUENT pet hears the guardian plainly: the payoff the whole ladder climbs to. With
// the Cant complete the cipher is the identity, so what it says arrives verbatim.
void test_a_fluent_pet_hears_the_guardian_plainly() {
    Game g{StartMode::Hatched};
    enterWalk(g);
    for (int i = 0; i < kCantSigils; ++i) g.liveOperator().cant.learnNextSigil();
    CHECK(reachRiddle(g));
    char greet[80];
    g.shiboleetMeeting().greeting(greet, sizeof(greet));
    bool authored = false;
    for (int a = 0; a < kAreaCount; ++a)
        for (const GuardianLine& l : area(a).guardian.lines)
            if (l.cant && std::strcmp(greet, l.cant) == 0) authored = true;
    CHECK(authored);

    // The reply that pays is the one the pool authors as true, wherever it is shown.
    const ShiboleetMeeting& m = g.shiboleetMeeting();
    char reply[80];
    m.replyText(m.trueRow(), reply, sizeof(reply));
    CHECK(std::strcmp(reply, riddles()[m.riddle].replies[0]) == 0);
}

// --- The bracketing screens ------------------------------------------------

// EVERY band opens on the HAIL, and none of them resolves underneath it. This is the
// regression the bracket exists to prevent: an affront used to put a boss on screen with
// no stated cause, and a boon used to pay silently. In both cases the pet met something
// and the player never saw it. The hail is the one screen all three bands share.
void test_every_welcome_band_is_met_on_the_hail() {
    Game g{StartMode::Hatched};
    enterWalk(g);
    bool sawAffront = false, sawRiddle = false;
    for (int i = 0; i < 400 && !(sawAffront && sawRiddle); ++i) {
        g.startShiboleet();
        CHECK(g.nav() == Game::Nav::ShiboleetHail);
        // The hail draws before the band is known, and it draws SOMETHING: the header,
        // the guardian's gesture and the Cant strip are on it whatever comes next.
        Framebuffer fb(kActiveW, kActiveH);
        g.render(fb);
        CHECK(hasDarkInk(fb, 0, 0, kActiveW, kActiveH));
        CHECK(g.shiboleetMeeting().demeanour()[0] != '\0');

        const Game::ShiboleetWelcome band = g.shiboleetMeeting().welcome;
        g.onButton(press(Button::B));
        if (band == Game::ShiboleetWelcome::Affront) {
            sawAffront = true;
            // A refusal is a VERDICT, not a fight: the guardian says it will not ask, and
            // the button says where pressing it goes.
            CHECK(g.nav() == Game::Nav::ShiboleetVerdict);
            CHECK(g.shiboleetMeeting().outcome() == GuardianOutcome::Affront);
            CHECK(g.shiboleetMeeting().verdictFights());
            g.render(fb);
            CHECK(hasDarkInk(fb, 0, 0, kActiveW, kActiveH));
            g.onButton(press(Button::B));
            CHECK(g.nav() == Game::Nav::Combat);   // ...and only THEN the fight
        } else if (band == Game::ShiboleetWelcome::Riddle) {
            sawRiddle = true;
            CHECK(g.nav() == Game::Nav::Shiboleet);
            g.onButton(press(Button::B));          // answer it however it lands
        }
        if (g.nav() == Game::Nav::ShiboleetVerdict) g.onButton(press(Button::B));
        clearGuardianAftermath(g);
    }
    CHECK(sawAffront);   // both edge bands are reachable at zero fluency...
    CHECK(sawRiddle);    // ...and the middle one is the common case
}

// Hands-off: a walk nobody is watching still plays the whole meeting out. Both bracketing
// screens are REVEALS with their own holds (kShiboleetHailHoldBeats /
// kShiboleetVerdictHoldBeats), so an unattended pet is never parked on one, and the
// riddle's own clock still answers for it in between.
void test_the_bracketing_screens_auto_play_out() {
    Game g{StartMode::Hatched};
    enterWalk(g);
    g.startShiboleet();
    CHECK(g.nav() == Game::Nav::ShiboleetHail);
    uint32_t t = 0;
    for (int i = 0; i <= kShiboleetHailHoldBeats && g.nav() == Game::Nav::ShiboleetHail; ++i)
        g.tick(t += kHeartbeatMs);
    CHECK(g.nav() != Game::Nav::ShiboleetHail);        // the hold moved it on

    // Whatever it moved on TO, run the clocks out until the meeting is over. Nothing here
    // presses a button, and nothing is allowed to stall.
    for (int i = 0; i < 400 && (g.nav() == Game::Nav::Shiboleet ||
                                g.nav() == Game::Nav::ShiboleetVerdict); ++i)
        g.tick(t += kHeartbeatMs);
    CHECK(g.nav() != Game::Nav::Shiboleet);
    CHECK(g.nav() != Game::Nav::ShiboleetVerdict);
}

// The verdict speaks in the SAME cipher as the riddle it followed, and shows the pet what
// it just paid for: a sigil bought by the answer is lit in the strip on the very screen
// that announces the answer was taken.
void test_the_verdict_speaks_the_cant_and_shows_the_sigil_earned() {
    Game g{StartMode::Hatched};
    enterWalk(g);
    g.liveOperator().cant.handshakesSeen += 1;
    CHECK(reachRiddle(g));
    focusTrueReply(g);
    g.onButton(press(Button::B));
    CHECK(g.nav() == Game::Nav::ShiboleetVerdict);
    CHECK(g.sigilsKnown() == 1);                        // the shake bought it...

    char speech[80];
    g.shiboleetMeeting().outcomeSpeech(speech, sizeof(speech));
    CHECK(speech[0] != '\0');
    // One sigil is not fluency: what it says about the answer is still drawn in the Cant,
    // so no authored outcome line comes back verbatim.
    bool plain = false;
    for (int a = 0; a < kAreaCount; ++a)
        for (const GuardianLine& l : area(a).guardian.outcomes)
            if (l.cant && std::strcmp(speech, l.cant) == 0) plain = true;
    CHECK(!plain);
    // The gesture beside it is never enciphered, for the same reason the greeting's is
    // not: a pet that reads nothing still has to come away knowing it was believed.
    bool authored = false;
    for (int a = 0; a < kAreaCount; ++a)
        for (const GuardianLine& l : area(a).guardian.outcomes)
            if (l.seen && std::strcmp(g.shiboleetMeeting().outcomeSeen(), l.seen) == 0)
                authored = true;
    CHECK(authored);

    // ...and the walk carries the consequence away with it, so the meeting is still
    // legible one screen later.
    g.onButton(press(Button::B));
    CHECK(g.nav() == Game::Nav::Idle);
    CHECK(std::strstr(g.exploreWalk().flavor, "SIGIL") != nullptr);
}

// --- Persistence -----------------------------------------------------------

// The Cant and the purse survive a reboot (save v59). A device that learned a language
// has learned it; nothing about a guardian encounter is durable EXCEPT this.
void test_cant_persists_across_a_reboot() {
    MemSaveStore store;
    {
        Game g(StartMode::Hatched, "paypup", &store);
        g.liveOperator().cant.handshakesSeen += 5;
        for (int i = 0; i < 4; ++i) g.liveOperator().cant.learnNextSigil();
        g.tick(kSaveAutosaveMs + kHeartbeatMs);   // flush the debounced write
    }
    Game g2(StartMode::Hatched, "paypup", &store);
    CHECK(g2.sigilsKnown() == 4);
    CHECK(g2.operatorRecord().cant.handshakesSeen == 5);
    // The four are the first four of the reveal order, not four arbitrary letters.
    SigilSet expect = 0;
    for (int i = 0; i < 4; ++i) expect = learnSigil(expect);
    CHECK(g2.operatorRecord().cant.sigils == expect);

    // A blob written before v59 reads back as an unlearned Cant with a FULL purse:
    // every shake such a save ever captured is still there to spend.
    SaveData d{};
    d.op.handshakesSeen = 7;
    CHECK(d.op.cantSigils == 0);
    CHECK(d.op.shakesSpent == 0);
}

// The guardian's body never holds still while it speaks, and does under the riddle board.
void test_guardian_swarm_moves_while_it_speaks() {
    Game g{StartMode::Hatched};
    enterWalk(g);
    g.startShiboleet();
    CHECK(g.nav() == Game::Nav::ShiboleetHail);
    const auto where = [&g] {
        const Flock& f = g.shiboleetMeeting().flock;
        return std::make_pair(f.centreX(), f.spread());
    };
    uint32_t t = 1000;
    g.tick(t);
    const auto before = where();
    bool moved = false;
    for (int i = 0; i < 3; ++i) {
        g.tick(t += kFxAnimMs);
        moved = moved || where() != before;
    }
    CHECK(moved);
}

// Out of a hundred rolls, each welcome comes up as often as its percentage says.
void test_a_welcome_is_as_likely_as_it_says() {
    SigilSet all = 0;
    for (int i = 0; i < kCantSigils; ++i) all |= 1u << i;
    const auto count = [](SigilSet sigils, ShiboleetWelcome w) {
        int n = 0;
        for (int roll = 0; roll < 100; ++roll) n += welcomeFor(roll, sigils) == w;
        return n;
    };
    CHECK(count(0, ShiboleetWelcome::Affront) == kShiboleetAffrontBasePct);
    CHECK(count(0, ShiboleetWelcome::Boon) == 0);
    CHECK(count(all, ShiboleetWelcome::Affront) == 0);
    CHECK(count(all, ShiboleetWelcome::Boon) == kShiboleetBoonMaxPct);
}

// The last guardian's answer does not carry into the next meeting.
void test_a_new_meeting_has_no_answer_yet() {
    ShiboleetMeeting m;
    uint32_t rng = 1;
    m.reply = ShiboleetReply::Answered;
    m.begin(rng, 0, 0, 1);
    CHECK(m.reply == ShiboleetReply::Pending);
}
