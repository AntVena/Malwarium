#include "core/app/game/link_play.h"

#include <algorithm>
#include <cstdio>
#include <cstring>

#include "core/app/player.h"
#include "core/content/content_crews.h"
#include "core/content/registry.h"
#include "core/app/game/device_status.h"
#include "core/model/pvp_battle.h"
#include "core/net/flag_wire.h"
#include "core/net/pvp_coin.h"
#include "core/render/canvas.h"   // kCombatAnimMs
#include "core/ui/duel_card.h"
#include "tunables.h"

// One duel, from a challenge to its verdict (link_play.h). A challenge is considered only
// while the LINK screen is open, and anywhere else answered BUSY; a flag holder is the
// exception, having consented by carrying one with LINK on. Once a fight is open nobody can
// leave it: each device plays its own copy out, so an opponent going quiet changes nothing.

namespace mal {

// --- What each side brings -------------------------------------------------------

bool LinkPlay::fighterOf(const LinkPlayHost& host, PvpFighter* out) {
    const Pet& pet = host.petRecord();
    if (!out || !pet.creature) return false;
    PvpFighter f;
    std::strncpy(f.tag, host.operatorRecord().hackerTag, sizeof(f.tag) - 1);
    std::strncpy(f.creatureId, pet.creature->id, sizeof(f.creatureId) - 1);

    // Only the slots this stage has unlocked. A locked move is inert in combat, and sending
    // it could make the two devices disagree about which slots count.
    const int slots = std::min(MoveLoadout::slotsForStage(pet.creature->stage), kMaxMoveSlots);
    for (int i = 0; i < slots; ++i)
        if (const char* id = pet.moves.equipped(i))
            std::strncpy(f.moveIds[i], id, kPvpIdCap - 1);
    for (int i = 0; i < kModSlots; ++i)
        if (const char* id = pet.mods.equipped(i))
            std::strncpy(f.modIds[i], id, kPvpIdCap - 1);

    // The level is what the two sides are evened up by (levelPvpFighters). The stat points
    // are the pet's real strength and must cross whole, the off-level ones an Epic dish
    // granted included.
    f.level = static_cast<uint16_t>(std::min(pet.level, 0xFFFF));
    for (int i = 0; i < 4; ++i)
        f.statPoints[i] = static_cast<uint8_t>(std::min(pet.totalStatPoint(i), 255));
    *out = f;
    return true;
}

namespace {

// The two specs in the seats both devices put them in.
const PvpFighter& hostSeat(const PvpSession& s) { return s.host ? s.local : s.remote; }
const PvpFighter& guestSeat(const PvpSession& s) { return s.host ? s.remote : s.local; }

// Different builds or different content would resolve the same spec differently, and two
// screens disagreeing about who won is worse than no duel.
bool playable(const LinkPlayHost& host, const PvpFrame& f) {
    return f.rules == kPvpRulesVersion && canBuildPvpCombatant(host.content(), f.fighter);
}

// The fight is decided, so nothing the peer sends now can change it.
bool decided(PvpPhase p) {
    return p == PvpPhase::Caught || p == PvpPhase::Fighting || p == PvpPhase::Result;
}

const char* declineLine(PvpDeclineReason why) {
    switch (why) {
        case PvpDeclineReason::Busy:     return "OPERATOR BUSY";
        case PvpDeclineReason::NoPet:    return "THEY HAVE NO PET";
        case PvpDeclineReason::Mismatch: return "BUILD MISMATCH";
        case PvpDeclineReason::FlagGone: return "FLAG ALREADY BANKED";
        case PvpDeclineReason::Refused:  break;
    }
    return "DECLINED";
}

}  // namespace

// --- Sending --------------------------------------------------------------------

void LinkPlay::sendPending(LinkPlayHost& host) {
    if (!session_) return;
    PvpSession& s = *session_;
    uint8_t buf[kPvpFrameCap];
    size_t n = 0;
    switch (s.phase) {
        case PvpPhase::Inviting:
            n = encodePvpInvite(s.id, s.local, pvpCoinCommit(s.coin, s.id), s.stake, buf,
                                sizeof(buf));
            break;
        case PvpPhase::Arming:
            // The target repeats its ACCEPT until START arrives; the challenger repeats
            // START until STARTED does.
            n = s.challenger
                    ? encodePvpStart(s.id, s.coin,
                                     pvpCommitHash(s.seed, hostSeat(s), guestSeat(s)), buf,
                                     sizeof(buf))
                    : encodePvpAccept(s.id, s.local, s.coin, buf, sizeof(buf));
            break;
        case PvpPhase::Idle:
        case PvpPhase::Invited:     // waiting on OUR human: nothing to say yet
        case PvpPhase::Caught:
        case PvpPhase::Fighting:    // the target answers each repeated START (onStart)
        case PvpPhase::Result:
            break;
    }
    if (n) outbox_.push(s.peerMac, buf, n);
    s.lastSendMs = host.nowMs();
}

void LinkPlay::sendDecline(const uint8_t* mac, uint32_t session, PvpDeclineReason why) {
    uint8_t buf[kPvpFrameCap];
    if (const size_t n = encodePvpDecline(session, why, buf, sizeof(buf)))
        outbox_.push(mac, buf, n);
}

void LinkPlay::sendAcceptance(LinkPlayHost& host) {
    PvpSession& s = *session_;
    if (!fighterOf(host, &s.local)) {
        sendDecline(s.peerMac, s.id, PvpDeclineReason::NoPet);
        end(host, "NO PET TO FIGHT", Notice::Silent);
        return;
    }
    s.coin = host.drawRandom();
    s.enter(PvpPhase::Arming, host.nowMs());
    sendPending(host);                // our fighter and coin; then we wait for their START
    host.markDirty();
}

// STARTED tells the challenger the flag is already gone from here, so a loss that has not
// reached flash holds it back: a reboot would still find the flag. Their next START asks
// again.
void LinkPlay::answerStart(LinkPlayHost& host) {
    PvpSession& s = *session_;
    if (s.staked() && !s.won && !s.drawn && !s.lossSaved) payFlagLoss(host);
    if (s.staked() && !s.won && !s.drawn && !s.lossSaved) return;
    uint8_t buf[kPvpFrameCap];
    if (const size_t n = encodePvpStarted(s.id, buf, sizeof(buf)))
        outbox_.push(s.peerMac, buf, n);
}

// --- The session ----------------------------------------------------------------

void LinkPlay::end(LinkPlayHost& host, const char* why, Notice notice) {
    if (notice == Notice::TellPeer && session_ && session_->id != 0) {
        uint8_t buf[kPvpFrameCap];
        if (const size_t n = encodePvpBye(session_->id, buf, sizeof(buf)))
            outbox_.push(session_->peerMac, buf, n);
    }
    session_.reset();
    std::snprintf(status_, sizeof(status_), "%s", why);
    host.duelClosed();
    host.markDirty();
}

void LinkPlay::clearVerdict(LinkPlayHost& host) { end(host, "", Notice::Silent); }

void LinkPlay::dismissVerdict(LinkPlayHost& host) {
    if (session_->verdictStep >= kDuelVerdictSteps) { clearVerdict(host); return; }
    session_->verdictStep = kDuelVerdictSteps;
    host.markDirty();
}

void LinkPlay::tickVerdict(LinkPlayHost& host) {
    PvpSession& s = *session_;
    const uint32_t shown = host.nowMs() - s.phaseStartMs;
    const int step = std::min<int>(shown / kCombatAnimMs, kDuelVerdictSteps);
    if (step > s.verdictStep) {
        s.verdictStep = step;
        host.markDirty();
    }
    // A caught holder may not be looking: its verdict hands the device back by itself.
    if (s.caught() && shown >= kFlagVerdictHoldMs) clearVerdict(host);
}

void LinkPlay::tickDuel(LinkPlayHost& host) {
    switch (phase()) {
        case PvpPhase::Idle: return;
        case PvpPhase::Result: tickVerdict(host); return;
        case PvpPhase::Caught: tickCaught(host); return;
        case PvpPhase::Fighting:
            // Purely local from here, and always ends. A modal (Lockout, Critical System
            // Failure) that took the screen from it loses only the watching: the opponent
            // plays its copy out, and a flag was decided with the seed.
            if (host.fightOnScreen()) return;
            if (session_->staked()) settleFlagDuel(host);
            end(host, "DUEL INTERRUPTED", Notice::Silent);
            return;
        case PvpPhase::Inviting:
        case PvpPhase::Invited:
        case PvpPhase::Arming: break;
    }
    if (host.nowMs() - session_->phaseStartMs >= kPvpInviteTimeoutMs) {
        end(host, phase() == PvpPhase::Invited ? "CHALLENGE EXPIRED" : "NO ANSWER",
            Notice::TellPeer);
        return;
    }
    if (host.nowMs() - session_->lastSendMs >= kPvpRetryMs) sendPending(host);
}

// --- This side's human ----------------------------------------------------------

bool LinkPlay::challenge(LinkPlayHost& host, uint64_t key) {
    if (session_) return false;
    // Without a radio address there is no way to pick the host, so a board with none cannot
    // duel. Inert, not broken.
    const uint64_t self = host.deviceStatus().radioKey();
    if (self == 0 || key == 0 || key == self) return false;
    PvpFighter local;
    if (!fighterOf(host, &local)) {
        end(host, "NO PET TO FIGHT", Notice::Silent);
        return false;
    }
    const PeerHello* live = host.airwaves().peers().find(key, host.nowMs());
    if (!live) return false;

    uint8_t mac[6];
    unpackPeerKey(key, mac);
    const uint32_t id = host.drawRandom();
    session_ = PvpSession::opened(PvpPhase::Inviting, id ? id : 1u, {key, mac, live->tag},
                                  pvpHostIsLocal(self, key), host.nowMs());
    PvpSession& s = *session_;
    s.local = local;
    s.coin = host.drawRandom();
    // The proof binds the network this device matched to this session (flag_wire.h).
    uint64_t bssid = 0;
    if (peerFlagOpen(host, key, &bssid)) {
        s.flagBssid = bssid;
        s.stake = {live->flagNonce, flagProof(bssid, live->flagNonce, s.id)};
    }
    status_[0] = '\0';
    sendPending(host);
    host.markDirty();
    return true;
}

void LinkPlay::accept(LinkPlayHost& host) {
    if (phase() == PvpPhase::Invited) sendAcceptance(host);
}

void LinkPlay::decline(LinkPlayHost& host) {
    if (phase() != PvpPhase::Invited) return;
    sendDecline(session_->peerMac, session_->id, PvpDeclineReason::Refused);
    end(host, "", Notice::Silent);   // the DECLINE above is the notification
}

void LinkPlay::cancel(LinkPlayHost& host) {
    // Past the first frame of a flag duel both sides are about to learn who wins it, and a
    // way out here would be a way out of losing.
    if (!session_ || (session_->staked() && session_->phase != PvpPhase::Inviting)) return;
    end(host, "", Notice::TellPeer);
}

// --- Hearing --------------------------------------------------------------------

bool LinkPlay::onFrame(LinkPlayHost& host, const uint8_t* mac, const uint8_t* payload,
                       size_t len) {
    PvpFrame f;
    // Anything in range can transmit, so a frame that doesn't decode is dropped silently.
    if (!mac || !decodePvpFrame(payload, len, &f)) return false;
    const uint64_t key = packPeerKey(mac);
    if (key == 0 || key == host.deviceStatus().radioKey()) return false;

    // An INVITE opens a session. Everything else must belong to the one that is open, which
    // is what makes a stale or foreign frame inert.
    if (f.type == PvpFrameType::Invite) return onInvite(host, f, key, mac);
    if (!session_ || f.session != session_->id || key != session_->peerKey) return false;
    switch (f.type) {
        case PvpFrameType::Invite:  break;
        case PvpFrameType::Accept:  return onAccept(host, f);
        case PvpFrameType::Start:   return onStart(host, f);
        case PvpFrameType::Decline: return onDecline(host, f);
        case PvpFrameType::Started: return onStarted(host);
        case PvpFrameType::Bye:     return onBye(host);
    }
    return false;
}

// Which of two crossed challenges stands. A flag outranks a friendly, or a challenge sent at
// the right moment would be a way to keep one; otherwise the host's does. Both devices read
// the same two answers from opposite sides, so exactly one of them yields.
bool LinkPlay::yieldsTo(const PvpFrame& theirs) const {
    if (theirs.staked() != session_->staked()) return theirs.staked();
    return !session_->host;
}

// Why this device turns a challenge down, or nothing if it takes it. `crossed`: it is
// meeting our own challenge to the same peer.
std::optional<PvpDeclineReason> LinkPlay::refusal(const LinkPlayHost& host, const PvpFrame& f,
                                                  bool crossed) const {
    // Saying it is busy beats letting them wait for a timeout.
    if (session_ && !crossed) return PvpDeclineReason::Busy;
    // Consent is a human on the LINK screen, or a flag carried with LINK on.
    if ((!f.staked() && !host.linkScreenOpen()) || host.deviceStatus().radioKey() == 0)
        return PvpDeclineReason::Busy;
    if (!host.petRecord().creature) return PvpDeclineReason::NoPet;
    if (!playable(host, f)) return PvpDeclineReason::Mismatch;
    if (f.staked() && !inviteProvesFlag(host, f)) return PvpDeclineReason::FlagGone;
    return std::nullopt;
}

bool LinkPlay::onInvite(LinkPlayHost& host, const PvpFrame& f, uint64_t key,
                        const uint8_t* mac) {
    // A repeat of the one this device is already in or displaying. BUSY would decline it.
    if (session_ && session_->id == f.session && session_->peerKey == key) return false;
    // A verdict still on screen is not a duel, so it is no place to hide a flag.
    if (f.staked() && phase() == PvpPhase::Result) clearVerdict(host);
    // Two challenges that crossed in the air: both humans already said yes, so one of the
    // two sessions carries the duel and both devices pick the same one.
    const bool crossed = phase() == PvpPhase::Inviting && session_->peerKey == key;
    if (crossed && !yieldsTo(f)) return false;   // ours stands; they are about to accept it
    if (const auto why = refusal(host, f, crossed)) {
        sendDecline(mac, f.session, *why);
        return false;
    }
    session_ = PvpSession::opened(PvpPhase::Invited, f.session, {key, mac, f.fighter.tag},
                                  pvpHostIsLocal(host.deviceStatus().radioKey(), key),
                                  host.nowMs());
    session_->remote = f.fighter;
    session_->remoteCoin = f.coin;
    if (f.staked()) {
        session_->flagBssid = flag_->bssid;
        session_->stake = f.stake;
    }
    status_[0] = '\0';
    host.markDirty();
    if (f.staked() || crossed) {
        sendAcceptance(host);   // not a choice, or one already made
    } else {
        host.playSound(Sound::Challenge);
        screenWake_ = true;
    }
    return true;
}

bool LinkPlay::onAccept(LinkPlayHost& host, const PvpFrame& f) {
    PvpSession& s = *session_;
    // Only the challenger waits on one, and only once.
    if (s.phase != PvpPhase::Inviting) return false;
    if (!playable(host, f)) {
        end(host, "BUILD MISMATCH", Notice::TellPeer);
        return true;
    }
    s.remote = f.fighter;
    s.remoteCoin = f.coin;
    if (f.fighter.tag[0]) s.setTag(f.fighter.tag);
    decide(host, pvpSeedFromCoins(s.coin, f.coin));
    s.enter(PvpPhase::Arming, host.nowMs());
    sendPending(host);      // the START; the fight opens on their STARTED
    host.markDirty();
    return true;
}

bool LinkPlay::onStart(LinkPlayHost& host, const PvpFrame& f) {
    PvpSession& s = *session_;
    if (s.challenger) return false;                 // we send START, not them
    // A repeat, because our STARTED was lost or is still owed on the save.
    if (decided(s.phase)) {
        answerStart(host);
        return false;
    }
    if (s.phase != PvpPhase::Arming) return false;  // too early
    // A modal took the LINK screen since we answered: there is nowhere to put a friendly
    // fight. A flag fight waits its turn instead (tickCaught).
    if (!s.staked() && !host.linkScreenOpen()) {
        end(host, "DUEL INTERRUPTED", Notice::TellPeer);
        return true;
    }
    // The coin they reveal must be the one they committed to before seeing ours, and the
    // fight they are about to play must be the one we are: the hash is taken over OUR
    // copies of the two specs.
    const uint32_t seed = pvpSeedFromCoins(f.coin, s.coin);
    if (pvpCoinCommit(f.coin, s.id) != s.remoteCoin ||
        pvpCommitHash(seed, hostSeat(s), guestSeat(s)) != f.commit) {
        end(host, "FIGHT DESYNC", Notice::TellPeer);
        return true;
    }
    decide(host, seed);
    if (s.staked()) s.enter(PvpPhase::Caught, host.nowMs());
    else startFight(host);
    answerStart(host);
    if (s.phase == PvpPhase::Caught) tickCaught(host);
    return true;
}

bool LinkPlay::onStarted(LinkPlayHost& host) {
    PvpSession& s = *session_;
    if (!s.challenger || s.phase != PvpPhase::Arming) return false;
    if (s.staked() && !s.won) payFlagLoss(host);
    // A modal took the LINK screen: the duel still counts, unwatched.
    if (!host.linkScreenOpen()) {
        if (s.staked()) settleFlagDuel(host);
        end(host, "DUEL INTERRUPTED", Notice::Silent);
        return true;
    }
    startFight(host);
    return true;
}

bool LinkPlay::onDecline(LinkPlayHost& host, const PvpFrame& f) {
    if (session_->phase != PvpPhase::Inviting) return false;
    end(host, declineLine(f.reason), Notice::Silent);
    return true;
}

bool LinkPlay::onBye(LinkPlayHost& host) {
    if (decided(session_->phase)) return false;
    end(host, "OPPONENT LEFT", Notice::Silent);
    return true;
}

// --- The fight and its verdict --------------------------------------------------

// Both fighters and the seed are known, so the winner is.
void LinkPlay::decide(LinkPlayHost& host, uint32_t seed) {
    PvpSession& s = *session_;
    s.seed = seed;
    // The outcome is framed around the host's seat, so a guest reads it inverted. A Draw
    // (the turn limit, level on Health) is a loss for both, so neither inverts it.
    const Combat::Outcome o = pvpOutcome(host.content(), hostSeat(s), guestSeat(s), seed);
    s.drawn = o == Combat::Outcome::Draw;
    s.won = !s.drawn && s.host == (o == Combat::Outcome::Win);
}

void LinkPlay::startFight(LinkPlayHost& host) {
    PvpSession& s = *session_;
    if (const PeerHello* h = host.airwaves().peers().find(s.peerKey, host.nowMs())) {
        std::snprintf(s.peerCrew, sizeof(s.peerCrew), "%s", h->crewName);
        s.peerTeam = h->team;
    }
    s.enter(PvpPhase::Fighting, host.nowMs());
    host.showDuel(s);
    host.playSound(s.caught() ? Sound::Caught : Sound::Versus);
}

DuelVerdict LinkPlay::verdict() const {
    const PvpSession& s = *session_;
    if (!s.staked())
        return s.won ? DuelVerdict::Won : s.drawn ? DuelVerdict::Draw : DuelVerdict::Lost;
    if (s.challenger) return s.won ? DuelVerdict::FlagTaken : DuelVerdict::FlagMissed;
    // A draw leaves the flag where it was, so it is the holder's defence.
    return s.won || s.drawn ? DuelVerdict::FlagDefended : DuelVerdict::FlagLost;
}

void LinkPlay::sides(const ScreenHost& host, DuelCardSide* local, DuelCardSide* rival) const {
    const ContentRegistry& content = host.content();
    const auto seat = [&content](DuelCardSide* side, const PvpFighter& f, const char* tag) {
        if (const CreatureDef* c = content.creature(f.creatureId)) {
            side->sprite = content.creatureSprite(*c);
            side->petName = c->displayName;
        }
        side->tag = tag;
    };
    const PvpSession& s = *session_;
    seat(local, s.local, s.local.tag);
    seat(rival, s.remote, s.peerTag);
    if (const CrewDef* c = crew(host.operatorRecord().crewIndex)) {
        local->crewName = c->displayName;
        local->team = c->team;
    }
    rival->crewName = s.peerCrew;
    rival->team = s.peerTeam;
}

namespace {
// By DuelVerdict.
constexpr Sound kVerdictSounds[] = {
    Sound::BattleWin, Sound::BattleLose, Sound::BattleLose, Sound::FlagTaken,
    Sound::BattleLose, Sound::FlagDefended, Sound::FlagLost,
};
}  // namespace

// No XP, Bits, Fragmentation or care signal comes of a duel. A friendly win saves only the
// lifetime tally, which pays nothing.
void LinkPlay::fightFinished(LinkPlayHost& host) {
    PvpSession& s = *session_;
    s.enter(PvpPhase::Result, host.nowMs());
    if (s.staked()) settleFlagDuel(host);
    host.playSound(kVerdictSounds[static_cast<int>(verdict())]);

    char line[28];
    std::snprintf(line, sizeof(line), "%s %s",
                  s.won ? "BEAT" : s.drawn ? "DREW WITH" : "LOST TO", s.peerTag);
    host.note(s.won ? LogEventType::CombatWon : LogEventType::CombatLost, line);
    if (s.won) {
        ++host.player().op.tallies.pvpWins;
        host.markSaveDirty();
    }
}

}  // namespace mal
