// pvp_session.h: one 1v1 duel session, a run (CONTRIBUTING, "Where state lives"). From a
// challenge sent or received until it is cancelled, refused, times out, or its verdict is
// dismissed. The fight itself is a Fight; this holds the handshake around it and the
// verdict after it. Runtime-only and never saved: a reboot mid-duel ends it, and a flag
// duel's flag stays wherever it was.
//
// LinkPlay holds it only while a session is open, verdict included, so PvpPhase::Idle is
// "no session". What outlives a session stays there: the outbound frame queue (it
// carries the BYE that ends one, and BUSY replies when there is none) and the LINK
// screen's line saying why the last one ended.
#pragma once

#include <cstdint>
#include <cstring>

#include "core/content/content_crews.h"
#include "core/net/peer_link.h"
#include "core/net/pvp_link.h"

namespace mal {

// Where the local device is in a duel. Every phase but Idle is an open session, which
// keeps the LINK radio up.
enum class PvpPhase : uint8_t {
    Idle,        // nothing in flight
    Inviting,    // we challenged; waiting for their accept/decline
    Invited,     // they challenged us; waiting on THIS human to accept or refuse
    Arming,      // the target awaits START, or the challenger awaits STARTED
    Caught,      // our flag fight is decided, and waiting for our screen to show it
    Fighting,    // the shared fight is running (nav_ == Nav::Combat)
    Result,      // it finished; the LINK screen is showing who won
};

struct PvpSession {
    PvpPhase phase = PvpPhase::Inviting;
    // The id every frame of this duel carries: what makes a stale or foreign frame
    // inert. It is NOT a credential (core/net/pvp_link.h).
    uint32_t id = 0;
    uint64_t peerKey = 0;               // opponent's packed radio MAC
    uint8_t peerMac[6] = {0};           // ...and the raw form, for addressing replies
    char peerTag[kPvpTagCap] = {0};     // their HackerTag, for every line the UI draws
    // Their crew, off the last beacon heard from them. Empty: none, or never heard.
    char peerCrew[kPeerCrewCap] = {0};
    CrewTeam peerTeam = CrewTeam::Blue;
    PvpFighter local;                   // our own spec: encoded, then built FROM
    PvpFighter remote;                  // theirs, as decoded off the wire
    bool challenger = false;            // we opened the session, so we already sent our
                                        // fighter inside the INVITE and owe no ACCEPT
    bool host = false;                  // we hold the player_ slot
    // The verdict, locally framed. Known once the seed is (pvpOutcome), shown at the end.
    bool won = false;
    bool drawn = false;                 // ...and whether it ran out level
    uint32_t coin = 0;                  // our half of the seed (pvp_link.h)
    // Theirs: the challenger's commitment until START reveals it, or the target's coin.
    uint32_t remoteCoin = 0;
    uint32_t seed = 0;
    // A flag duel (link_play.h). The challenger knows the BSSID from its own scan
    // match; the holder knows it as its own flag. 0 = a friendly duel.
    uint64_t flagBssid = 0;
    PvpStake stake;
    // A lost flag or lockout is on flash. The target owes no STARTED until it is.
    bool lossSaved = false;
    uint32_t phaseStartMs = 0;          // for the phase timeout
    uint32_t lastSendMs = 0;            // retry pacing for the frame holding the phase
    int verdictStep = 0;                // Result: anim ticks the verdict card has run

    // A session in its first phase: Inviting for the challenger, Invited for the
    // target.
    struct Peer {
        uint64_t key;
        const uint8_t* mac;
        const char* tag;
    };
    static PvpSession opened(PvpPhase phase, uint32_t id, const Peer& peer, bool host,
                             uint32_t nowMs) {
        PvpSession s;
        s.phase = phase;
        s.id = id;
        s.peerKey = peer.key;
        std::memcpy(s.peerMac, peer.mac, sizeof(s.peerMac));
        s.setTag(peer.tag);
        s.challenger = phase == PvpPhase::Inviting;
        s.host = host;
        s.phaseStartMs = nowMs;
        return s;
    }
    bool staked() const { return stake.any(); }
    // The flag is ours to defend, and the fight was not our choice.
    bool caught() const { return staked() && !challenger; }
    // Ours was lost here, and that has yet to reach flash.
    bool owesFlag() const { return caught() && !won && !drawn && !lossSaved; }
    // A new phase restarts its timeout.
    void enter(PvpPhase p, uint32_t nowMs) {
        phase = p;
        phaseStartMs = nowMs;
    }
    // A blank tag reads as UNKNOWN OP on every line that names the opponent.
    void setTag(const char* tag) {
        std::strncpy(peerTag, tag && tag[0] ? tag : "UNKNOWN OP", sizeof(peerTag) - 1);
        peerTag[sizeof(peerTag) - 1] = '\0';
    }
};

}  // namespace mal
