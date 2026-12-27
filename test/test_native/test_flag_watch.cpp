// test_flag_watch.cpp: native gates for the clocks around a handshake flag
// (link_play_flag.cpp, flag_run.h, link_watch.h): when one banks, when its holder looks for
// the network, who may chase it, and how a guard hears of one on the home network.
//
// One slice of the native suite; see test_gates.h for the shared fixtures and test_main.cpp
// for the roster that runs these.
#include "duel_pair.h"

#include "core/net/flag_wire.h"
#include "core/ui/duel_card.h"

namespace {

constexpr uint8_t kOtherAp[6] = {0x0A, 0x11, 0x22, 0x33, 0x44, 0x66};

// B challenges A for its flag, up to the moment A's fight opens.
void chase(Game& a, Game& b) {
    CHECK(b.linkPlay().challenge(b, packPeerKey(kMacA)) && b.linkPlay().session()->staked());
    relayPvp(b, kMacB, a, kMacA);
    relayPvp(a, kMacA, b, kMacB);
    relayPvp(b, kMacB, a, kMacA);
    CHECK(a.linkPlay().fighting());
}

// A guard at home, and a holder with the home network's flag it has yet to hear.
struct Guard {
    Game holder{StartMode::Hatched, "paypup"};
    Game g;
    RecordingSound snd;
    uint32_t t = 1000;

    explicit Guard(LinkMode mode = LinkMode::Responsive, const char* pet = "pingcub")
        : g(StartMode::Hatched, pet) {
        holder.setLocalRadioMac(kMacB);
        g.setLocalRadioMac(kMacA);
        g.setSoundOut(&snd);
        g.setSoundMode(SoundMode::All);
        g.setLinkMode(mode);
        g.setHomeNetwork(apKey(), "HOMENET");
        g.tick(t);
        captureFlag(holder, t);
    }
    void hear() {
        hearHello(g, holder, kMacB);
        g.tick(t += 1);
    }
    bool called() const { return g.linkPlay().homeFlag() != nullptr; }
};

}  // namespace

// --- Gate: how a flag ended is said, and written down soon ---
void test_flag_bank_is_said_and_saved() {
    MemSaveStore store;
    Game g(StartMode::Hatched, "paypup", &store);
    captureFlag(g, 1000);
    CHECK(g.linkPlay().heldFlagSecs(g) == kAuditHotBroadcastMs / 1000);
    g.tick(1001);
    CHECK(g.linkPlay().heldFlagSecs(g) == kAuditHotBroadcastMs / 1000);   // a part second counts
    g.tick(1001 + kSaveDebounceMs);
    CHECK(Game(StartMode::Hatched, "paypup", &store).linkPlay().flag());
    g.setAuditMode(AuditMode::Scan);
    CHECK(g.linkPlay().heldFlagSecs(g) == 0);
    g.tick(1002 + kSaveDebounceMs);
    CHECK(!g.linkPlay().flag() && logged(g, "FLAG BANKED") && !logged(g, "FLAG HELD"));
    g.tick(1003 + 2 * kSaveDebounceMs);
    CHECK(!Game(StartMode::Hatched, "paypup", &store).linkPlay().flag());

    Game held{StartMode::Hatched, "paypup"};
    captureFlag(held, 1000);
    held.tick(1000 + kAuditHotBroadcastMs - 1);
    CHECK(held.linkPlay().heldFlagSecs(held) == 1);
    held.tick(1000 + kAuditHotBroadcastMs);
    CHECK(logged(held, "FLAG HELD") && !logged(held, "FLAG BANKED"));
}

// --- Gate: a holder checks for its network at an interval, and only with LINK on ---
void test_flag_holder_looks_at_its_interval() {
    for (const bool on : {true, false}) {
        Game g{StartMode::Hatched, "paypup"};
        g.setLinkMode(on ? LinkMode::On : LinkMode::Off);
        captureFlag(g, 500000);
        const auto asked = [&g] { return g.airwaves().networks().sweepAsked(); };
        g.tick(500000 + kFlagSweepMs - 1);
        CHECK(!asked());
        g.tick(500000 + kFlagSweepMs);
        CHECK(asked() == on);
        g.airwaves().networks().clearSweepAsk();
        g.tick(500001 + kFlagSweepMs);
        CHECK(!asked());
    }
}

// --- Gate: hearing some other network does not prove the holder is near this one ---
void test_flag_needs_its_own_network_in_sight() {
    Game g{StartMode::Hatched, "paypup"};
    captureFlag(g, 1000);
    for (int i = 0; i < kFlagLostSightSweeps; ++i) {
        g.registerNetwork(kOtherAp, "CAFE");
        g.noteScanSweepDone();
    }
    g.tick(1001);
    CHECK(!g.linkPlay().flag());
    CHECK(FlagRun::opened(1, 0, FlagSource::Capture).nonce != 0);   // 0 would say "no flag"
}

// --- Gate: a window that runs out mid-duel waits for the duel that is deciding it ---
void test_flag_window_waits_for_its_duel() {
    Game a{StartMode::Hatched, "paypup"}, b{StartMode::Hatched, "pingcub"};
    for (int& p : a.livePet().statPoints) p = 40;
    stageContest(a, b, 1000);
    chase(a, b);
    uint32_t t = 1000 + kAuditHotBroadcastMs;
    a.tick(t);
    CHECK(a.linkPlay().fighting() && a.linkPlay().flag());
    for (int i = 0; i < 1000 && a.linkPlay().fighting(); ++i) a.tick(t += kHeartbeatMs);
    CHECK(a.linkPlay().phase() == PvpPhase::Result);
    a.tick(t += 1);
    CHECK(!a.linkPlay().flag() && logged(a, "FLAG HELD"));     // not held up by the verdict

    // A friendly challenge decides no flag, and delays none.
    Game c{StartMode::Hatched, "paypup"};
    c.setLocalRadioMac(kMacA);
    captureFlag(c, 1000);
    c.tick(1000 + kAuditHotBroadcastMs - 1);
    hearBeacon(c, kMacB, "OPERATOR_B");
    CHECK(c.linkPlay().challenge(c, packPeerKey(kMacB)));
    c.tick(1000 + kAuditHotBroadcastMs);
    CHECK(c.linkPlay().session() && !c.linkPlay().flag());
}

// --- Gate: a chaser's own flag, caught while its challenge was out, is not lost in it ---
void test_flag_of_a_chaser_is_its_own() {
    for (const bool chaserWins : {true, false}) {
        Game a{StartMode::Hatched, "paypup"}, b{StartMode::Hatched, "pingcub"};
        for (int& p : (chaserWins ? b : a).livePet().statPoints) p = 40;
        stageContest(a, b, 1000);
        CHECK(b.linkPlay().challenge(b, packPeerKey(kMacA)));
        b.registerHandshake(kOtherAp);
        CHECK(b.linkPlay().flag());
        relayPvp(b, kMacB, a, kMacA);
        relayPvp(a, kMacA, b, kMacB);
        relayPvp(b, kMacB, a, kMacA);
        relayPvp(a, kMacA, b, kMacB);
        CHECK(b.linkPlay().fighting() && b.linkPlay().flag()->bssid == packPeerKey(kOtherAp));
        playDuelOut(b);
        // Winning banks it to make room; losing leaves it where it was.
        CHECK(b.linkPlay().flag()->bssid == (chaserWins ? apKey() : packPeerKey(kOtherAp)));
        CHECK(b.operatorRecord().cant.handshakesSeen == (chaserWins ? 1 : 0));
        CHECK(logged(b, "TOOK THE FLAG") == chaserWins);
    }
}

// --- Gate: who may chase, one condition at a time ---
void test_flag_chase_conditions() {
    Game a{StartMode::Hatched, "paypup"}, b{StartMode::Hatched, "pingcub"};
    stageContest(a, b, 1000);
    const uint64_t holder = packPeerKey(kMacA);
    const auto open = [&] { return b.linkPlay().peerFlagOpen(b, holder, nullptr); };
    CHECK(open());
    b.setAuditMode(AuditMode::Scan);
    CHECK(!open());                                  // the network in range, capture off
    b.setHomeNetwork(apKey(), "HOMENET");
    CHECK(open());                                   // but anyone may defend their own
    captureFlag(a, 1000);

    Game elsewhere{StartMode::Hatched, "pingcub"};
    elsewhere.tick(1000);
    elsewhere.setAuditMode(AuditMode::ScanCapture);
    elsewhere.registerNetwork(kOtherAp, "CAFE");
    hearHello(elsewhere, a, kMacA);
    CHECK(!elsewhere.linkPlay().peerFlagOpen(elsewhere, holder, nullptr));
    elsewhere.registerNetwork(kAp, "HOMENET");
    CHECK(elsewhere.linkPlay().peerFlagOpen(elsewhere, holder, nullptr));
    elsewhere.registerHandshake(kOtherAp);           // one flag at a time
    CHECK(!elsewhere.linkPlay().peerFlagOpen(elsewhere, holder, nullptr));

    // A proof made for an earlier flag does not open this one.
    const uint32_t stale = a.linkPlay().flag()->nonce + 1;
    sent(a);
    CHECK(!hear(a, kMacB, inviteOf(77, fighterOf(b), {stale, flagProof(apKey(), stale, 77)})));
    CHECK(declined(a, PvpDeclineReason::FlagGone));
}

// --- Gate: a flag on the home network calls its operator once, and says whose it is ---
void test_home_flag_calls_once() {
    for (const bool named : {true, false}) {
        Guard d;
        std::strcpy(d.holder.liveOperator().hackerTag, named ? "EVE" : "");
        d.hear();
        CHECK(d.called() && d.g.tick(d.t));          // the home screen has it to show
        CHECK(!d.g.tick(d.t));
        for (int i = 0; i < 20; ++i) d.hear();
        CHECK(d.snd.count(Sound::HomeFlag) == 1);
        CHECK(logged(d.g, named ? "EVE HAS YOUR NET" : "UNKNOWN OP HAS YOUR NET"));
        // Out of earshot is not over: the window is still running.
        d.g.tick(d.t += kPeerVisibleFreshMs + 1);
        CHECK(d.called());
        d.g.tick(d.t = 1000 + kAuditHotBroadcastMs + kPeerVisibleFreshMs);
        CHECK(!d.called() && d.g.tick(d.t) && !d.g.tick(d.t));
    }
}

// --- Gate: the call ends when there is nothing left to answer ---
void test_home_flag_call_ends() {
    {   // the holder has moved on to another network's flag
        Guard d;
        d.hear();
        Game other{StartMode::Hatched, "paypup"};
        other.seedRng(0x5EED);                       // two flags never share a nonce
        other.tick(d.t);
        other.setAuditMode(AuditMode::ScanCapture);
        other.registerHandshake(kOtherAp);
        hearHello(d.g, other, kMacB);
        d.g.tick(d.t += 1);
        CHECK(!d.called());
    }
    {   // this operator holds one of its own
        Guard d;
        d.hear();
        CHECK(d.called());
        captureFlag(d.g, d.t);
        d.g.tick(d.t += 1);
        CHECK(!d.called());
    }
    {   // it duelled for this one and lost
        Guard d;
        d.hear();
        d.g.liveOperator().cant.lockFlag(apKey(), kFlagLockoutMs, d.g.lifetimeUptimeMs());
        d.g.tick(d.t += 1);
        CHECK(!d.called());
        d.hear();                                    // and hearing it again changes nothing
        CHECK(!d.called() && d.snd.count(Sound::HomeFlag) == 1);
    }
    {   // LINK is switched off, which also ends the watch
        Guard d;
        d.hear();
        CHECK(d.g.airwaves().watch().awake());
        d.g.setLinkMode(LinkMode::Off);
        d.g.tick(d.t += 1);
        CHECK(!d.called() && !d.g.airwaves().watch().awake() && !d.g.linkWanted());
    }
    {   // the window was over by the time the beacon is read
        Guard d;
        hearHello(d.g, d.holder, kMacB);
        d.holder.tick(1000 + kAuditHotBroadcastMs - 1000);
        d.g.tick(1000 + kAuditHotBroadcastMs - 1000);
        hearHello(d.g, d.holder, kMacB);
        d.g.tick(1000 + kAuditHotBroadcastMs + 1);
        CHECK(!d.called() && d.snd.count(Sound::HomeFlag) == 0);
    }
}

// --- Gate: an egg is not called to a fight it cannot have ---
void test_home_flag_does_not_call_an_egg() {
    Guard d(LinkMode::Responsive, "cryptoshell");
    d.hear();
    CHECK(!d.called() && d.snd.count(Sound::HomeFlag) == 0);
}

// --- Gate: LINK's watch listens on its period, sooner while somebody is playing ---
void test_link_watch_keeps_its_period() {
    LinkWatch w;
    w.tick(5);
    CHECK(w.listening() && w.msUntilListen(5) == 0);          // a watch opens on a listen
    w.tick(5 + kLinkWatchListenMs);
    CHECK(!w.listening());
    CHECK(w.msUntilListen(5 + kLinkWatchListenMs) == kLinkWatchPeriodMs - kLinkWatchListenMs);
    w.notePlay(5 + kLinkWatchListenMs);
    CHECK(w.msUntilListen(5 + kLinkWatchListenMs) == kLinkWatchAwakePeriodMs - kLinkWatchListenMs);
    w.tick(5 + kLinkWatchAwakePeriodMs);
    CHECK(w.listening());
    w.pause();
    CHECK(!w.listening() && w.awake() && w.msUntilListen(5) == UINT32_MAX);

    // LINK ON has the radio already, so there is nothing to wake for.
    Game on{StartMode::Hatched};
    on.setLinkMode(LinkMode::On);
    on.setHomeNetwork(apKey(), "HOMENET");
    on.tick(1000);
    CHECK(on.airwaves().watch().msUntilListen(1000) == UINT32_MAX);
}

// --- Gate: playing keeps the watch awake, whichever side of it this device is on ---
void test_link_watch_wakes_for_its_own_play() {
    for (const bool holding : {true, false}) {
        Game g{StartMode::Hatched};
        g.setLocalRadioMac(kMacA);
        g.setLinkMode(LinkMode::Responsive);
        g.setHomeNetwork(packPeerKey(kOtherAp), "ELSEWHERE");
        g.tick(1000);
        CHECK(!g.airwaves().watch().awake());
        if (holding) {
            captureFlag(g, 1000);
        } else {
            hearBeacon(g, kMacB, "OPERATOR_B");
            CHECK(g.linkPlay().challenge(g, packPeerKey(kMacB)));
        }
        g.tick(1001);
        CHECK(g.airwaves().watch().awake());
    }
}

// --- Gate: a flag whose window has been sealed is off the air at once, banked or not ---
void test_flag_sealed_is_off_the_air() {
    Game a{StartMode::Hatched, "paypup"}, b{StartMode::Hatched, "pingcub"};
    stageContest(a, b, 1000);
    a.setLinkMode(LinkMode::On);
    CHECK(a.linkPlay().catchable(a));
    const uint32_t nonce = a.linkPlay().flag()->nonce;
    a.setAuditMode(AuditMode::Scan);
    CHECK(a.linkPlay().flag() && !a.linkPlay().catchable(a));
    const PeerHello h = a.peerHello();
    CHECK(!h.hasFlag());
    CHECK(!hear(a, kMacB, inviteOf(77, fighterOf(b), {nonce, flagProof(apKey(), nonce, 77)})));
    CHECK(declined(a, PvpDeclineReason::FlagGone));
}
