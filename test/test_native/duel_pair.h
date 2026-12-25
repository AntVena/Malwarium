// duel_pair.h: two devices in one room, and the air between them. What a test about duels or
// the flag needs before it can say anything: who can hear whom, and whose frames land where.
#pragma once

#include "test_gates.h"

constexpr uint8_t kAp[6] = {0x0A, 0x11, 0x22, 0x33, 0x44, 0x55};
constexpr uint8_t kMacA[6] = {0x02, 0, 0, 0, 0, 0x01};
constexpr uint8_t kMacB[6] = {0x02, 0, 0, 0, 0, 0x02};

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
    g.setAuditCaptureEnabled(true);
    g.registerHandshake(kAp);
}

// `listener` hears `sender`'s own HELLO, flag included.
inline void hearHello(Game& listener, const Game& sender, const uint8_t* senderMac) {
    PeerHello h;
    sender.buildPeerHello(&h);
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
    b.setAuditCaptureEnabled(true);
    b.registerNetwork(kAp, "HOMENET");
    enterHackerSlot(a, HackerSlotId::Link);
    enterHackerSlot(b, HackerSlotId::Link);
    hearHello(b, a, kMacA);
    hearHello(a, b, kMacB);
}
