// test_flag.cpp: native gates for the handshake CTF (link_play.h, core/net/flag_wire.h).
#include "duel_pair.h"

#include "core/ui/duel_card.h"
#include "core/net/flag_wire.h"

namespace {

int sealedCaches(const Game& g) {
    return g.inventory().count("sealed_cache_uncommon") +
           g.inventory().count("sealed_cache_rare") + g.inventory().count("sealed_cache_epic");
}

}  // namespace

// What LINK offers for a flag: CONTEST on one this device can chase, a plain FIGHT and a dim
// FLAG on one it cannot. The chase is named for what it is, and once it is answered there is
// no way out to offer.
void test_link_names_the_flag_it_can_chase() {
    Game a{StartMode::Hatched, "paypup"};
    Game b{StartMode::Hatched, "pingcub"};
    stageContest(a, b, 1000);
    CHECK(says(b, "FLAG", Pal::ACCENT) && hints(b, "A NEXT  B CONTEST  C BACK", Pal::INK));
    b.liveOperator().cant.lockFlag(apKey(), 1000, b.lifetimeUptimeMs());
    CHECK(says(b, "FLAG", Pal::INK_DIM) && hints(b, "A NEXT  B FIGHT  C BACK", Pal::INK));
    b.liveOperator().cant = {};
    tapB(b);
    CHECK(says(b, "CHASING THE FLAG", Pal::INK) && hints(b, "C CANCEL", Pal::INK));
    relayPvp(b, kMacB, a, kMacA);
    CHECK(says(a, "SYNCING FIGHT", Pal::INK) && !hints(a, "C CANCEL", Pal::INK));
}

// The lines LINK stacks around a full list: what went wrong and the flag in hand above it, the
// ambient note at its foot. The list gives a row up rather than run into the note.
void test_link_list_stops_above_the_ambient_note() {
    uint32_t t = 1000;
    Game g{StartMode::Hatched, "paypup"};
    g.setLocalRadioMac(kMacA);
    captureFlag(g, t);
    g.setLinkMode(LinkMode::On);
    enterHackerSlot(g, HackerSlotId::Link);
    const char* const tags[] = {"FIRST_OP", "SECOND_OP", "THIRD_OP"};
    const auto beacon = [&](int i) {
        const uint8_t mac[6] = {0x02, 0, 0, 0, 1, static_cast<uint8_t>(i)};
        PeerHello h;
        std::snprintf(h.tag, sizeof(h.tag), "%s", tags[i]);
        std::snprintf(h.petName, sizeof(h.petName), "PAYPUP");
        std::snprintf(h.crewName, sizeof(h.crewName), "%s", kCrews[0].displayName);
        uint8_t frame[kPeerHelloSize];
        encodePeerHello(h, frame, sizeof(frame));
        g.registerPeer(mac, frame, kPeerHelloSize);
    };
    const auto beaconAll = [&] {
        for (int i = 0; i < 3; ++i) beacon(i);
    };
    beaconAll();
    const auto lists = [&](const char* tag) {
        return says(g, tag, Pal::INK) || says(g, tag, Pal::INK_DIM);
    };
    const char* const note = "AMBIENT NEEDS AUDIT SCAN";
    for (const char* tag : tags) CHECK(lists(tag));
    CHECK(!says(g, note, Pal::WARN));

    uint64_t keys[4];
    CHECK(liveKeys(g, keys, 4) == 3);
    CHECK(g.linkPlay().challenge(g, keys[0]));
    for (int i = 0; i < 400 && g.linkPlay().phase() != PvpPhase::Idle; ++i) {
        g.tick(t += 100);
        beaconAll();
    }
    CHECK(g.linkPlay().status()[0] && g.linkPlay().heldFlagSecs(g) > 0);
    CHECK(says(g, "HOLDING FLAG 1:40", Pal::ACCENT));
    g.setAuditMode(AuditMode::Off);                     // the flag goes with the scan
    CHECK(g.linkAmbientStarved());
    CHECK(says(g, note, Pal::WARN));
    CHECK(lists(tags[0]) && lists(tags[1]) && !lists(tags[2]));

    // The list follows the cursor, and lets go of a row whose operator has walked off.
    tapA(g);
    tapA(g);
    CHECK(says(g, tags[2], Pal::INK) && !lists(tags[0]));
    g.tick(t += kPeerVisibleFreshMs + 1);
    beacon(0);
    CHECK(says(g, tags[0], Pal::INK) && !lists(tags[2]));
    tapB(g);
    CHECK(g.linkPlay().phase() == PvpPhase::Inviting);
    CHECK(std::strcmp(g.linkPlay().session()->peerTag, tags[0]) == 0);
}

// The flag rides the HELLO and the challenge rides the INVITE; both must survive the
// wire, and a friendly duel's INVITE and every ACCEPT carry no flag.
void test_flag_wire_round_trip() {
    PeerHello out;
    out.flagNonce = 0x1234;
    out.flagDigest = flagDigest(apKey(), 0x1234);
    out.flagSecs = 99;
    uint8_t frame[kPeerHelloSize];
    CHECK(encodePeerHello(out, frame, sizeof(frame)) == kPeerHelloSize);
    PeerHello in;
    CHECK(decodePeerHello(frame, kPeerHelloSize, &in));
    CHECK(in.hasFlag() && in.flagDigest == out.flagDigest && in.flagSecs == 99);

    PvpFighter f;
    uint8_t buf[kPvpFrameCap];
    PvpFrame got;
    CHECK(encodePvpInvite(7, f, 0xC0FFEE, {0x1234, 0xBEEF}, buf, sizeof(buf)) == kPvpInviteSize);
    CHECK(decodePvpFrame(buf, kPvpInviteSize, &got));
    CHECK(got.staked() && got.coin == 0xC0FFEE && got.stake.proof == 0xBEEF);
    CHECK(encodePvpAccept(7, f, 55, buf, sizeof(buf)) == kPvpAcceptSize);
    CHECK(decodePvpFrame(buf, kPvpAcceptSize, &got));
    CHECK(!got.staked() && got.coin == 55);

    // The digest names one network under one nonce; the proof is bound to a session.
    CHECK(flagDigest(apKey(), 1) != flagDigest(apKey() + 1, 1));
    CHECK(flagDigest(apKey(), 1) != flagDigest(apKey(), 2));
    CHECK(flagProof(apKey(), 1, 10) != flagProof(apKey(), 1, 11));
}

// A capture opens the flag and holds the SHAKE back; a window that runs out uncontested
// pays the SHAKE and the hold bonus.
void test_flag_held_window_pays_the_bonus() {
    Game g{StartMode::Hatched, "paypup"};
    captureFlag(g, 1000);
    CHECK(g.linkPlay().flag() && g.operatorRecord().cant.handshakesSeen == 0);
    CHECK(g.linkPlay().heldFlagSecs(g) > 0);
    const int caches = sealedCaches(g);
    g.tick(1000 + kAuditHotBroadcastMs + 1);
    CHECK(!g.linkPlay().flag());
    CHECK(g.operatorRecord().cant.handshakesSeen == 1);
    CHECK(sealedCaches(g) == caches + 1);
}

// Sealing early and losing sight of the network both bank the SHAKE without the bonus, and
// a banked SHAKE is owed to the save.
void test_flag_banks_early_without_the_bonus() {
    {
        Game g{StartMode::Hatched, "paypup"};
        captureFlag(g, 1000);
        const int caches = sealedCaches(g);
        g.setAuditMode(AuditMode::Scan);
        g.tick(2000);
        CHECK(!g.linkPlay().flag() && g.operatorRecord().cant.handshakesSeen == 1 &&
              sealedCaches(g) == caches);
    }
    {
        MemSaveStore store;
        Game g{StartMode::Hatched, "paypup", &store};
        captureFlag(g, 1000);
        const int caches = sealedCaches(g);
        g.registerNetwork(kAp, "HOMENET");
        g.noteScanSweepDone();                   // seen: no miss
        g.noteScanSweepDone();                   // one miss
        g.tick(2000);
        CHECK(g.linkPlay().flag());
        g.airwaves().networks().clearSweepAsk();                // a failed sweep proves nothing
        g.noteScanSweepDone();                   // the second miss in a row
        CHECK(g.saveNow() && !g.saveSchedule().dirty());
        g.tick(3000);
        CHECK(g.saveSchedule().dirty());
        CHECK(!g.linkPlay().flag() && g.operatorRecord().cant.handshakesSeen == 1 &&
              sealedCaches(g) == caches);
    }
}

// The challenge is offered only where it is allowed: capture on, no flag of one's own,
// the network in one's own scan, and not locked out of it.
void test_flag_challenge_needs_capture_scan_and_no_lock() {
    Game a{StartMode::Hatched, "paypup"};
    Game b{StartMode::Hatched, "pingcub"};
    a.setLocalRadioMac(kMacA);
    b.setLocalRadioMac(kMacB);
    captureFlag(a, 1000);
    b.tick(1000);
    hearHello(b, a, kMacA);
    const uint64_t keyA = packPeerKey(kMacA);

    CHECK(!b.linkPlay().peerFlagOpen(b, keyA, nullptr));           // capture off
    b.setAuditMode(AuditMode::ScanCapture);
    CHECK(!b.linkPlay().peerFlagOpen(b, keyA, nullptr));           // kAp not in its scan
    b.registerNetwork(kAp, "HOMENET");
    uint64_t bssid = 0;
    CHECK(b.linkPlay().peerFlagOpen(b, keyA, &bssid) && bssid == apKey());
    b.liveOperator().cant.lockFlag(apKey(), 1000, b.lifetimeUptimeMs());
    CHECK(!b.linkPlay().peerFlagOpen(b, keyA, nullptr));           // locked out
}

// B has challenged A for its flag and A has answered: B knows the fight, A has not heard
// START yet, so nothing is decided on its side.
void chaseToStart(Game& a, Game& b) {
    CHECK(b.linkPlay().challenge(b, packPeerKey(kMacA)));
    CHECK(b.linkPlay().session()->staked());
    relayPvp(b, kMacB, a, kMacA);
    CHECK(a.linkPlay().phase() == PvpPhase::Arming);         // no prompt: it answered by itself
    a.onButton(press(Button::C));
    CHECK(a.linkPlay().phase() == PvpPhase::Arming);
    relayPvp(a, kMacA, b, kMacB);
    CHECK(b.linkPlay().phase() == PvpPhase::Arming);
    b.onButton(press(Button::C));                    // it knows who wins: no way out now
    CHECK(b.linkPlay().phase() == PvpPhase::Arming);
}

// START lands on A and its fight opens on CAUGHT!, which the press it interrupted cannot skip.
void catchA(Game& a, Game& b, uint32_t& t) {
    relayPvp(b, kMacB, a, kMacA);
    CHECK(a.linkPlay().fighting() && a.fight().introLeft == kDuelIntroSteps);
    a.onButton(press(Button::C));                    // not a choice
    CHECK(a.fight().introLeft == kDuelIntroSteps);
    const int held = kDuelIntroSteps - kDuelIntroCaughtSteps;
    while (a.fight().introLeft > held + 1) a.tick(t += kCombatAnimMs);
    a.onButton(press(Button::A));
    CHECK(a.fight().introLeft == held + 1);
    a.tick(t += kCombatAnimMs);
    CHECK(a.fight().introLeft == held);
    const Framebuffer card = rendered(a);
    int flagX = 0, flagY = 0;
    CHECK(finds(card, "FLAG", palColor(Pal::PAPER), &flagX, &flagY));
    CHECK(card.get(flagX - 2, flagY) == palColor(Pal::HOT));     // on CAUGHT!'s own strip
    a.onButton(press(Button::A));
    CHECK(a.linkPlay().fighting() && a.fight().introLeft == 0);
}

void playOut(Game& g) {
    for (int i = 0; i < 500 && g.combat().outcome() == Combat::Outcome::Ongoing; ++i)
        g.onButton(press(Button::A));
    g.onButton(press(Button::B));
}

// Two devices on one network, A holding it, with the weaker side a bare pet and the
// stronger one a pet with stat points, so each test picks who wins.
struct Chase {
    MemSaveStore storeA, storeB;
    Game a{StartMode::Hatched, "paypup", &storeA};
    Game b{StartMode::Hatched, "pingcub", &storeB};
    uint32_t t = 1000;

    explicit Chase(bool challengerWins) {
        Game& strong = challengerWins ? b : a;
        for (int& p : strong.livePet().statPoints) p = 40;
        stageContest(a, b, t);
    }
};

// The whole hot potato, both ways: both devices fight the same fight from both coins, and
// the flag ends with the winner while the loser is locked out. Nobody has banked a SHAKE
// yet: the winner's window has only just started.
void test_flag_duel_moves_the_flag_and_locks_the_loser() {
    for (const bool challengerWins : {true, false}) {
        Chase c(challengerWins);
        chaseToStart(c.a, c.b);
        catchA(c.a, c.b, c.t);
        CHECK(!c.b.linkPlay().fighting());
        relayPvp(c.a, kMacA, c.b, kMacB);
        CHECK(c.b.linkPlay().fighting());
        for (Game* g : {&c.a, &c.b}) {
            CHECK(g->saveNow());
            playOut(*g);
            CHECK(g->saveSchedule().dirty());
        }
        CHECK(c.a.linkPlay().phase() == PvpPhase::Result);
        CHECK(c.b.linkPlay().phase() == PvpPhase::Result);
        CHECK(c.b.linkPlay().session()->won() == challengerWins);
        CHECK(c.a.linkPlay().session()->won() != challengerWins);
        // Each side is told its own half, whichever of them hosts the fight.
        CHECK(c.b.linkPlay().session()->verdict() ==
              (challengerWins ? DuelVerdict::FlagTaken : DuelVerdict::FlagMissed));
        CHECK(c.a.linkPlay().session()->verdict() ==
              (challengerWins ? DuelVerdict::FlagLost : DuelVerdict::FlagDefended));

        Game& winner = challengerWins ? c.b : c.a;
        Game& loser = challengerWins ? c.a : c.b;
        CHECK(winner.linkPlay().flag() && winner.linkPlay().flag()->bssid == apKey());
        CHECK(winner.airwaves().capture().broadcasting());
        CHECK(!loser.linkPlay().flag() && !loser.airwaves().capture().broadcasting());
        CHECK(loser.operatorRecord().cant.flagLocked(apKey(), loser.lifetimeUptimeMs()));
        CHECK(!winner.operatorRecord().cant.flagLocked(apKey(), winner.lifetimeUptimeMs()));
        CHECK(c.a.operatorRecord().cant.handshakesSeen == 0 &&
              c.b.operatorRecord().cant.handshakesSeen == 0);
        // A network whose flag was won counts as shaken once it is banked.
        if (challengerWins) {
            CHECK(!c.b.airwaves().handshakes().contains(apKey()));
            c.b.setAuditMode(AuditMode::Scan);
            c.b.tick(c.t += kHeartbeatMs);
            CHECK(c.b.airwaves().handshakes().contains(apKey()));
        }
    }
}

// Setting a pet aside for an egg does not put its flag out of reach: the egg is caught like
// any holder and loses it, and the fight it never had still plays out to a verdict.
void test_flag_held_by_an_egg_is_lost_on_the_spot() {
    Chase c(false);                                  // the pet alone would have defended it
    Pet& pet = c.a.livePet();
    pet.creature = c.a.content().creature("cryptoshell");
    pet.bootHatchRemainMs = kBootHatchMs;
    CHECK(c.a.petRecord().inEggPhase());
    chaseToStart(c.a, c.b);
    catchA(c.a, c.b, c.t);
    CHECK(c.a.fight().over() && c.a.combat().strikeCount() == 0);
    relayPvp(c.a, kMacA, c.b, kMacB);
    CHECK(c.b.linkPlay().fighting());
    c.b.onButton(press(Button::A));                  // past the versus card
    playOut(c.a);
    playOut(c.b);
    CHECK(c.a.linkPlay().session()->verdict() == DuelVerdict::FlagLost);
    CHECK(c.b.linkPlay().session()->verdict() == DuelVerdict::FlagTaken);
    CHECK(!c.a.linkPlay().flag() && c.b.linkPlay().flag());
    CHECK(c.a.operatorRecord().cant.flagLocked(apKey(), c.a.lifetimeUptimeMs()));
}

// A holder is caught wherever it is, and gets its screen back: here a fight of its own,
// mid-swing, on the pet face. Nobody presses a thing on the holder's side.
void test_flag_holder_is_caught_mid_fight_and_resumes() {
    Chase c(false);
    Game& a = c.a;
    a.onButton(press(Button::C));                    // LINK -> carousel
    a.startDummyFight(Combat::Stakes::Safe);
    a.onButton(press(Button::A));
    const Game::Nav nav = a.nav();
    const auto face = a.face();
    const int health = a.combat().enemy().health;
    const std::string enemy = a.combat().enemy().name;
    CHECK(nav == Game::Nav::Combat && !a.linkPlay().session());

    chaseToStart(a, c.b);
    catchA(a, c.b, c.t);
    CHECK(enemy != a.combat().enemy().name);
    while (a.linkPlay().fighting()) a.tick(c.t += kHeartbeatMs);
    CHECK(a.linkPlay().phase() == PvpPhase::Result && a.linkScreenOpen());
    a.tick(c.t += kFlagVerdictHoldMs / 2);
    CHECK(a.linkPlay().phase() == PvpPhase::Result);     // long enough to read
    a.tick(c.t += kFlagVerdictHoldMs);
    CHECK(!a.linkPlay().session());
    CHECK(a.nav() == nav && a.face() == face);
    CHECK(enemy == a.combat().enemy().name && a.combat().enemy().health == health);
}

// Whatever drops out of the exchange, one flag never becomes two: with every STARTED lost
// the challenger takes nothing, and a holder that switches off mid-fight to dodge the
// verdict comes back without the flag.
void test_flag_is_never_duplicated() {
    {
        Chase c(true);
        chaseToStart(c.a, c.b);
        c.b.tick(c.t += kPvpInviteTimeoutMs + 1);    // START never arrives at all
        CHECK(!c.b.linkPlay().session() && !c.b.linkPlay().flag() && c.a.linkPlay().flag());
    }
    {
        Chase c(true);
        chaseToStart(c.a, c.b);
        relayPvp(c.b, kMacB, c.a, kMacA);
        CHECK(!c.a.linkPlay().flag());
        CHECK(!c.b.linkPlay().flag() && !c.b.linkPlay().fighting()); // STARTED still in the air
        Game rebooted(StartMode::Hatched, "paypup", &c.storeA);
        CHECK(!rebooted.linkPlay().flag());
        CHECK(rebooted.operatorRecord().cant.flagLocked(apKey(), rebooted.lifetimeUptimeMs()));
        // A lost STARTED is asked for again.
        uint8_t mac[6], buf[kPvpFrameCap];
        size_t len = 0;
        while (c.a.linkPlay().takeOut(mac, buf, sizeof(buf), &len)) {}
        c.b.tick(c.t += kPvpRetryMs);
        relayPvp(c.b, kMacB, c.a, kMacA);
        relayPvp(c.a, kMacA, c.b, kMacB);
        CHECK(c.b.linkPlay().fighting());
    }
}

// An opponent that goes quiet or walks away does not end an open fight.
void test_pvp_bye_mid_fight_plays_out() {
    Chase c(true);
    chaseToStart(c.a, c.b);
    relayPvp(c.b, kMacB, c.a, kMacA);
    relayPvp(c.a, kMacA, c.b, kMacB);
    uint8_t buf[kPvpFrameCap];
    const size_t n = encodePvpBye(c.b.linkPlay().session()->id, buf, sizeof(buf));
    c.b.linkPlay().onFrame(c.b, kMacA, buf, n);
    CHECK(c.b.linkPlay().fighting());
    playOut(c.b);
    CHECK(c.b.linkPlay().phase() == PvpPhase::Result && c.b.linkPlay().flag());
}

// A screen the fight cannot cut into delays only the holder's view of it: the chaser fights
// and takes the flag meanwhile, and the holder's fight follows the screen.
void test_flag_fight_queues_behind_a_modal() {
    Chase c(true);
    c.a.model().setHunger(0);
    c.a.tick(c.t += kHeartbeatMs);
    CHECK(c.a.nav() == Game::Nav::ModalLockout);
    chaseToStart(c.a, c.b);
    relayPvp(c.b, kMacB, c.a, kMacA);
    CHECK(c.a.nav() == Game::Nav::ModalLockout && c.a.linkPlay().phase() == PvpPhase::Caught);
    CHECK(!c.a.linkPlay().flag());                           // settled already
    relayPvp(c.a, kMacA, c.b, kMacB);
    playOut(c.b);
    CHECK(c.b.linkPlay().flag());

    c.a.tick(c.t += kLockoutDurationMs + 2 * kHeartbeatMs);
    for (int i = 0; i < 4 && !c.a.linkPlay().fighting(); ++i) c.a.tick(c.t += kHeartbeatMs);
    CHECK(c.a.linkPlay().fighting());
    for (int i = 0; i < kDuelIntroSteps; ++i) c.a.tick(c.t += kCombatAnimMs);
    playOut(c.a);
    CHECK(c.a.linkPlay().phase() == PvpPhase::Result && !c.a.linkPlay().session()->won());
}

// A pet mid-evolution is shown what it became before it is shown the fight.
void test_flag_fight_waits_for_an_evolution() {
    Chase c(true);
    tapC(c.a);
    c.a.tick(c.t += kAutoDefocusMs);                 // LINK, the carousel, then home
    c.a.forceEvolution();
    CHECK(c.a.nav() == Game::Nav::ModalEvolve);
    chaseToStart(c.a, c.b);
    relayPvp(c.b, kMacB, c.a, kMacA);
    c.a.tick(c.t += kHeartbeatMs);
    CHECK(c.a.nav() == Game::Nav::ModalEvolve && c.a.linkPlay().phase() == PvpPhase::Caught);
}

// RESPONSIVE costs a short silent listen every period, wakes for a flag on the home network
// alone, lets the operator contest it with no capture mode and no scan, and goes back to
// silence once nobody has played for a while.
void test_responsive_link_guards_the_home_network() {
    Game a{StartMode::Hatched, "paypup"};
    Game b{StartMode::Hatched, "pingcub"};
    a.setLocalRadioMac(kMacA);
    b.setLocalRadioMac(kMacB);
    b.setLinkMode(LinkMode::Responsive);
    b.tick(1000);
    CHECK(!b.linkForegroundWanted());                // no home network, nothing to guard
    CHECK(b.airwaves().watch().msUntilListen(1000) == UINT32_MAX);

    b.setHomeNetwork(apKey() + 1, "OTHER");
    uint32_t t = 2000, listened = 0;
    b.tick(t += kAwayDigestMs);                      // left alone on guard
    b.tick(t += kLinkWatchPeriodMs);                 // a period starts here
    for (const uint32_t end = t + 2 * kLinkWatchPeriodMs; t < end; t += 100) {
        b.tick(t);
        CHECK(!b.linkWanted());                      // never a word
        if (b.linkForegroundWanted()) listened += 100;
    }
    CHECK(listened == 2 * kLinkWatchListenMs);

    captureFlag(a, t);
    b.tick(t);
    hearHello(b, a, kMacA);
    b.tick(t += 100);
    CHECK(!b.linkPlay().homeFlag() && !b.linkWanted());         // somebody else's network

    b.setHomeNetwork(apKey(), "HOMENET");
    b.tick(t += 100);
    CHECK(b.linkPlay().homeFlag() && b.linkPlay().homeFlag()->holder == packPeerKey(kMacA));
    CHECK(b.linkWanted());                           // awake: it can be seen now
    CHECK(!b.airwaves().capture().enabled() && b.settingsRecord().audit == AuditMode::Off);
    {
        // The home screen says whose it is, how long is left, and the way to it. A dying pet
        // is said first.
        Framebuffer fb(kActiveW, kActiveH);
        const HomeFlag& f = *b.linkPlay().homeFlag();
        const uint32_t left = (f.ends.leftMs(b.nowMs()) + 999) / 1000u;
        CHECK(f.ends.leftMs(b.nowMs()) % 1000u != 0);   // a part second is not over yet
        char head[28], who[28];
        std::snprintf(head, sizeof(head), "HOME NET FLAG %u:%02u", left / 60u, left % 60u);
        std::snprintf(who, sizeof(who), "%s  A+C: LINK", f.tag);
        b.render(fb);
        CHECK(finds(fb, head, palColor(Pal::HOT)) && finds(fb, who, palColor(Pal::INK)));
        const int kept = b.model().careMistakes();
        b.model().setCareMistakes(kCareDying);
        b.render(fb);
        CHECK(!finds(fb, who, palColor(Pal::INK)));
        b.model().setCareMistakes(kept);
    }
    // sound is off, and it still wakes
    CHECK(b.linkPlay().takeScreenWake() && !b.linkPlay().takeScreenWake());
    b.onButton(chordAC());                           // the alert's own way in
    CHECK(b.linkScreenOpen());
    b.onButton(press(Button::B));
    CHECK(b.linkPlay().session() && b.linkPlay().session()->staked());
    b.linkPlay().cancel(b);

    b.tick(t += kAuditHotBroadcastMs);
    CHECK(!b.linkPlay().homeFlag());                            // the window closed on it
    b.tick(t += kLinkWatchAwakeMs / 2);
    CHECK(b.linkWanted());
    b.tick(t += kLinkWatchAwakeMs);
    CHECK(!b.linkWanted());

    b.setAuditMode(AuditMode::ScanCapture);                  // an armed capture is not interrupted
    b.tick(t += kLinkWatchPeriodMs);
    CHECK(!b.linkForegroundWanted());
}

// While a flag is held with LINK on, the radio stays where a chaser can reach it and steps
// off for a sweep on its own cadence.
void test_flag_holder_stays_reachable() {
    Game g{StartMode::Hatched, "paypup"};
    captureFlag(g, 1000);
    CHECK(!g.linkForegroundWanted());                // LINK off: no consent, no chase
    g.setLinkMode(LinkMode::On);
    CHECK(g.linkForegroundWanted() && !g.airwaves().networks().sweepAsked());
    g.tick(1000 + kFlagSweepMs);
    CHECK(g.airwaves().networks().sweepAsked());
}

// A flag keeps this device announcing and reachable from any screen while LINK consents to it,
// and an open challenge does once something takes the LINK screen: its answer has yet to land.
void test_link_keeps_the_air_it_needs() {
    Game a{StartMode::Hatched, "paypup"}, b{StartMode::Hatched, "pingcub"};
    a.setLinkMode(LinkMode::Responsive);
    CHECK(!a.linkWanted());
    captureFlag(a, 1000);
    CHECK(a.linkPlay().catchable(a) && !a.airwaves().watch().awake() && a.linkWanted());

    Game c{StartMode::Hatched, "paypup"};
    stageContest(c, b, 1000);
    CHECK(b.linkPlay().challenge(b, packPeerKey(kMacA)));
    lockOut(b, 1000 + kHeartbeatMs);
    b.setLinkMode(LinkMode::Off);
    CHECK(!b.linkScreenOpen() && b.linkPlay().live());
    CHECK(b.linkInUse() && b.linkForegroundWanted() && b.radioScreenOpen());
}

// A flag challenge for a flag the holder no longer has, or with a proof for another
// network, is declined rather than fought.
void test_flag_challenge_with_a_bad_proof_is_declined() {
    Game a{StartMode::Hatched, "paypup"};
    Game b{StartMode::Hatched, "pingcub"};
    stageContest(a, b, 1000);
    PvpFighter f;
    petFighter(b.petRecord(), b.operatorRecord().hackerTag, &f);
    uint8_t buf[kPvpFrameCap];
    const uint32_t nonce = a.linkPlay().flag()->nonce;
    const size_t n = encodePvpInvite(77, f, 1, {nonce, flagProof(apKey() + 1, nonce, 77)}, buf,
                                     sizeof(buf));
    a.linkPlay().onFrame(a, kMacB, buf, n);
    CHECK(a.linkPlay().phase() == PvpPhase::Idle);
}

// Each way to do well at the CTF moves its own tally and no other, and v81 keeps them.
void test_flag_tallies_count_and_persist() {
    for (const bool chaserWins : {true, false}) {
        Chase c(chaserWins);
        chaseToStart(c.a, c.b);
        catchA(c.a, c.b, c.t);
        relayPvp(c.a, kMacA, c.b, kMacB);
        playOut(c.a);
        playOut(c.b);
        CHECK(c.a.operatorRecord().tallies.flagsDefended == (chaserWins ? 0 : 1));
        CHECK(c.b.operatorRecord().tallies.flagsTaken == (chaserWins ? 1 : 0));
        CHECK(c.a.operatorRecord().tallies.flagsTaken == 0);
        CHECK(c.b.operatorRecord().tallies.flagsDefended == 0);
    }
    MemSaveStore store;
    {
        Game g(StartMode::Hatched, "paypup", &store);
        captureFlag(g, 1000);
        g.tick(1000 + kAuditHotBroadcastMs + kHeartbeatMs);
        CHECK(!g.linkPlay().flag() && g.operatorRecord().tallies.flagsHeld == 1);
        g.tick(1000 + kAuditHotBroadcastMs + kHeartbeatMs + kAchSweepIntervalMs);
        CHECK(earned(g, "FLAG_HOLD_1") && !earned(g, "FLAG_HOLD_10"));
        g.liveOperator().tallies.flagsTaken = 3;
        g.liveOperator().tallies.flagsDefended = 5;
        g.saveNow();
    }
    const Game g(StartMode::Hatched, "paypup", &store);
    const auto& t = g.operatorRecord().tallies;
    CHECK(t.flagsHeld == 1 && t.flagsTaken == 3 && t.flagsDefended == 5);
}

// v80: a held flag and the lockouts survive a reboot. The flag cannot resume its window,
// so the first tick banks it without the bonus; the lockout is still in force.
void test_save_v80_flag_and_lockouts() {
    MemSaveStore store;
    {
        Game g(StartMode::Hatched, "paypup", &store);
        captureFlag(g, 1000);
        const uint32_t now = g.lifetimeUptimeMs();
        g.liveOperator().cant.lockFlag(0x42, kFlagLockoutMs, now);
        g.tick(1000 + kSaveAutosaveMs + kHeartbeatMs);
        CHECK(g.linkPlay().flag());
    }
    {
        Game g(StartMode::Hatched, "paypup", &store);
        CHECK(g.linkPlay().flag() && g.linkPlay().flag()->bssid == apKey());
        CHECK(g.operatorRecord().cant.flagLocked(0x42, g.lifetimeUptimeMs()));
        const int caches = sealedCaches(g);
        g.tick(1000);
        CHECK(!g.linkPlay().flag() && g.operatorRecord().cant.handshakesSeen == 1 &&
              sealedCaches(g) == caches);
    }
}

// WIPE EVERYTHING drops a flag being held along with the record it was earned for: the
// fresh operator is not handed the old one's SHAKE, its cache or a line about it.
void test_flag_does_not_outlive_a_wipe() {
    Game g{StartMode::Hatched, "paypup"};
    captureFlag(g, 1000);
    CHECK(g.linkPlay().flag());
    enterCfgTarget(g, CfgScreen::SysInfo);
    uint32_t t = 1000;
    g.onButton(press(Button::B));
    g.tick(t += kFactoryRevealMs + kHeartbeatMs);
    CHECK(g.cfgScreen() == CfgScreen::FactoryReset);
    g.onButton(press(Button::A));                   // scope: WIPE EVERYTHING
    g.onButton(press(Button::B));
    g.tick(t += kFactoryCommitMs + kHeartbeatMs);
    g.tick(t += kHeartbeatMs);
    CHECK(!g.linkPlay().flag() && g.operatorRecord().cant.handshakesSeen == 0);
    for (int i = 0; i < g.log().size(); ++i)
        CHECK(std::strncmp(g.log().at(i).text, "FLAG", 4) != 0);
}

// Challenging a chaser back at the right moment is no way to keep a flag: the flag
// challenge stands and the friendly one gives way, whichever device is the host.
void test_flag_challenge_beats_a_crossed_friendly() {
    for (const bool holderHosts : {true, false}) {
        const uint8_t* macHolder = holderHosts ? kMacA : kMacB;
        const uint8_t* macChaser = holderHosts ? kMacB : kMacA;
        Game holder{StartMode::Hatched, "paypup"};
        Game chaser{StartMode::Hatched, "pingcub"};
        holder.setLocalRadioMac(macHolder);
        chaser.setLocalRadioMac(macChaser);
        captureFlag(holder, 1000);
        chaser.tick(1000);
        hearHello(chaser, holder, macHolder);
        hearHello(holder, chaser, macChaser);
        chaser.setAuditMode(AuditMode::ScanCapture);
        chaser.registerNetwork(kAp, "HOMENET");
        CHECK(holder.linkPlay().challenge(holder, packPeerKey(macChaser)));
        CHECK(!holder.linkPlay().session()->staked());
        CHECK(chaser.linkPlay().challenge(chaser, packPeerKey(macHolder)));
        CHECK(chaser.linkPlay().session()->staked());

        relayPvp(holder, macHolder, chaser, macChaser);
        CHECK(chaser.linkPlay().phase() == PvpPhase::Inviting);
        relayPvp(chaser, macChaser, holder, macHolder);
        CHECK(holder.linkPlay().session() && holder.linkPlay().session()->caught());
        CHECK(holder.linkPlay().phase() == PvpPhase::Arming);
    }
}
