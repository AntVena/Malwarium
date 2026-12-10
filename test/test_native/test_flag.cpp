// test_flag.cpp: native gates for the handshake CTF (game_flag.cpp, core/net/flag_wire.h).
//
// One slice of the native suite; see test_gates.h for the shared fixtures and
// test_main.cpp for the roster that runs these.
#include "test_gates.h"

#include "core/net/flag_wire.h"

namespace {

const uint8_t kAp[6] = {0x0A, 0x11, 0x22, 0x33, 0x44, 0x55};
const uint8_t kMacA[6] = {0x02, 0, 0, 0, 0, 0x01};
const uint8_t kMacB[6] = {0x02, 0, 0, 0, 0, 0x02};

uint64_t apKey() { return packPeerKey(kAp); }

int sealedCaches(const Game& g) {
    return g.inventory().count("sealed_cache_uncommon") +
           g.inventory().count("sealed_cache_rare") + g.inventory().count("sealed_cache_epic");
}

// A device in capture mode that has just captured kAp.
void captureFlag(Game& g, uint32_t t) {
    g.tick(t);
    g.setAuditCaptureEnabled(true);
    g.registerHandshake(kAp);
}

void relay(Game& from, const uint8_t* fromMac, Game& to, const uint8_t* toMac) {
    uint8_t mac[6];
    uint8_t buf[kPvpFrameCap];
    size_t len = 0;
    while (from.takePvpOut(mac, buf, sizeof(buf), &len))
        if (std::memcmp(mac, toMac, 6) == 0) to.onPvpFrame(fromMac, buf, len);
}

// `listener` hears `sender`'s own HELLO, flag included.
void hearHello(Game& listener, const Game& sender, const uint8_t* senderMac) {
    PeerHello h;
    sender.buildPeerHello(&h);
    uint8_t frame[kPeerHelloSize];
    encodePeerHello(h, frame, sizeof(frame));
    listener.registerPeer(senderMac, frame, kPeerHelloSize);
}

// A holds a flag on kAp; B is in capture mode and can see kAp. Both are on LINK and
// have heard each other.
void stageContest(Game& a, Game& b, uint32_t t) {
    a.setLocalRadioMac(kMacA);
    b.setLocalRadioMac(kMacB);
    captureFlag(a, t);
    b.tick(t);
    b.setAuditCaptureEnabled(true);
    b.registerNetwork(kAp, "HOMENET");
    enterHackerSlot(a, HackerSlotId::Link);
    enterHackerSlot(b, HackerSlotId::Link);
    hearHello(b, a, kMacA);
    hearHello(a, b, kMacB);
}

}  // namespace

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
    CHECK(encodePvpInvite(7, f, 0xC0FFEE, 0x1234, 0xBEEF, buf, sizeof(buf)) == kPvpInviteSize);
    CHECK(decodePvpFrame(buf, kPvpInviteSize, &got));
    CHECK(got.staked() && got.coin == 0xC0FFEE && got.flagProof == 0xBEEF);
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
    CHECK(g.flagRun() && g.handshakesSeen() == 0);
    CHECK(g.heldFlagSecs() > 0);
    const int caches = sealedCaches(g);
    g.tick(1000 + kAuditHotBroadcastMs + 1);
    CHECK(!g.flagRun());
    CHECK(g.handshakesSeen() == 1);
    CHECK(sealedCaches(g) == caches + 1);
}

// Sealing early and losing sight of the network both bank the SHAKE without the bonus.
void test_flag_banks_early_without_the_bonus() {
    {
        Game g{StartMode::Hatched, "paypup"};
        captureFlag(g, 1000);
        const int caches = sealedCaches(g);
        g.setAuditCaptureEnabled(false);
        g.tick(2000);
        CHECK(!g.flagRun() && g.handshakesSeen() == 1 && sealedCaches(g) == caches);
    }
    {
        Game g{StartMode::Hatched, "paypup"};
        captureFlag(g, 1000);
        const int caches = sealedCaches(g);
        g.registerNetwork(kAp, "HOMENET");
        g.noteScanSweepDone(true);                   // seen: no miss
        g.noteScanSweepDone(true);                   // one miss
        g.tick(2000);
        CHECK(g.flagRun());
        g.noteScanSweepDone(false);                  // a failed sweep proves nothing
        g.noteScanSweepDone(true);                   // the second miss in a row
        g.tick(3000);
        CHECK(!g.flagRun() && g.handshakesSeen() == 1 && sealedCaches(g) == caches);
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

    CHECK(!b.peerFlagOpen(keyA, nullptr));           // capture off
    b.setAuditCaptureEnabled(true);
    CHECK(!b.peerFlagOpen(keyA, nullptr));           // kAp not in its scan
    b.registerNetwork(kAp, "HOMENET");
    uint64_t bssid = 0;
    CHECK(b.peerFlagOpen(keyA, &bssid) && bssid == apKey());
    b.liveOperator().cant.lockFlag(apKey(), b.lifetimeUptimeMs() + 1000, b.lifetimeUptimeMs());
    CHECK(!b.peerFlagOpen(keyA, nullptr));           // locked out
}

// The whole hot potato, once: B challenges A for A's flag, both devices fight the same
// fight from both coins, and the flag ends with the winner while the loser is locked
// out. Nobody has banked a SHAKE yet: the winner's window has only just started.
void test_flag_duel_moves_the_flag_and_locks_the_loser() {
    Game a{StartMode::Hatched, "paypup"};
    Game b{StartMode::Hatched, "pingcub"};
    stageContest(a, b, 1000);

    CHECK(b.pvpChallenge(packPeerKey(kMacA)));
    CHECK(b.pvpSession()->staked());
    relay(b, kMacB, a, kMacA);
    CHECK(a.pvpPhase() == PvpPhase::Invited && a.pvpSession()->staked());
    a.pvpAcceptChallenge();
    relay(a, kMacA, b, kMacB);
    CHECK(b.pvpFighting());
    relay(b, kMacB, a, kMacA);
    CHECK(a.pvpFighting());

    int steps = 0;
    while (a.combat().outcome() == Combat::Outcome::Ongoing && steps++ < 500) {
        a.onButton(press(Button::A));
        b.onButton(press(Button::A));
    }
    CHECK(a.combat().outcome() == b.combat().outcome());
    a.onButton(press(Button::B));
    b.onButton(press(Button::B));
    CHECK(a.pvpPhase() == PvpPhase::Result && b.pvpPhase() == PvpPhase::Result);

    const uint32_t nowA = a.lifetimeUptimeMs();
    const uint32_t nowB = b.lifetimeUptimeMs();
    if (b.pvpSession()->won) {
        CHECK(b.flagRun() && b.flagRun()->bssid == apKey());
        CHECK(b.auditCapture().broadcasting());
        CHECK(!a.flagRun() && !a.auditCapture().broadcasting());
        CHECK(a.operatorRecord().cant.flagLocked(apKey(), nowA));
    } else {
        CHECK(a.flagRun() && !b.flagRun());
        CHECK(b.operatorRecord().cant.flagLocked(apKey(), nowB));
    }
    CHECK(a.handshakesSeen() == 0 && b.handshakesSeen() == 0);
}

// Refusing to defend is allowed, and the flag then banks without its bonus.
void test_flag_refusal_forfeits_the_bonus() {
    Game a{StartMode::Hatched, "paypup"};
    Game b{StartMode::Hatched, "pingcub"};
    stageContest(a, b, 1000);
    CHECK(b.pvpChallenge(packPeerKey(kMacA)));
    relay(b, kMacB, a, kMacA);
    a.pvpDeclineChallenge();
    CHECK(a.flagRun() && a.flagRun()->contested);
    const int caches = sealedCaches(a);
    a.tick(1000 + kAuditHotBroadcastMs + 1);
    CHECK(a.handshakesSeen() == 1 && sealedCaches(a) == caches);
}

// A flag challenge for a flag the holder no longer has, or with a proof for another
// network, is declined rather than fought.
void test_flag_challenge_with_a_bad_proof_is_declined() {
    Game a{StartMode::Hatched, "paypup"};
    Game b{StartMode::Hatched, "pingcub"};
    stageContest(a, b, 1000);
    PvpFighter f;
    b.buildPvpFighter(&f);
    uint8_t buf[kPvpFrameCap];
    const uint32_t nonce = a.flagRun()->nonce;
    const size_t n = encodePvpInvite(77, f, 1, nonce, flagProof(apKey() + 1, nonce, 77), buf,
                                     sizeof(buf));
    a.onPvpFrame(kMacB, buf, n);
    CHECK(a.pvpPhase() == PvpPhase::Idle);
}

// v80: a held flag and the lockouts survive a reboot. The flag cannot resume its window,
// so the first tick banks it without the bonus; the lockout is still in force.
void test_save_v80_flag_and_lockouts() {
    MemSaveStore store;
    {
        Game g(StartMode::Hatched, "paypup", &store);
        captureFlag(g, 1000);
        const uint32_t now = g.lifetimeUptimeMs();
        g.liveOperator().cant.lockFlag(0x42, now + kFlagLockoutMs, now);
        g.tick(1000 + kSaveAutosaveMs + kHeartbeatMs);
        CHECK(g.flagRun());
    }
    {
        Game g(StartMode::Hatched, "paypup", &store);
        CHECK(g.flagRun() && g.flagRun()->bssid == apKey());
        CHECK(g.operatorRecord().cant.flagLocked(0x42, g.lifetimeUptimeMs()));
        const int caches = sealedCaches(g);
        g.tick(1000);
        CHECK(!g.flagRun() && g.handshakesSeen() == 1 && sealedCaches(g) == caches);
    }
}
