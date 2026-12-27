// duel_pair.h: two devices in one room, and the air between them. What a test about duels or
// the flag needs before it can say anything: who can hear whom, and whose frames land where.
#pragma once

#include "test_gates.h"

constexpr uint8_t kAp[6] = {0x0A, 0x11, 0x22, 0x33, 0x44, 0x55};
constexpr uint8_t kMacA[6] = {0x02, 0, 0, 0, 0, 0x01};
constexpr uint8_t kMacB[6] = {0x02, 0, 0, 0, 0, 0x02};
constexpr uint8_t kMacC[6] = {0x02, 0, 0, 0, 0, 0x03};

inline uint64_t apKey() { return packPeerKey(kAp); }

// Move every frame `from` has queued FOR `to` into `to`, as a unicast radio would.
// Honouring the destination MAC matters: a device mid-duel is queueing frames for its
// opponent, and delivering those to an unrelated third device would be a fiction the
// radio never performs. Frames addressed elsewhere are dropped, as they would be here.
inline int relayPvp(Game& from, const uint8_t* fromMac, Game& to, const uint8_t* toMac) {
    uint8_t mac[6];
    uint8_t buf[kPvpFrameCap];
    size_t len = 0;
    int n = 0;
    while (from.linkPlay().takeOut(mac, buf, sizeof(buf), &len)) {
        if (std::memcmp(mac, toMac, 6) != 0) continue;
        to.linkPlay().onFrame(to, fromMac, buf, len);
        ++n;
    }
    return n;
}

// Let `a` hear `b`'s beacon so `b` shows up as a live, challengeable peer.
inline void hearBeacon(Game& listener, const uint8_t* senderMac, const char* tag) {
    PeerHello hello;
    std::strncpy(hello.tag, tag, sizeof(hello.tag) - 1);
    std::strncpy(hello.petName, "Paypup", sizeof(hello.petName) - 1);
    hello.stage = static_cast<uint8_t>(Stage::Process);
    std::strncpy(hello.crewName, "RIVALS", sizeof(hello.crewName) - 1);
    hello.team = CrewTeam::Red;
    uint8_t frame[kPeerHelloSize];
    encodePeerHello(hello, frame, sizeof(frame));
    listener.registerPeer(senderMac, frame, kPeerHelloSize);
}

// A device in capture mode that has just captured kAp.
inline void captureFlag(Game& g, uint32_t t) {
    g.tick(t);
    g.setAuditMode(AuditMode::ScanCapture);
    g.registerHandshake(kAp);
}

// `listener` hears `sender`'s own HELLO, flag included.
inline void hearHello(Game& listener, const Game& sender, const uint8_t* senderMac) {
    const PeerHello h = sender.peerHello();
    uint8_t frame[kPeerHelloSize];
    encodePeerHello(h, frame, sizeof(frame));
    listener.registerPeer(senderMac, frame, kPeerHelloSize);
}

// A holds a flag on kAp; B is in capture mode and can see kAp. Both are on LINK and
// have heard each other.
inline void stageContest(Game& a, Game& b, uint32_t t) {
    a.setLocalRadioMac(kMacA);
    b.setLocalRadioMac(kMacB);
    captureFlag(a, t);
    b.tick(t);
    b.setAuditMode(AuditMode::ScanCapture);
    b.registerNetwork(kAp, "HOMENET");
    enterHackerSlot(a, HackerSlotId::Link);
    enterHackerSlot(b, HackerSlotId::Link);
    hearHello(b, a, kMacA);
    hearHello(a, b, kMacB);
}

// --- One frame at a time ---------------------------------------------------------

using Frame = std::vector<uint8_t>;

template <typename Encode>
Frame frameOf(Encode encode) {
    Frame f(kPvpFrameCap);
    f.resize(encode(f.data(), f.size()));
    CHECK(!f.empty());
    return f;
}
inline Frame bye(uint32_t id) {
    return frameOf([&](uint8_t* o, size_t n) { return encodePvpBye(id, o, n); });
}
inline Frame started(uint32_t id) {
    return frameOf([&](uint8_t* o, size_t n) { return encodePvpStarted(id, o, n); });
}
inline Frame startOf(uint32_t id, uint32_t coin, uint32_t commit) {
    return frameOf([&](uint8_t* o, size_t n) { return encodePvpStart(id, coin, commit, o, n); });
}
inline Frame declineOf(uint32_t id, PvpDeclineReason why) {
    return frameOf([&](uint8_t* o, size_t n) { return encodePvpDecline(id, why, o, n); });
}
inline PvpFighter fighterOf(const Game& g) {
    PvpFighter f;
    CHECK(petFighter(g.petRecord(), g.operatorRecord().hackerTag, &f));
    return f;
}
inline Frame inviteOf(uint32_t id, const PvpFighter& f, const PvpStake& stake = {}) {
    return frameOf([&](uint8_t* o, size_t n) { return encodePvpInvite(id, f, 1, stake, o, n); });
}
inline Frame acceptOf(uint32_t id, const PvpFighter& f, uint32_t coin) {
    return frameOf([&](uint8_t* o, size_t n) { return encodePvpAccept(id, f, coin, o, n); });
}
inline bool hear(Game& g, const uint8_t* from, const Frame& f) {
    return g.linkPlay().onFrame(g, from, f.data(), f.size());
}

// Everything `g` has queued, decoded.
inline std::vector<PvpFrame> sent(Game& g) {
    std::vector<PvpFrame> out;
    uint8_t mac[6], buf[kPvpFrameCap];
    size_t len = 0;
    while (g.linkPlay().takeOut(mac, buf, sizeof(buf), &len)) {
        PvpFrame f;
        CHECK(decodePvpFrame(buf, len, &f));
        out.push_back(f);
    }
    return out;
}
inline bool declined(Game& g, PvpDeclineReason why) {
    const auto f = sent(g);
    return f.size() == 1 && f[0].type == PvpFrameType::Decline && f[0].reason == why;
}
inline bool said(const Game& g, const char* status) {
    return g.linkPlay().phase() == PvpPhase::Idle &&
           std::strcmp(g.linkPlay().status(), status) == 0;
}
inline bool newestLogIs(const Game& g, LogEventType type, const char* text) {
    return g.log().size() > 0 && g.log().at(0).type == type &&
           std::strcmp(g.log().at(0).text, text) == 0;
}

inline void playDuelOut(Game& g) {
    g.onButton(press(Button::A));                 // past the versus card
    for (int i = 0; i < 500 && g.combat().outcome() == Combat::Outcome::Ongoing; ++i)
        g.onButton(press(Button::A));
    g.onButton(press(Button::B));
    CHECK(g.linkPlay().phase() == PvpPhase::Result);
}

inline bool logged(const Game& g, const char* text) {
    for (int i = 0; i < g.log().size(); ++i)
        if (std::strcmp(g.log().at(i).text, text) == 0) return true;
    return false;
}

// Sets `g`'s pet aside for an egg, which cannot fight.
inline void intoEgg(Game& g) {
    g.livePet().creature = g.content().creature("cryptoshell");
    g.livePet().bootHatchRemainMs = kBootHatchMs;
}

// Hunger runs out, and the Lockout takes whatever screen was up.
inline void lockOut(Game& g, uint32_t t) {
    g.model().setHunger(0);
    g.tick(t);
    CHECK(g.nav() == Nav::ModalLockout);
}
