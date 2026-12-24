// link_play.h: what two operators in range do with each other, which is duels and the
// handshake flag they are fought over.
//
// A DUEL is a four-frame handshake and then silence. The challenger sends its fighter and a
// commitment to its coin; the target accepts with its own; the challenger, holding both
// coins, sends START; the target answers STARTED. Both devices then step the same seeded
// fight locally (core/model/pvp_battle.h), so it plays out on both screens with one result
// and no turn crosses the air. Whichever has the lower radio MAC is the HOST and sits in
// Combat's player_ seat on BOTH, so a guest's own pet is the enemy_ row.
//
// A FLAG opens on a newly captured handshake and rides the HELLO beacon as a digest
// (core/net/flag_wire.h) while the capture is Hot. Anyone in capture mode whose own scan
// matches it, or whose home network it is, can duel for it. The holder does not get to
// refuse: it is CAUGHT on whatever screen it is on. The winner takes the flag; the loser is
// locked out of that network for a while. A flag BANKS its SHAKE when the window runs out
// (with a bonus) or is cut short (without one), and never while a duel is deciding it.
//
// The wire is unsigned; pvp_link.h says what that does and does not protect.
#pragma once

#include <cstdint>
#include <optional>
#include <utility>

#include "core/app/game/screen_host.h"
#include "core/model/event_log.h"
#include "core/model/flag_run.h"
#include "core/model/pvp_session.h"
#include "core/net/airwaves.h"
#include "core/net/pvp_link.h"

namespace mal {

struct DuelCardSide;
enum class DuelVerdict : uint8_t;
struct Player;

// What a flag duel waiting to be shown finds on this device's screen.
enum class DuelRoom : uint8_t {
    Open,     // it can cut in
    Waits,    // not yet
    NoPet,    // the pet that would have fought is gone
};

class LinkPlayHost : public virtual ScreenHost {
public:
    virtual Player& player() = 0;
    virtual Airwaves& airwaves() = 0;
    virtual const Airwaves& airwaves() const = 0;
    virtual uint32_t nowMs() const = 0;
    virtual uint32_t lifetimeUptimeMs() const = 0;
    virtual uint32_t drawRandom() = 0;
    virtual void note(LogEventType type, const char* line) = 0;   // the event log
    virtual void markSaveDirty() = 0;
    virtual bool saveNow() = 0;               // true once it is on flash

    virtual void payHeldFlag() = 0;           // the cache for holding one a whole window
    virtual bool linkScreenOpen() const = 0;
    virtual DuelRoom duelRoom() const = 0;
    virtual bool fightOnScreen() const = 0;
    virtual void cutInForDuel() = 0;          // put the screen that is up aside for LINK's
    virtual void showDuel(const PvpSession& s) = 0;   // seat both fighters and open the fight
    virtual void duelClosed() = 0;            // hand back a screen cutInForDuel put aside

protected:
    ~LinkPlayHost() = default;
};

class LinkPlay {
public:
    // --- The duel -----------------------------------------------------------------
    PvpPhase phase() const { return session_ ? session_->phase : PvpPhase::Idle; }
    // The open session, its verdict included, or null.
    const PvpSession* session() const { return session_ ? &*session_ : nullptr; }
    // A session that still needs the air. A verdict left on screen does not: it must not pin
    // the radio, and through it the panel, awake until somebody presses a button.
    bool live() const { return session_ && session_->phase != PvpPhase::Result; }
    bool fighting() const { return phase() == PvpPhase::Fighting; }
    // This device's own pet is in Combat's enemy_ seat, so the fight screen swaps the sides.
    bool localIsEnemySide() const { return fighting() && !session_->host; }
    // Why the last session ended without a fight; empty when it did not.
    const char* status() const { return status_; }
    DuelVerdict verdict() const;
    void sides(const ScreenHost& host, DuelCardSide* local, DuelCardSide* rival) const;

    // Challenge the operator at `key`, for their flag when it is open to this device. False,
    // with nothing sent, unless this device is free, has a pet and can hear them now.
    bool challenge(LinkPlayHost& host, uint64_t key);
    void accept(LinkPlayHost& host);
    void decline(LinkPlayHost& host);
    void cancel(LinkPlayHost& host);            // inert once a flag duel has been answered
    void dismissVerdict(LinkPlayHost& host);    // finish the card, then close it
    void fightFinished(LinkPlayHost& host);     // the shared fight played out on this screen

    // What this device fights with. It builds its own side of the fight from this too, so
    // the two devices cannot differ by a local shortcut. False with no pet.
    static bool fighterOf(const LinkPlayHost& host, PvpFighter* out);

    // --- The flag -----------------------------------------------------------------
    // The flag in hand, or null.
    const FlagRun* flag() const { return flag_ ? &*flag_ : nullptr; }
    uint32_t heldFlagSecs(const LinkPlayHost& host) const;   // left on it; 0 with none
    // A held flag a chaser must be able to reach at any moment of its window.
    bool catchable(const LinkPlayHost& host) const;
    // Whether this device may duel the operator at `key` for their flag, and for which
    // network (`bssid` may be null).
    bool peerFlagOpen(const LinkPlayHost& host, uint64_t key, uint64_t* bssid) const;
    // Somebody else's flag on this operator's home network, or null.
    const HomeFlag* homeFlag() const { return homeFlag_ ? &*homeFlag_ : nullptr; }

    void openFlag(LinkPlayHost& host, uint64_t bssid, FlagSource source);
    void networkHeard(uint64_t bssid);          // a sweep heard this network
    void sweepDone(LinkPlayHost& host);         // ...and has finished
    void advertise(const LinkPlayHost& host, PeerHello* hello) const;
    // The one part of a flag the save keeps. A restored one banks on the next tick.
    uint64_t savedFlag() const { return flag_ ? flag_->bssid : 0; }
    void restoreFlag(uint64_t bssid);
    void forgetFlags();                         // unbanked: the record they belonged to is gone

    // --- The clock and the air ----------------------------------------------------
    void tickDuel(LinkPlayHost& host);
    void tickFlags(LinkPlayHost& host);
    // A duel frame from `mac`. True if it moved the session; a malformed or foreign one is
    // dropped.
    bool onFrame(LinkPlayHost& host, const uint8_t* mac, const uint8_t* payload, size_t len);
    // The next frame to send, or false. Frames repeat on a timer, so one dropped by a full
    // outbox costs a retry, not the session.
    bool takeOut(uint8_t* mac, uint8_t* buf, size_t cap, size_t* len) {
        return outbox_.take(mac, buf, cap, len);
    }
    // True once per event the operator has seconds to answer: the panel wakes for these
    // whatever the sound mode.
    bool takeScreenWake() { return std::exchange(screenWake_, false); }

private:
    enum class Notice : uint8_t { TellPeer, Silent };   // Silent: the peer already knows
    enum class Held : uint8_t { CutShort, WholeWindow };

    // link_play_duel.cpp
    void sendPending(LinkPlayHost& host);       // the frame this phase waits on an answer to
    void sendDecline(const uint8_t* mac, uint32_t session, PvpDeclineReason why);
    void sendAcceptance(LinkPlayHost& host);
    void answerStart(LinkPlayHost& host);
    void end(LinkPlayHost& host, const char* why, Notice notice);
    void clearVerdict(LinkPlayHost& host);
    void tickVerdict(LinkPlayHost& host);
    bool onInvite(LinkPlayHost& host, const PvpFrame& f, uint64_t key, const uint8_t* mac);
    bool onAccept(LinkPlayHost& host, const PvpFrame& f);
    bool onStart(LinkPlayHost& host, const PvpFrame& f);
    bool onStarted(LinkPlayHost& host);
    bool onDecline(LinkPlayHost& host, const PvpFrame& f);
    bool onBye(LinkPlayHost& host);
    std::optional<PvpDeclineReason> refusal(const LinkPlayHost& host, const PvpFrame& f,
                                            bool crossed) const;
    bool yieldsTo(const PvpFrame& theirs) const;
    void decide(LinkPlayHost& host, uint32_t seed);
    void startFight(LinkPlayHost& host);

    // link_play_flag.cpp
    void bankFlag(LinkPlayHost& host, Held held);
    void tickHeldFlag(LinkPlayHost& host);
    void tickHomeWatch(LinkPlayHost& host);
    void dropStaleHomeFlag(LinkPlayHost& host);
    void hearHomeFlag(LinkPlayHost& host);
    void announceHomeFlag(LinkPlayHost& host);
    bool inviteProvesFlag(const LinkPlayHost& host, const PvpFrame& f) const;
    void tickCaught(LinkPlayHost& host);
    void payFlagLoss(LinkPlayHost& host);
    void settleFlagDuel(LinkPlayHost& host);

    std::optional<PvpSession> session_;
    char status_[32] = "";
    PvpOutbox outbox_;              // outlasts a session: it carries the BYE that ends one
    std::optional<FlagRun> flag_;
    std::optional<HomeFlag> homeFlag_;
    bool screenWake_ = false;
};

}  // namespace mal
