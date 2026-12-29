// test_duel.cpp: native gates for a duel that does not go to plan (link_play_duel.cpp): frames
// that repeat, arrive late or are nobody's, a side that leaves, and a screen that is taken
// away. test_pvp.cpp has the duel that goes well and test_flag.cpp the flag it is fought for.
#include "duel_pair.h"

#include "core/net/flag_wire.h"
#include "core/net/pvp_coin.h"
#include "core/ui/duel_card.h"
#include "core/ui/theme.h"  // teamColor

namespace {

// A and B on LINK, each hearing the other. A challenges; having the lower MAC, it hosts.
struct Duel {
    MemSaveStore storeA, storeB;
    Game a{StartMode::Hatched, "paypup", &storeA};
    Game b{StartMode::Hatched, "pingcub", &storeB};
    uint32_t t = 1000;

    Duel() {
        std::strcpy(b.liveOperator().hackerTag, "BEA");
        b.seedRng(0x5EED);
        a.setLocalRadioMac(kMacA);
        b.setLocalRadioMac(kMacB);
        tick(0);
        enterHackerSlot(a, HackerSlotId::Link);
        enterHackerSlot(b, HackerSlotId::Link);
        hearBeacon(a, kMacB, "OPERATOR_B");
        hearBeacon(b, kMacA, "OPERATOR_A");
    }
    void tick(uint32_t ms) {
        a.tick(t += ms);
        b.tick(t);
    }
    int toA() { return relayPvp(b, kMacB, a, kMacA); }
    int toB() { return relayPvp(a, kMacA, b, kMacB); }
    void invite() { CHECK(a.linkPlay().challenge(a, packPeerKey(kMacB))); }
    void accept() {                       // both know the fighters; A waits on STARTED
        invite();
        toB();
        b.linkPlay().accept(b);
        toA();
        CHECK(a.linkPlay().phase() == PvpPhase::Arming && b.linkPlay().phase() == PvpPhase::Arming);
    }
    void fight() {
        accept();
        toB();
        toA();
        CHECK(a.linkPlay().fighting() && b.linkPlay().fighting());
    }
    uint32_t id() const { return a.linkPlay().session()->id; }
};

}  // namespace

// --- Gate: each refusal reaches the challenger as its own line ---
void test_duel_refusals_say_why() {
    const struct { PvpDeclineReason why; const char* line; } kLines[] = {
        {PvpDeclineReason::Refused, "DECLINED"},
        {PvpDeclineReason::Busy, "OPERATOR BUSY"},
        {PvpDeclineReason::NoPet, "THEY HAVE NO PET"},
        {PvpDeclineReason::Mismatch, "BUILD MISMATCH"},
        {PvpDeclineReason::FlagGone, "FLAG ALREADY BANKED"}};
    Duel d;
    for (const auto& l : kLines) {
        d.invite();
        CHECK(d.a.linkPlay().status()[0] == '\0');      // the last answer is not this one's
        sent(d.a);
        CHECK(hear(d.a, kMacB, declineOf(d.id(), l.why)));
        CHECK(said(d.a, l.line));
        CHECK(sent(d.a).empty());                        // they know: nothing to tell them
    }
    // Too late once they have accepted.
    d.accept();
    CHECK(!hear(d.a, kMacB, declineOf(d.id(), PvpDeclineReason::Busy)));
    CHECK(d.a.linkPlay().phase() == PvpPhase::Arming);
}

// --- Gate: a challenge this device cannot take is answered with the reason ---
void test_duel_turns_down_what_it_cannot_fight() {
    const PvpFighter rival = fighterOf(Game{StartMode::Hatched, "pingcub"});
    {
        Duel d;
        Frame old = inviteOf(5, rival);
        CHECK(old[kPvpHeaderSize] == kPvpRulesVersion);
        --old[kPvpHeaderSize];
        CHECK(!hear(d.a, kMacB, old) && declined(d.a, PvpDeclineReason::Mismatch));
        // The same build check on the answer to a challenge of ours.
        d.invite();
        sent(d.a);
        Frame answer = acceptOf(d.id(), rival, 9);
        --answer[kPvpHeaderSize];
        CHECK(hear(d.a, kMacB, answer) && said(d.a, "BUILD MISMATCH"));
        const auto told = sent(d.a);
        CHECK(told.size() == 1 && told[0].type == PvpFrameType::Bye);
    }
    {
        Duel d;
        d.a.livePet().creature = nullptr;
        CHECK(!hear(d.a, kMacB, inviteOf(5, rival)) && declined(d.a, PvpDeclineReason::NoPet));
    }
    {   // A pet that left while the prompt was up.
        Duel d;
        d.invite();
        d.toB();
        d.b.livePet().creature = nullptr;
        d.b.linkPlay().accept(d.b);
        CHECK(said(d.b, "NO PET TO FIGHT"));
        d.toA();
        CHECK(said(d.a, "THEY HAVE NO PET"));
    }
    {   // No radio address: nothing to pick a host by.
        Game g{StartMode::Hatched};
        g.tick(1000);
        enterHackerSlot(g, HackerSlotId::Link);
        CHECK(!hear(g, kMacB, inviteOf(5, rival)) && declined(g, PvpDeclineReason::Busy));
    }
    {   // A third operator does not take the place of a duel already being answered.
        Duel d;
        d.invite();
        d.toB();
        CHECK(!hear(d.b, kMacC, inviteOf(5, rival)) && declined(d.b, PvpDeclineReason::Busy));
        CHECK(d.b.linkPlay().phase() == PvpPhase::Invited &&
              d.b.linkPlay().session()->id == d.id());
        // Nor does a second challenge from the operator already duelling.
        d.b.linkPlay().accept(d.b);
        d.toA();
        CHECK(!hear(d.a, kMacB, inviteOf(6, rival)));
        CHECK(d.a.linkPlay().phase() == PvpPhase::Arming && d.id() != 6);
    }
    {   // Nor of one still waiting on its answer: only the operator being asked can cross it.
        Duel d;
        d.invite();
        sent(d.a);
        const uint32_t asked = d.id();
        CHECK(!hear(d.a, kMacC, inviteOf(5, rival)) && declined(d.a, PvpDeclineReason::Busy));
        CHECK(d.a.linkPlay().phase() == PvpPhase::Inviting && d.id() == asked);
    }
    {   // Not even a chase for a flag, while the fight is still on.
        Duel d;
        d.fight();
        sent(d.a);
        const uint32_t fought = d.id();
        captureFlag(d.a, d.t);
        const uint32_t nonce = d.a.linkPlay().flag()->nonce;
        const PvpStake stake{nonce, flagProof(apKey(), nonce, 6)};
        CHECK(!hear(d.a, kMacC, inviteOf(6, rival, stake)));
        CHECK(declined(d.a, PvpDeclineReason::Busy));
        CHECK(d.a.linkPlay().fighting() && d.id() == fought);
    }
}

// --- Gate: what a challenge needs before anything is sent ---
void test_duel_challenge_needs_a_rival_and_a_pet() {
    Duel own;
    hearBeacon(own.a, kMacA, "ECHO");             // its own beacon, back off a wall
    CHECK(!own.a.linkPlay().challenge(own.a, packPeerKey(kMacA)));
    own.invite();                                 // each side brings a coin of its own
    own.toB();
    own.b.linkPlay().accept(own.b);
    CHECK(sent(own.b).at(0).coin != 0);

    Duel d;
    CHECK(!d.a.linkPlay().challenge(d.a, packPeerKey(kMacC)));   // never heard
    CHECK(!d.a.linkPlay().challenge(d.a, 0) && sent(d.a).empty());
    d.invite();
    const uint32_t first = d.id();
    CHECK(!d.a.linkPlay().challenge(d.a, packPeerKey(kMacB)) && d.id() == first);
    d.a.linkPlay().cancel(d.a);
    sent(d.a);
    d.a.livePet().creature = nullptr;
    CHECK(!d.a.linkPlay().challenge(d.a, packPeerKey(kMacB)));
    CHECK(said(d.a, "NO PET TO FIGHT") && sent(d.a).empty());

    Game deaf{StartMode::Hatched};                               // no radio address of its own
    deaf.tick(1000);
    hearBeacon(deaf, kMacB, "OPERATOR_B");
    CHECK(!deaf.linkPlay().challenge(deaf, packPeerKey(kMacB)));
}

// --- Gate: a frame that belongs to nobody here changes nothing ---
void test_duel_ignores_frames_that_are_not_its_own() {
    Duel d;
    CHECK(!hear(d.a, kMacA, inviteOf(5, fighterOf(d.b))));       // its own, heard back
    CHECK(!d.a.linkPlay().session() && sent(d.a).empty());
    d.invite();
    CHECK(!hear(d.a, kMacB, bye(d.id() + 1)));                   // another duel's
    CHECK(!hear(d.a, kMacC, bye(d.id())));                       // another operator's
    CHECK(d.a.linkPlay().phase() == PvpPhase::Inviting);
}

// --- Gate: a frame out of turn is dropped, and a repeat does not restart anything ---
void test_duel_frames_count_once_and_in_turn() {
    Duel d;
    d.invite();
    d.toB();
    d.b.linkPlay().decline(d.b);                                 // clear B's outbox of a duel
    d.toA();
    d.invite();
    d.toB();
    const uint32_t id = d.id();
    const PvpFighter rival = fighterOf(d.b);
    CHECK(!hear(d.b, kMacA, startOf(id, 1, 1)));                 // B has not said yes
    CHECK(d.b.linkPlay().phase() == PvpPhase::Invited);
    d.b.linkPlay().accept(d.b);
    const uint32_t coin = d.b.linkPlay().session()->coin;
    d.b.linkPlay().accept(d.b);                                  // answered already
    d.b.linkPlay().decline(d.b);
    CHECK(d.b.linkPlay().phase() == PvpPhase::Arming &&
          d.b.linkPlay().session()->coin == coin);
    CHECK(!hear(d.b, kMacA, started(id)) && d.b.linkPlay().phase() == PvpPhase::Arming);
    d.toA();
    const uint32_t seed = d.a.linkPlay().session()->seed;
    CHECK(!hear(d.a, kMacB, acceptOf(id, rival, coin + 1)));     // the coins are settled
    CHECK(d.a.linkPlay().session()->seed == seed);
    CHECK(!hear(d.a, kMacB, startOf(id, 1, 1)));                 // A sends START, not B
    CHECK(d.a.linkPlay().phase() == PvpPhase::Arming);
    d.toB();
    d.toA();
    CHECK(d.a.linkPlay().fighting() && d.b.linkPlay().fighting());
    // STARTED again, mid-fight: the versus card does not come back.
    d.tick(kCombatAnimMs);
    const int left = d.a.fight().introLeft;
    CHECK(left < kDuelIntroSteps);
    CHECK(!hear(d.a, kMacB, started(id)) && d.a.fight().introLeft == left);
    // A repeated START is answered in the fight and on the verdict alike.
    const Frame again = startOf(id, d.a.linkPlay().session()->coin, 0);
    for (const bool over : {false, true}) {
        if (over) playDuelOut(d.b);
        sent(d.b);
        CHECK(!hear(d.b, kMacA, again));
        const auto answer = sent(d.b);
        CHECK(answer.size() == 1 && answer[0].type == PvpFrameType::Started);
    }
    // The verdict outlasts an opponent who has gone.
    CHECK(!hear(d.b, kMacA, bye(id)) && d.b.linkPlay().phase() == PvpPhase::Result);
}

// --- Gate: C answers a challenge as it goes down, and is nobody's step or cancel ---
void test_c_refuses_a_challenge_on_the_press() {
    Duel d;
    d.invite();
    d.toB();
    CHECK(d.b.linkPlay().phase() == PvpPhase::Invited);
    d.b.onButton(press(Button::A));                      // no stray press answers
    CHECK(d.b.linkPlay().phase() == PvpPhase::Invited && sent(d.b).empty());
    d.b.onButton(press(Button::C));
    CHECK(d.b.linkPlay().phase() == PvpPhase::Idle && d.b.linkScreenOpen());
    CHECK(declined(d.b, PvpDeclineReason::Refused));
}

// --- Gate: a START must reveal the coin it was promised with, and the same fight ---
void test_duel_start_must_match_what_was_promised() {
    for (const bool swapsCoin : {true, false}) {
        Duel d;
        d.accept();
        const PvpSession& s = *d.b.linkPlay().session();
        const uint32_t coin = d.a.linkPlay().session()->coin + (swapsCoin ? 1 : 0);
        const uint32_t commit = pvpCommitHash(pvpSeedFromCoins(coin, s.coin), s.remote, s.local);
        sent(d.b);
        CHECK(hear(d.b, kMacA, startOf(s.id, coin, commit + (swapsCoin ? 0 : 1))));
        CHECK(said(d.b, "FIGHT DESYNC"));
        const auto told = sent(d.b);
        CHECK(told.size() == 1 && told[0].type == PvpFrameType::Bye);
    }
}

// --- Gate: leaving, or running out of patience, tells the other side ---
void test_duel_leaving_tells_the_other_side() {
    {
        Duel d;
        d.invite();
        d.toB();
        d.a.linkPlay().cancel(d.a);
        d.toB();
        CHECK(said(d.a, "") && said(d.b, "OPPONENT LEFT"));
        // The next challenge does not open under the last one's line.
        d.invite();
        d.toB();
        CHECK(d.b.linkPlay().phase() == PvpPhase::Invited && d.b.linkPlay().status()[0] == '\0');
    }
    {
        Duel d;
        d.invite();
        d.toB();
        d.a.tick(d.t += kPvpInviteTimeoutMs);
        CHECK(said(d.a, "NO ANSWER"));
        d.toB();
        CHECK(said(d.b, "OPPONENT LEFT"));
    }
    {
        Duel d;
        d.invite();
        d.toB();
        d.b.tick(d.t += kPvpInviteTimeoutMs);
        CHECK(said(d.b, "CHALLENGE EXPIRED"));
    }
    {   // A flag chase may be given up only while nobody has answered it.
        Game a{StartMode::Hatched, "paypup"}, b{StartMode::Hatched, "pingcub"};
        stageContest(a, b, 1000);
        CHECK(b.linkPlay().challenge(b, packPeerKey(kMacA)) && b.linkPlay().session()->staked());
        b.linkPlay().cancel(b);
        CHECK(!b.linkPlay().session());
    }
}

// --- Gate: an unanswered frame repeats at its interval, not on every tick ---
void test_duel_repeats_at_its_interval() {
    Duel d;
    d.invite();
    CHECK(sent(d.a).size() == 1);
    for (int round = 0; round < 3; ++round) {
        for (uint32_t ms = 0; ms + 10 < kPvpRetryMs; ms += 10) d.a.tick(d.t += 10);
        CHECK(sent(d.a).empty());
        d.a.tick(d.t += 10);
        CHECK(sent(d.a).size() == 1);
    }
}

// --- Gate: the rival goes by the name its own fighter carries, or the one it beaconed ---
void test_duel_names_the_rival() {
    Duel d;
    d.invite();
    CHECK(std::strcmp(d.a.linkPlay().session()->peerTag, "OPERATOR_B") == 0);
    d.toB();
    d.b.linkPlay().accept(d.b);
    d.toA();
    CHECK(std::strcmp(d.a.linkPlay().session()->peerTag, "BEA") == 0);

    Duel blank;
    blank.b.liveOperator().hackerTag[0] = '\0';
    blank.accept();
    CHECK(std::strcmp(blank.a.linkPlay().session()->peerTag, "OPERATOR_B") == 0);

    // The card gives each side its own pet, tag and crew.
    int row = 0;                                  // any crew off the team a card starts on
    while (crew(row)->team == DuelCardSide{}.team) ++row;
    d.b.liveOperator().crewIndex = row;
    DuelCardSide local, rival;
    d.b.linkPlay().sides(d.b, &local, &rival);
    CHECK(std::strcmp(local.tag, d.b.operatorRecord().hackerTag) == 0);
    CHECK(std::strcmp(rival.tag, d.b.linkPlay().session()->peerTag) == 0);
    CHECK(std::strcmp(local.petName, d.b.petRecord().creature->displayName) == 0);
    CHECK(std::strcmp(rival.petName, d.a.petRecord().creature->displayName) == 0);
    CHECK(local.team == crew(row)->team);
    CHECK(std::strcmp(local.crewName, crew(row)->displayName) == 0);
}

// --- Gate: each step of a challenge is on the screen without waiting for a press ---
void test_duel_steps_are_drawn_as_they_land() {
    Duel d;
    const auto drawn = [&](Game& g) { return g.tick(d.t); };
    drawn(d.a), drawn(d.b);
    CHECK(!drawn(d.a) && !drawn(d.b));            // settled
    d.invite();
    CHECK(drawn(d.a));
    d.toB();
    CHECK(drawn(d.b));
    d.b.linkPlay().accept(d.b);
    CHECK(drawn(d.b));
    d.toA();
    CHECK(drawn(d.a));
    CHECK(hear(d.b, kMacA, bye(d.b.linkPlay().session()->id)) && drawn(d.b));
}

// --- Gate: a duel is heard, logged and counted, each side its own way ---
void test_duel_is_heard_and_remembered() {
    for (const bool draw : {false, true}) {
        Duel d;
        if (draw) {
            intoEgg(d.a);
            intoEgg(d.b);
        }
        RecordingSound inA, inB;
        d.a.setSoundOut(&inA);
        d.b.setSoundOut(&inB);
        d.a.setSoundMode(SoundMode::All);
        d.b.setSoundMode(SoundMode::All);
        std::strcpy(d.a.liveOperator().hackerTag, "ADA");
        d.a.setHomeNetwork(apKey(), "HOMENET");
        CHECK(d.a.joinCrew(0));
        d.invite();
        CHECK(!d.b.linkPlay().takeScreenWake());
        d.toB();
        CHECK(inB.count(Sound::Challenge) == 1 && inA.count(Sound::Challenge) == 0);
        CHECK(d.b.linkPlay().takeScreenWake());
        d.b.linkPlay().accept(d.b);
        d.toA();
        d.toB();
        d.toA();
        CHECK(inA.count(Sound::Versus) == 1 && inB.count(Sound::Versus) == 1);
        CHECK(earned(d.a, ach::kFirstDuel) && earned(d.b, ach::kFirstDuel));
        DuelCardSide ours, theirs;
        d.a.linkPlay().sides(d.a, &ours, &theirs);
        CHECK(ours.crewName && std::strcmp(ours.crewName, crew(0)->displayName) == 0);
        CHECK(earned(d.a, ach::kHashCollision) == draw);     // two of one creature
        for (Game* g : {&d.a, &d.b}) {
            CHECK(g->saveNow());
            playDuelOut(*g);
            const PvpSession& s = *g->linkPlay().session();
            CHECK(!s.won() || g->saveSchedule().dirty());
            const RecordingSound& in = g == &d.a ? inA : inB;
            CHECK((s.end == DuelEnd::Drawn) == draw);
            CHECK(g->linkPlay().session()->verdict() == (draw    ? DuelVerdict::Draw
                                              : s.won() ? DuelVerdict::Won
                                                      : DuelVerdict::Lost));
            CHECK(in.count(Sound::BattleWin) == (s.won() ? 1 : 0));
            CHECK(in.count(Sound::BattleLose) == (s.won() ? 0 : 1));
            CHECK(newestLogIs(*g, s.won() ? LogEventType::CombatWon : LogEventType::CombatLost,
                              fmt("%s %s", draw ? "DREW WITH" : s.won() ? "BEAT" : "LOST TO",
                                  g == &d.a ? "BEA" : "ADA").c_str()));
            CHECK(g->operatorRecord().tallies.pvpWins == (s.won() ? 1 : 0));
        }
        CHECK(draw || d.a.linkPlay().session()->won() != d.b.linkPlay().session()->won());
    }
}

// --- Gate: the card says who each side is, and ends with the loser gone and the flag kept ---
void test_the_duel_card_names_both_sides_and_moves_the_flag() {
    const ContentRegistry reg = ContentRegistry::embedded();
    const DuelCardSide local{reg.creatureSprite(*reg.creature("paypup")), "ADA", "Paypup",
                             "NEAR", CrewTeam::Blue};
    const DuelCardSide rival{reg.creatureSprite(*reg.creature("phishlet")), "BEA", "Phishlet",
                             "FAR", CrewTeam::Red};
    const auto captions = [](const Framebuffer& fb, const DuelCardSide& s, int y0, int y1) {
        int x = 0, y = 0;
        const bool name = finds(fb, s.petName, palColor(Pal::INK_DIM), &x, &y) && y >= y0 && y < y1;
        const bool crewed = finds(fb, s.crewName, teamColor(s.team), &x, &y) && y >= y0 && y < y1;
        // The side's badge, just ahead of the crew.
        bool badge = false;
        for (int gy = y - 3; gy < y + kLineH; ++gy)
            for (int gx = x - 16; gx < x - 2; ++gx) badge |= fb.get(gx, gy) == teamColor(s.team);
        return name && crewed && badge;
    };
    const auto intro = [&](int step, bool flag, bool caught) {
        DuelIntroView v{local, rival};
        v.level = 7;
        v.flag = flag;
        v.caught = caught;
        v.step = step;
        return drawn([&](Framebuffer& fb) { drawDuelIntro(fb, v); });
    };
    // The rival over you, and the strip only once both have slid in.
    const Framebuffer in = intro(20, false, false);
    CHECK(captions(in, rival, 0, 99) && captions(in, local, 125, kActiveH));
    CHECK(in.get(1, 100) == palColor(Pal::ACCENT));
    CHECK(intro(20, true, false).get(1, 100) == palColor(Pal::WARN));
    CHECK(intro(20, true, true).get(1, 100) == palColor(Pal::HOT));
    CHECK(intro(1, false, false).get(1, 100) != palColor(Pal::ACCENT));

    // The operator's tag leads, and a side with no crew leaves that line out, badge and all.
    DuelIntroView alone{local, rival};
    alone.step = 20;
    alone.rival.crewName = "";
    const Framebuffer crewless = drawn([&](Framebuffer& fb) { drawDuelIntro(fb, alone); });
    CHECK(!finds(crewless, rival.crewName, teamColor(rival.team)));
    for (int y = 0; y < 99; ++y)
        for (int x = 0; x < 100; ++x) CHECK(crewless.get(x, y) != teamColor(rival.team));
    alone.rival.tag = "";
    const Framebuffer tagless = drawn([&](Framebuffer& fb) { drawDuelIntro(fb, alone); });
    int nameX = 0, nameY = 0;
    CHECK(finds(crewless, rival.petName, palColor(Pal::INK_DIM), &nameX, &nameY));
    CHECK(regionDiffers(crewless, tagless, 0, nameY - kLineH, 60, nameY - 2));

    // A name long enough to reach a big pet is not lost against it.
    for (const CreatureDef* c : reg.allCreatures()) {
        DuelIntroView wide{local, rival};
        wide.step = 20;
        wide.rival.sprite = wide.local.sprite = reg.creatureSprite(*c);
        wide.rival.petName = "SIXTEEN LETTERS.";
        wide.local.petName = "THE LONGEST NAME";
        const Framebuffer fb = drawn([&](Framebuffer& f) { drawDuelIntro(f, wide); });
        for (const char* name : {wide.rival.petName, wide.local.petName}) {
            int x = 0, y = 0;
            CHECK(finds(fb, name, palColor(Pal::INK_DIM), &x, &y));
            for (int j = 0; j < kFontH; ++j)
                for (int i = 0; i < textWidth(name); ++i) {
                    const Rgb565 px = fb.get(x + i, y + j);
                    CHECK(px == palColor(Pal::INK_DIM) || px == palColor(Pal::PAPER));
                }
        }
    }

    // Pets stand on opposite edges: the rival's right of its captions, yours left.
    const auto standing = [](const Framebuffer& fb, bool rivals) {
        const int x0 = rivals ? 140 : 8, y0 = rivals ? 20 : 150;
        return regionDiffers(fb, drawn([](Framebuffer&) {}), x0, y0, x0 + 70, y0 + 60);
    };
    const auto flagAt = [](const Framebuffer& fb, bool rivals) {
        const int x = rivals ? 16 : kActiveW - 46, y = rivals ? 55 : 133;
        int cloth = 0;
        for (int fy = y; fy < y + 36; ++fy)
            for (int fx = x; fx < x + 30; ++fx) cloth += fb.get(fx, fy) == palColor(Pal::WARN);
        return cloth > 60 && fb.get(x, y + 35) == palColor(Pal::INK);   // ...and its pole
    };
    const struct { DuelVerdict verdict; int winner; int flagFrom, flagTo; bool locked; } kEnds[] = {
        {DuelVerdict::Won, +1, 0, 0, false},           {DuelVerdict::Lost, -1, 0, 0, false},
        {DuelVerdict::Draw, 0, 0, 0, false},           {DuelVerdict::FlagTaken, +1, -1, +1, false},
        {DuelVerdict::FlagMissed, -1, -1, -1, true},   {DuelVerdict::FlagLost, -1, +1, -1, true},
        {DuelVerdict::FlagDefended, +1, +1, +1, false},
    };
    for (const auto& e : kEnds) {
        const auto at = [&](int step) {
            DuelVerdictView v{local, rival};
            v.verdict = e.verdict;
            v.step = step;
            return drawn([&](Framebuffer& fb) { drawDuelVerdict(fb, v); });
        };
        const Framebuffer first = at(0), last = at(kDuelVerdictSteps);
        CHECK(standing(first, true) && standing(first, false));
        CHECK(standing(last, true) == (e.winner <= 0));
        CHECK(standing(last, false) == (e.winner >= 0));
        CHECK(captions(last, rival, 0, 99) && captions(last, local, 125, kActiveH));
        for (const bool rivals : {true, false}) {
            const int side = rivals ? -1 : +1;
            CHECK(flagAt(first, rivals) == (e.flagFrom == side));
            CHECK(flagAt(last, rivals) == (e.flagTo == side));
        }
        // The screen it opens over leaves nothing behind.
        Framebuffer over(kActiveW, kActiveH);
        over.clear(palColor(Pal::HOT));
        DuelVerdictView v{local, rival};
        v.verdict = e.verdict;
        drawDuelVerdict(over, v);
        CHECK(sameFrame(over, first));
        CHECK(finds(last, "LOCKED OUT", palColor(Pal::WARN)) == e.locked);
        CHECK(!finds(first, "LOCKED OUT", palColor(Pal::WARN)));
    }
}

// --- Gate: the verdict card runs once, repaints as it goes, and waits to be read ---
void test_duel_verdict_waits_to_be_read() {
    Duel d;
    d.fight();
    d.a.tick(d.t += kRadioScreenDefocusMs);       // a fight nobody pressed a button in
    playDuelOut(d.a);
    int was = d.a.linkPlay().session()->verdictStep;
    CHECK(was == 0);
    for (int ticks = 0; was < kDuelVerdictSteps && ticks < 1000; ++ticks) {
        const bool drawn = d.a.tick(d.t += 5);
        const int step = d.a.linkPlay().session()->verdictStep;
        CHECK(step == was || (step == was + 1 && drawn));
        was = step;
    }
    CHECK(was == kDuelVerdictSteps);
    playDuelOut(d.b);                             // each side reads its own end of it
    for (int i = 0; i <= kDuelVerdictSteps; ++i) d.b.tick(d.t += kHeartbeatMs);
    CHECK(d.a.linkPlay().session()->verdict() != d.b.linkPlay().session()->verdict());
    CHECK(rendered(d.a).get(1, 100) != rendered(d.b).get(1, 100));
    d.a.tick(d.t += kFlagVerdictHoldMs);          // nobody was cut in on: it stays
    CHECK(d.a.linkPlay().phase() == PvpPhase::Result && d.a.linkScreenOpen());

    Duel e;
    e.fight();
    playDuelOut(e.a);
    e.a.onButton(press(Button::A));               // finishes the card
    CHECK(e.a.linkPlay().session()->verdictStep == kDuelVerdictSteps);
    e.a.tick(e.t += 1);
    CHECK(e.a.linkPlay().session()->verdictStep == kDuelVerdictSteps);
    e.a.onButton(press(Button::A));               // closes it
    CHECK(!e.a.linkPlay().session() && e.a.linkScreenOpen());
}

// --- Gate: a verdict on screen turns away a friendly, and never shields a flag ---
void test_duel_verdict_is_no_place_to_hide() {
    Duel d;
    d.fight();
    playDuelOut(d.a);
    sent(d.a);
    CHECK(!hear(d.a, kMacC, inviteOf(5, fighterOf(d.b))) && declined(d.a, PvpDeclineReason::Busy));
    CHECK(d.a.linkPlay().phase() == PvpPhase::Result);
    captureFlag(d.a, d.t);
    const uint32_t nonce = d.a.linkPlay().flag()->nonce;
    CHECK(hear(d.a, kMacC, inviteOf(6, fighterOf(d.b), {nonce, flagProof(apKey(), nonce, 6)})));
    CHECK(d.a.linkPlay().session()->id == 6 && d.a.linkPlay().session()->caught());
}

// --- Gate: a Lockout that takes the screen ends a friendly duel, whichever frame is next ---
void test_duel_ends_when_its_screen_is_taken() {
    {   // the target, waiting on START
        Duel d;
        d.accept();
        lockOut(d.b, d.t += kHeartbeatMs);
        d.toB();
        CHECK(said(d.b, "DUEL INTERRUPTED") && d.b.nav() == Nav::ModalLockout);
        d.toA();
        CHECK(said(d.a, "OPPONENT LEFT"));
    }
    {   // mid-fight: only the watching is lost
        Duel d;
        d.fight();
        lockOut(d.a, d.t += kHeartbeatMs);
        d.a.tick(d.t += kHeartbeatMs);
        CHECK(said(d.a, "DUEL INTERRUPTED") && d.b.linkPlay().fighting());
    }
    {   // the challenger, waiting on STARTED
        Duel d;
        d.accept();
        lockOut(d.a, d.t += kHeartbeatMs);
        d.toB();
        CHECK(d.b.linkPlay().fighting());
        d.toA();
        CHECK(said(d.a, "DUEL INTERRUPTED") && d.a.nav() == Nav::ModalLockout);
        CHECK(d.b.linkPlay().fighting());          // the other side plays its copy out
    }
}

// --- Gate: a chaser whose screen is taken still gets the flag it won ---
void test_flag_is_won_unwatched() {
    Game a{StartMode::Hatched, "paypup"}, b{StartMode::Hatched, "pingcub"};
    for (int& p : b.livePet().statPoints) p = 40;
    stageContest(a, b, 1000);
    CHECK(b.linkPlay().challenge(b, packPeerKey(kMacA)));
    relayPvp(b, kMacB, a, kMacA);
    relayPvp(a, kMacA, b, kMacB);
    lockOut(b, 1000 + kHeartbeatMs);
    relayPvp(b, kMacB, a, kMacA);
    CHECK(!b.linkPlay().flag() && !a.linkPlay().flag());
    relayPvp(a, kMacA, b, kMacB);
    CHECK(said(b, "DUEL INTERRUPTED") && b.linkPlay().flag());
    CHECK(b.operatorRecord().tallies.flagsTaken == 1);
}

// --- Gate: a caught holder whose fight is taken from the screen still settles it ---
void test_flag_settles_when_its_fight_is_taken() {
    Game a{StartMode::Hatched, "paypup"}, b{StartMode::Hatched, "pingcub"};
    for (int& p : a.livePet().statPoints) p = 40;
    stageContest(a, b, 1000);
    uint32_t t = 1000;
    tapC(a);
    a.onButton(chordAC());
    enterSlot(a, SubmenuId::Maint);
    CHECK(b.linkPlay().challenge(b, packPeerKey(kMacA)));
    relayPvp(b, kMacB, a, kMacA);
    relayPvp(a, kMacA, b, kMacB);
    relayPvp(b, kMacB, a, kMacA);
    CHECK(a.linkPlay().fighting());
    lockOut(a, t += kHeartbeatMs);
    a.tick(t += kHeartbeatMs);
    CHECK(a.operatorRecord().tallies.flagsDefended == 1);
    // The Lockout owns the device now: the menu the fight cut into does not come back.
    CHECK(!a.linkPlay().session() && a.nav() == Nav::ModalLockout);
}

// --- Gate: a decided flag fight waiting for the screen outlasts a goodbye ---
void test_flag_fight_in_waiting_outlasts_a_goodbye() {
    Game a{StartMode::Hatched, "paypup"}, b{StartMode::Hatched, "pingcub"};
    stageContest(a, b, 1000);
    lockOut(a, 1000 + kHeartbeatMs);
    CHECK(b.linkPlay().challenge(b, packPeerKey(kMacA)));
    relayPvp(b, kMacB, a, kMacA);
    relayPvp(a, kMacA, b, kMacB);
    const uint32_t id = b.linkPlay().session()->id;
    relayPvp(b, kMacB, a, kMacA);
    CHECK(a.linkPlay().phase() == PvpPhase::Caught);
    CHECK(!hear(a, kMacB, bye(id)) && a.linkPlay().phase() == PvpPhase::Caught);
}

// --- Gate: two eggs draw, which leaves the flag with its holder ---
void test_flag_drawn_stays_put() {
    Game a{StartMode::Hatched}, b{StartMode::Hatched};
    stageContest(a, b, 1000);
    intoEgg(a);
    intoEgg(b);
    RecordingSound snd;
    a.setSoundOut(&snd);
    a.setSoundMode(SoundMode::All);
    CHECK(b.linkPlay().challenge(b, packPeerKey(kMacA)));
    relayPvp(b, kMacB, a, kMacA);
    relayPvp(a, kMacA, b, kMacB);
    relayPvp(b, kMacB, a, kMacA);
    CHECK(a.linkPlay().fighting() && a.linkPlay().session()->end == DuelEnd::Drawn);
    CHECK(snd.count(Sound::Caught) == 1 && snd.count(Sound::Versus) == 0);
    CHECK(a.linkPlay().flag() &&
          !a.operatorRecord().cant.flagLocked(apKey(), a.lifetimeUptimeMs()));
    CHECK(a.linkPlay().session()->verdict() == DuelVerdict::FlagDefended);
    CHECK(a.linkPlay().takeScreenWake() && logged(a, fmt("CAUGHT BY %s",
                                                         b.operatorRecord().hackerTag).c_str()));
    a.onButton(press(Button::A));
    for (int i = 0; i < 400 && a.linkPlay().fighting(); ++i) a.tick(1000 + i * kHeartbeatMs);
    CHECK(a.operatorRecord().tallies.flagsDefended == 1);
    relayPvp(a, kMacA, b, kMacB);
    CHECK(b.linkPlay().session()->verdict() == DuelVerdict::FlagMissed);
}

// --- Gate: a caught holder gets back the menu it was in, with its time to read it ---
void test_flag_gives_the_menu_back() {
    Game a{StartMode::Hatched, "paypup"}, b{StartMode::Hatched, "pingcub"};
    stageContest(a, b, 1000);
    uint32_t t = 1000;
    tapC(a);
    a.onButton(chordAC());                          // the pet's own face
    enterSlot(a, SubmenuId::Maint);
    const auto face = a.face();
    const int cursor = a.cursor();
    CHECK(b.linkPlay().challenge(b, packPeerKey(kMacA)));
    relayPvp(b, kMacB, a, kMacA);
    relayPvp(a, kMacA, b, kMacB);
    relayPvp(b, kMacB, a, kMacA);
    CHECK(a.linkPlay().fighting());
    a.tick(t += kRadioScreenDefocusMs);
    while (a.linkPlay().fighting()) a.tick(t += kHeartbeatMs);
    CHECK(a.linkPlay().phase() == PvpPhase::Result && a.linkScreenOpen());
    a.tick(t += kFlagVerdictHoldMs);
    CHECK(!a.linkPlay().session() && a.nav() == Nav::Submenu);
    CHECK(a.face() == face && a.cursor() == cursor);
    a.tick(t += kAutoDefocusMs - kHeartbeatMs);
    CHECK(a.nav() == Nav::Submenu);
}

// --- Gate: what a device says about itself, and what hearing one leaves behind ---
void test_hello_says_who_is_here() {
    Game g{StartMode::Hatched, "paypup"};
    g.setHomeNetwork(apKey(), "HOMENET");
    g.liveOperator().hackerRank = 260;
    PeerHello h;
    for (int i = 0; i < kCrewCount; ++i) {
        CHECK(g.joinCrew(i));
        h = g.peerHello();
        CHECK(std::strcmp(h.crewName, crew(i)->displayName) == 0 && h.team == crew(i)->team);
    }
    CHECK(h.rank == 255 && h.stage == static_cast<uint8_t>(g.pet()->stage));
    CHECK(std::strcmp(h.petName, g.pet()->displayName) == 0);

    hearBeacon(g, kMacB, "OPERATOR_B");
    CHECK(newestLogIs(g, LogEventType::ItemGained, "OPERATOR_B"));
    hearBeacon(g, kMacC, "");
    CHECK(newestLogIs(g, LogEventType::ItemGained, "UNKNOWN OP"));
}

// --- Gate: STARTED waits for the loss to reach flash, so a reboot cannot keep the flag ---
void test_flag_loss_is_saved_before_it_is_admitted() {
    RefusingSaveStore store;
    Game a{StartMode::Hatched, "paypup", &store}, b{StartMode::Hatched, "pingcub"};
    for (int& p : b.livePet().statPoints) p = 40;
    stageContest(a, b, 1000);
    CHECK(b.linkPlay().challenge(b, packPeerKey(kMacA)));
    relayPvp(b, kMacB, a, kMacA);
    relayPvp(a, kMacA, b, kMacB);
    store.refuse = true;
    relayPvp(b, kMacB, a, kMacA);
    CHECK(!a.linkPlay().flag() && sent(a).empty());
    store.refuse = false;
    b.tick(1000 + kPvpRetryMs);                      // asked again, and now it can say so
    relayPvp(b, kMacB, a, kMacA);
    const auto answer = sent(a);
    CHECK(answer.size() == 1 && answer[0].type == PvpFrameType::Started);
}

// --- Gate: a LINK choice is written without waiting for the next autosave ---
void test_link_choice_is_saved_soon() {
    MemSaveStore store;
    Game g(StartMode::Hatched, "paypup", &store);
    g.tick(1000);
    g.tick(1000 + kSaveAutosaveMs);                  // whatever start-up left to write
    g.setLinkMode(LinkMode::Responsive);
    g.tick(1001 + kSaveAutosaveMs);
    g.tick(1001 + kSaveAutosaveMs + kSaveDebounceMs);
    CHECK(Game(StartMode::Hatched, "paypup", &store).settingsRecord().link ==
          LinkMode::Responsive);
}

// --- Gate: a sweep that has finished is not asked for again ---
void test_a_finished_sweep_is_not_asked_for_again() {
    Game g{StartMode::Hatched, "paypup"};
    captureFlag(g, 1000);
    g.setLinkMode(LinkMode::On);
    g.tick(1000 + kFlagSweepMs);
    CHECK(g.airwaves().networks().sweepAsked());
    g.noteScanSweepDone();
    CHECK(!g.airwaves().networks().sweepAsked());
}

// --- Gate: a pet lost before its flag fight is shown leaves nothing to show ---
void test_flag_fight_ends_with_its_pet() {
    Game a{StartMode::Hatched, "paypup"}, b{StartMode::Hatched, "pingcub"};
    a.setLocalRadioMac(kMacA);
    b.setLocalRadioMac(kMacB);
    a.model().setCareMistakes(kCareDying);
    uint32_t t = 1000;
    for (int i = 0; i < 10 && a.nav() != Nav::ModalCSF; ++i) a.tick(t += kHeartbeatMs);
    for (int i = 0; i < 10 && a.nav() != Nav::ModalCSF; ++i) a.tick(t += kCsfDyingGraceMs);
    CHECK(a.nav() == Nav::ModalCSF);
    captureFlag(a, t);
    b.tick(t);
    b.setAuditMode(AuditMode::ScanCapture);
    b.registerNetwork(kAp, "HOMENET");
    hearHello(b, a, kMacA);
    CHECK(b.linkPlay().challenge(b, packPeerKey(kMacA)));
    relayPvp(b, kMacB, a, kMacA);
    relayPvp(a, kMacA, b, kMacB);
    relayPvp(b, kMacB, a, kMacA);
    CHECK(a.nav() == Nav::ModalCSF && said(a, "DUEL INTERRUPTED"));
    CHECK(logged(a, "LOST THE FLAG"));
}

// --- Gate: the home flag alert opens LINK on the operator holding it ---
void test_flag_alert_lands_on_its_holder() {
    Game a{StartMode::Hatched, "paypup"}, g{StartMode::Hatched, "pingcub"};
    a.setLocalRadioMac(kMacC);
    g.setLocalRadioMac(kMacA);
    g.setLinkMode(LinkMode::Responsive);
    g.setHomeNetwork(apKey(), "HOMENET");
    g.tick(1000);
    captureFlag(a, 1000);
    hearBeacon(g, kMacB, "OPERATOR_B");           // nearest the top of the list
    hearHello(g, a, kMacC);
    constexpr uint8_t kMacD[6] = {0x02, 0, 0, 0, 0, 0x04};
    hearBeacon(g, kMacD, "OPERATOR_D");           // and one under it
    g.tick(1100);
    CHECK(g.linkPlay().homeFlag());
    tapC(g);                                      // from the carousel's last slot
    g.onButton(chordAC());
    CHECK(g.linkScreenOpen());
    g.onButton(press(Button::B));
    CHECK(g.linkPlay().session() && g.linkPlay().session()->peerKey == packPeerKey(kMacC));
}

// --- Gate: the alert takes the chord only where it is drawn, the habitat ---
void test_flag_alert_leaves_other_chords_alone() {
    Game a{StartMode::Hatched, "paypup"}, g{StartMode::Hatched, "pingcub"};
    a.setLocalRadioMac(kMacC);
    g.setLocalRadioMac(kMacA);
    g.setLinkMode(LinkMode::Responsive);
    g.setHomeNetwork(apKey(), "HOMENET");
    g.tick(1000);
    captureFlag(a, 1000);
    g.onButton(chordAC());
    CHECK(g.face() == Game::Face::Hacker);
    hearHello(g, a, kMacC);
    g.tick(1100);
    CHECK(g.linkPlay().homeFlag());
    g.onButton(chordAC());                        // the Hacker face: back to the pet
    CHECK(!g.linkScreenOpen() && g.face() == Game::Face::Pet);
    enterSlot(g, SubmenuId::Stat);
    g.onButton(chordAC());                        // STAT: the chord means nothing
    CHECK(!g.linkScreenOpen() && g.nav() == Nav::Submenu);
}

// --- Gate: opening LINK in capture mode asks for one sweep, and no other slot does ---
void test_opening_link_asks_for_a_sweep() {
    for (const HackerSlotId slot : {HackerSlotId::Link, HackerSlotId::Peers}) {
        for (const AuditMode mode : {AuditMode::ScanCapture, AuditMode::Off}) {
            Game g{StartMode::Hatched, "paypup"};
            g.setAuditMode(mode);
            CHECK(!g.airwaves().networks().sweepAsked());
            enterHackerSlot(g, slot);
            CHECK(g.airwaves().networks().sweepAsked() ==
                  (slot == HackerSlotId::Link && mode == AuditMode::ScanCapture));
        }
    }
}

// --- Gate: LINK says what went wrong last time, and a held A walks who can be challenged ---
void test_link_says_how_the_last_challenge_ended() {
    Duel d;
    d.accept();
    CHECK(says(d.a, "SYNCING FIGHT", Pal::INK) && says(d.a, "C CANCEL", Pal::ACCENT));
    tapC(d.a);
    d.invite();
    d.toB();
    d.b.linkPlay().decline(d.b);
    d.toA();
    CHECK(d.a.linkPlay().status()[0] && says(d.a, d.a.linkPlay().status(), Pal::WARN));

    static const uint8_t kMacC[6] = {0x02, 0, 0, 0, 0, 0x0C};
    hearBeacon(d.a, kMacC, "OPERATOR_C");
    const Framebuffer top = rendered(d.a);
    d.a.onButton(press(Button::A));
    const Framebuffer second = rendered(d.a);
    CHECK(!sameFrame(top, second));
    d.a.tick(d.t += kListRepeatDelayMs);
    d.a.onButton(lift(Button::A));
    CHECK(!sameFrame(second, rendered(d.a)));
}
