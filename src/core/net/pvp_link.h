// pvp_link.h: the bytes two devices exchange to agree on a duel. Pure encode and decode: the radio
// is platform/esp32/net_link.h, the session is LinkPlay (link_play.h), and the fight is
// core/model/pvp_battle.h.
// A fight resolves from its seed (core/model/combat.h), so no blow is ever sent: agree on two
// fighter SPECS and one seed, and each screen plays the same fight by itself.
//
//   INVITE   challenger -> target   session id, the challenger's fighter, a commitment
//                                   to its coin, and (for a flag) the flag it contests
//   ACCEPT   target -> challenger   the target's fighter and its coin in the clear
//   DECLINE  target -> challenger   the human said no, or this device can't duel
//   START    challenger -> target   the challenger's coin, plus a hash of the fight
//   STARTED  target -> challenger   the target has the same fight and is playing it
//   BYE      either -> either       abandon the session before the fight
//
// STARTED KEEPS A FLAG SINGLE. Both devices know the winner once they hold the seed, so a target
// about to lose its flag gives it up and saves BEFORE it sends STARTED, and the challenger takes no
// flag without one. Losing every STARTED can cost the world a flag; nothing can make it two.
//
// THE SEED IS BOTH COINS (pvp_coin.h). The challenger commits to its coin before seeing the
// target's, and the target sends its own before seeing the challenger's, so neither can pick a
// winning seed.
//
// UNAUTHENTICATED. Every field is attacker-controlled: sanitized (wire_field.h), never verified. A
// friendly duel moves only a win tally. A FLAG duel moves one SHAKE: neither side can choose the
// outcome or challenge for a network it cannot see, but modified firmware can still send a fighter
// its pet is not. That is the accepted bound for that prize; anything worth more needs signing
// first. `session` makes an old duel's frames inert, and is NOT a signature.
#pragma once

#include <cstddef>
#include <cstdint>

#include "tunables.h"

namespace mal {

// The wire layout. Append fields and bump it: any other version is rejected, not misread.
constexpr uint8_t kPvpProtoVersion = 3;

// Bump it when a change to combat maths or to the content a fighter names would resolve the SAME
// spec and seed differently. A mismatch declines the duel: better a refusal than two screens that
// disagree about who won.
constexpr uint8_t kPvpRulesVersion = 11;

// With the terminator.
constexpr int kPvpTagCap = kHackerTagMax + 1;
constexpr int kPvpIdCap = 24;

// What one device says its pet IS. A RECIPE and not a stat block: both resolve the ids in their own
// registry and run the same build (makePvpCombatant), so a rounding step can never differ.
struct PvpFighter {
    char tag[kPvpTagCap] = {0};                    // the operator's HackerTag
    char creatureId[kPvpIdCap] = {0};              // species: the whole base stat line
    char moveIds[kMaxMoveSlots][kPvpIdCap] = {};   // equipped moves, by slot; empty = none
    char modIds[kModSlots][kPvpIdCap] = {};        // equipped mods, by slot; empty = none
    uint16_t level = 0;                            // combat level; the lower one is raised to match
    uint8_t statPoints[4] = {0, 0, 0, 0};          // power / defense / speed / maxHealth
};

// Wire constants: append, never renumber.
enum class PvpFrameType : uint8_t {
    Invite = 1,
    Accept = 2,
    Decline = 3,
    Start = 4,
    Bye = 5,
    Started = 6,
};

// So the challenger is told why, and not a bare "no" that reads like a bug.
enum class PvpDeclineReason : uint8_t {
    Refused = 0,     // the human pressed C
    Busy = 1,        // mid-duel, or not on the LINK screen to consent from
    NoPet = 2,       // no hatched pet to fight with
    Mismatch = 3,    // kPvpRulesVersion disagreement: the two builds would diverge
    FlagGone = 4,    // a flag challenge for a flag this device no longer holds
};

// The contested flag's nonce, and flagProof over the BSSID, that nonce and the session. Empty for a
// friendly duel.
struct PvpStake {
    uint32_t nonce = 0;
    uint32_t proof = 0;
    bool any() const { return nonce != 0; }
};

// Only the members its `type` defines are set; the rest keep their defaults.
struct PvpFrame {
    PvpFrameType type = PvpFrameType::Bye;
    uint32_t session = 0;        // binds every frame of one duel
    uint8_t rules = 0;           // sender's kPvpRulesVersion (Invite/Accept)
    PvpFighter fighter;          // Invite/Accept
    // Invite: pvpCoinCommit over the challenger's coin. Accept: the target's coin.
    // Start: the challenger's coin, revealed.
    uint32_t coin = 0;
    PvpStake stake;              // Invite
    PvpDeclineReason reason = PvpDeclineReason::Refused;  // Decline
    uint32_t commit = 0;         // Start: pvpCommitHash over the seed + both fighters

    bool staked() const { return stake.any(); }
};

// Fixed per type, so a short or long frame is rejected outright.
constexpr size_t kPvpHeaderSize = 4 + 1 + 1 + 4;   // magic + proto version + type + session
constexpr size_t kPvpFighterSize = kPvpTagCap + kPvpIdCap + kMaxMoveSlots * kPvpIdCap +
                                    kModSlots * kPvpIdCap + 2 + 4;
constexpr size_t kPvpInviteSize = kPvpHeaderSize + 1 + 4 + 4 + 4 + kPvpFighterSize;
constexpr size_t kPvpAcceptSize = kPvpInviteSize;
constexpr size_t kPvpDeclineSize = kPvpHeaderSize + 1;
constexpr size_t kPvpStartSize = kPvpHeaderSize + 4 + 4;
constexpr size_t kPvpByeSize = kPvpHeaderSize;
constexpr size_t kPvpStartedSize = kPvpHeaderSize;

// All ESP-NOW v1 carries. If a new field breaks this, shorten a cap or give the fighter a frame of
// its own; do not add fragmentation.
constexpr size_t kPvpMaxFrameSize = 250;
static_assert(kPvpInviteSize <= kPvpMaxFrameSize, "an INVITE must fit one ESP-NOW frame");

constexpr size_t kPvpFrameCap = kPvpInviteSize;

// Frames waiting for the radio, oldest first. One that finds it full is dropped: every duel frame
// is repeated on a timer and harmless to receive twice.
class PvpOutbox {
public:
    void push(const uint8_t* mac, const uint8_t* buf, size_t len);
    // False with none waiting, or when it is longer than `cap` (dropped, not overrun).
    bool take(uint8_t* mac, uint8_t* buf, size_t cap, size_t* len);

private:
    struct Frame {
        uint8_t mac[6] = {0};
        uint8_t buf[kPvpFrameCap] = {0};
        size_t len = 0;
    };
    void dropOldest();

    Frame frames_[kPvpOutboxCap];
    int count_ = 0;
};

// --- Encode ------------------------------------------------------------------
// The bytes written, or 0 when `out` is null or `cap` too small. Strings are cut to their field.

// `coinCommit` is pvpCoinCommit over the challenger's coin.
size_t encodePvpInvite(uint32_t session, const PvpFighter& f, uint32_t coinCommit,
                       const PvpStake& stake, uint8_t* out, size_t cap);
size_t encodePvpAccept(uint32_t session, const PvpFighter& f, uint32_t coin, uint8_t* out,
                       size_t cap);
size_t encodePvpDecline(uint32_t session, PvpDeclineReason reason, uint8_t* out, size_t cap);
size_t encodePvpStart(uint32_t session, uint32_t coin, uint32_t commit, uint8_t* out,
                      size_t cap);
size_t encodePvpStarted(uint32_t session, uint8_t* out, size_t cap);
size_t encodePvpBye(uint32_t session, uint8_t* out, size_t cap);

// --- Decode ------------------------------------------------------------------

// False, with `out` untouched, unless it is a whole frame of a known type and this version. Every
// string in `out` is then terminated printable ASCII, so a hostile sender cannot put control bytes
// on the screen.
bool decodePvpFrame(const uint8_t* in, size_t len, PvpFrame* out);

// By its magic alone. The radio hands every frame it hears to both the duel and the beacon side.
bool isPvpFrame(const uint8_t* in, size_t len);

// --- Agreement helpers -------------------------------------------------------

// The LOWER of the two radio addresses (packPeerKey) hosts: no negotiation, no tie. The host is
// Combat's player_ on BOTH screens.
bool pvpHostIsLocal(uint64_t localKey, uint64_t remoteKey);

// The fight START describes, recomputed by the target, which refuses the duel if it differs. A
// guard against two screens drifting apart, NOT a security measure: whoever can forge frames can
// forge this.
uint32_t pvpCommitHash(uint32_t seed, const PvpFighter& host, const PvpFighter& guest);

}  // namespace mal
