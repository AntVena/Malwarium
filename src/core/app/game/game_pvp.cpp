#include "core/app/game.h"

#include <algorithm>
#include <cstdio>
#include <cstring>

#include "tunables.h"
#include "core/model/pvp_battle.h"
#include "core/model/lcg.h"
#include "core/net/flag_wire.h"
#include "core/net/pvp_coin.h"
#include "core/render/canvas.h"   // kCombatAnimMs
#include "core/ui/duel_card.h"

// game_pvp.cpp (the Hacker-face LINK slot): 1v1 duels with an operator standing in
// front of you.
//
// PEERS answers "who is around"; LINK is where you do something about it. The whole
// feature is a four-frame handshake and then silence:
//
//   1. B on a LIVE peer sends an INVITE carrying this device's fighter spec and a
//      commitment to its coin.
//   2. Their human presses B, which sends an ACCEPT carrying theirs and their coin.
//      Consent is explicit: an incoming challenge is considered only while the LINK
//      screen is open, and anywhere else the device replies BUSY. Challenging each other
//      at once is consent on both sides: one of the two INVITEs carries the duel
//      (pvpYieldsTo) and the other device accepts it by itself.
//   3. The challenger now has both coins, so it knows the fight and sends START,
//      revealing its coin. The target checks it against the commitment, derives the
//      same seed, starts its fight and answers STARTED.
//   4. STARTED opens the challenger's fight. Both devices build the same two fighters and step the
//      same seeded Combat locally (core/model/pvp_battle.h), so the fight plays out on
//      both screens at once with the same result and not one turn crosses the air.
//
// Whichever device has the lower radio MAC is the HOST (pvpHostIsLocal) and occupies
// Combat's player_ slot on BOTH devices, so the guest's own pet is the enemy_ row: the
// combat screen relabels the sides (CombatSides) and the fight resolves the same. START
// also carries pvpCommitHash over the seed and both specs; a target that computes a
// different one refuses rather than playing a fight its opponent isn't playing.
//
// A friendly duel saves only the win tally. A FLAG duel (game_flag.cpp) moves the
// holder's handshake flag to a winning challenger, and step 2 is not a choice there: a
// holder is CAUGHT on whatever screen it is on, answering at once and seeing the fight as
// soon as that screen allows. Once a fight is open nobody can leave it: each device plays
// its own copy out, so an opponent going quiet changes nothing. No Exploit is available
// mid-fight in either: the A+C picker pauses the fight for a human, and there is no way to
// pause the other device's copy.

namespace mal {

// --- Identity ----------------------------------------------------------------

void Game::setLocalRadioMac(const uint8_t* mac) {
    device_.setRadioKey(packPeerKey(mac));
}

bool Game::buildPvpFighter(PvpFighter* out) const {
    if (!out || !player_.pet.creature) return false;
    PvpFighter f;
    std::strncpy(f.tag, player_.op.hackerTag, sizeof(f.tag) - 1);
    std::strncpy(f.creatureId, player_.pet.creature->id, sizeof(f.creatureId) - 1);

    // Equipped kit by id. Only slots this pet's stage has unlocked are sent. A
    // locked move is inert in combat, and sending it could make the two devices
    // disagree about which slots count.
    const int slots = MoveLoadout::slotsForStage(player_.pet.creature->stage);
    for (int i = 0; i < slots && i < kMaxMoveSlots; ++i)
        if (const char* id = player_.pet.moves.equipped(i))
            std::strncpy(f.moveIds[i], id, kPvpIdCap - 1);
    for (int i = 0; i < kModSlots; ++i)
        if (const char* id = player_.pet.mods.equipped(i))
            std::strncpy(f.modIds[i], id, kPvpIdCap - 1);

    // The level is what the two sides are evened up by (levelPvpFighters). The stat points
    // it bought are the pet's real strength and must cross, including the off-level ones an Epic
    // dish granted, which the pet fights with at home and would otherwise leave behind.
    f.level = static_cast<uint16_t>(std::min(player_.pet.level, 0xFFFF));
    for (int i = 0; i < 4; ++i)
        f.statPoints[i] = static_cast<uint8_t>(std::min(player_.pet.totalStatPoint(i), 255));
    *out = f;
    return true;
}

// --- Outbound ----------------------------------------------------------------

void Game::queuePvpFrame(const uint8_t* mac, const uint8_t* buf, size_t len) {
    pvpOutbox_.push(mac, buf, len);
}

bool Game::takePvpOut(uint8_t* mac, uint8_t* buf, size_t cap, size_t* len) {
    return pvpOutbox_.take(mac, buf, cap, len);
}

void Game::sendPvpPending() {
    if (!pvp_) return;
    PvpSession& p = *pvp_;
    uint8_t buf[kPvpFrameCap];
    size_t n = 0;
    switch (p.phase) {
        case PvpPhase::Inviting:
            n = encodePvpInvite(p.id, p.local, pvpCoinCommit(p.coin, p.id), p.stake,
                                buf, sizeof(buf));
            if (n) queuePvpFrame(p.peerMac, buf, n);
            break;
        case PvpPhase::Arming:
            // The target repeats its ACCEPT until START arrives; the challenger repeats
            // START until STARTED does.
            if (!p.challenger) {
                n = encodePvpAccept(p.id, p.local, p.coin, buf, sizeof(buf));
            } else {
                const PvpFighter& host = p.host ? p.local : p.remote;
                const PvpFighter& guest = p.host ? p.remote : p.local;
                n = encodePvpStart(p.id, p.coin, pvpCommitHash(p.seed, host, guest), buf,
                                   sizeof(buf));
            }
            if (n) queuePvpFrame(p.peerMac, buf, n);
            break;
        case PvpPhase::Idle:
        case PvpPhase::Invited:     // waiting on OUR human: nothing to say yet
        case PvpPhase::Caught:
        case PvpPhase::Fighting:    // the target answers each repeated START (onPvpStart)
        case PvpPhase::Result:
            break;
    }
    p.lastSendMs = nowMs_;
}

void Game::endPvpSession(const char* why, PvpNotice notice) {
    if (notice == PvpNotice::TellPeer && pvp_ && pvp_->id != 0) {
        uint8_t buf[kPvpFrameCap];
        const size_t n = encodePvpBye(pvp_->id, buf, sizeof(buf));
        if (n) queuePvpFrame(pvp_->peerMac, buf, n);
    }
    pvp_.reset();
    std::snprintf(pvpStatus_, sizeof(pvpStatus_), "%s", why ? why : "");
    resumeCaught();
    dirty_ = true;
}

void Game::pvpTick() {
    if (!pvp_) return;
    const PvpPhase phase = pvp_->phase;
    if (phase == PvpPhase::Result) {
        const int step = std::min<int>((nowMs_ - pvp_->phaseStartMs) / kCombatAnimMs,
                                       kDuelVerdictSteps);
        if (step > pvp_->verdictStep) {
            pvp_->verdictStep = step;
            dirty_ = true;
        }
        // A caught holder may not be looking: its verdict hands the device back by itself.
        if (caughtFrom_ && nowMs_ - pvp_->phaseStartMs >= kFlagVerdictHoldMs) clearPvpVerdict();
        return;
    }
    if (phase == PvpPhase::Caught) { caughtTick(); return; }

    // A modal (Lockout, Critical System Failure) took the screen from the fight. The
    // opponent plays its copy out, and a flag was decided with the seed, so what is lost is
    // only the watching.
    if (phase == PvpPhase::Fighting && nav_ != Nav::Combat) {
        if (pvp_->staked()) settleFlagDuel();
        endPvpSession("DUEL INTERRUPTED", PvpNotice::Silent);
        return;
    }

    // The handshake stages fail out; Fighting doesn't, because it is purely local from
    // here and always terminates.
    if (phase != PvpPhase::Fighting && nowMs_ - pvp_->phaseStartMs >= kPvpInviteTimeoutMs) {
        endPvpSession(phase == PvpPhase::Invited ? "CHALLENGE EXPIRED" : "NO ANSWER",
                      PvpNotice::TellPeer);
        return;
    }

    if (nowMs_ - pvp_->lastSendMs >= kPvpRetryMs) sendPvpPending();
}

// --- Starting a duel ---------------------------------------------------------

bool Game::pvpChallenge(uint64_t key) {
    if (pvp_) return false;
    // Without a local MAC there is no way to pick the host, so the host build and any
    // board without one cannot duel. Inert, not broken.
    if (device_.radioKey() == 0 || key == 0 || key == device_.radioKey()) return false;
    PvpFighter local;
    if (!buildPvpFighter(&local)) {
        endPvpSession("NO PET TO FIGHT", PvpNotice::Silent);
        return false;
    }
    // Only someone actually in range: a duel needs both devices powered and present,
    // and a remembered peer is neither.
    const PeerHello* live = peerSightings_.find(key, nowMs_);
    if (!live) return false;

    uint8_t mac[6];
    unpackPeerKey(key, mac);
    lcgAdvance(rng_);
    pvp_ = PvpSession::opened(PvpPhase::Inviting, rng_ ? rng_ : 1u, {key, mac, live->tag},
                              pvpHostIsLocal(device_.radioKey(), key), nowMs_);
    pvp_->local = local;
    lcgAdvance(rng_);
    pvp_->coin = rng_;
    // A peer advertising a flag this device can contest is challenged FOR it: the proof
    // binds the network this device matched to this session (flag_wire.h).
    uint64_t bssid = 0;
    if (peerFlagOpen(key, &bssid)) {
        pvp_->flagBssid = bssid;
        pvp_->stake = {live->flagNonce, flagProof(bssid, live->flagNonce, pvp_->id)};
    }
    pvpStatus_[0] = '\0';
    sendPvpPending();
    dirty_ = true;
    return true;
}

void Game::pvpAcceptChallenge() {
    if (pvpPhase() == PvpPhase::Invited) sendPvpAcceptance();
}

void Game::sendPvpAcceptance() {
    PvpSession& p = *pvp_;
    if (!buildPvpFighter(&p.local)) {
        sendPvpDecline(p.peerMac, p.id, PvpDeclineReason::NoPet);
        endPvpSession("NO PET TO FIGHT", PvpNotice::Silent);
        return;
    }
    lcgAdvance(rng_);
    p.coin = rng_;
    p.enter(PvpPhase::Arming, nowMs_);
    sendPvpPending();                // our fighter and coin; then we wait for their START
    dirty_ = true;
}

void Game::pvpDeclineChallenge() {
    if (pvpPhase() != PvpPhase::Invited) return;
    sendPvpDecline(pvp_->peerMac, pvp_->id, PvpDeclineReason::Refused);
    endPvpSession("", PvpNotice::Silent);   // the DECLINE above IS the notification
}

void Game::pvpCancel() {
    // Past the first frame a flag duel is on: both sides are about to learn who wins it, and
    // a way out here would be a way out of losing.
    if (!pvp_ || (pvp_->staked() && pvp_->phase != PvpPhase::Inviting)) return;
    endPvpSession("", PvpNotice::TellPeer);
}

// --- Inbound -----------------------------------------------------------------

bool Game::onPvpFrame(const uint8_t* mac, const uint8_t* payload, size_t len) {
    if (!mac) return false;
    PvpFrame f;
    // A frame that fails to decode is not a duel frame (wrong magic, a protocol version
    // this build can't lay out, a wrong-length payload). Anything in range can transmit,
    // so it is dropped silently.
    if (!decodePvpFrame(payload, len, &f)) return false;

    const uint64_t key = packPeerKey(mac);
    if (key == 0 || key == device_.radioKey()) return false;

    // An INVITE opens a session, so it is the one frame that doesn't have to match the
    // one we're already in. Everything else must, which is what makes a stale or
    // foreign frame inert.
    if (f.type != PvpFrameType::Invite && (!pvp_ || f.session != pvp_->id || key != pvp_->peerKey))
        return false;

    switch (f.type) {
        case PvpFrameType::Invite:  return onPvpInvite(f, key, mac);
        case PvpFrameType::Accept:  return onPvpAccept(f);
        case PvpFrameType::Start:   return onPvpStart(f);
        case PvpFrameType::Decline: return onPvpDecline(f);
        case PvpFrameType::Started: return onPvpStarted();
        case PvpFrameType::Bye:     return onPvpBye();
    }
    return false;
}

void Game::sendPvpDecline(const uint8_t* mac, uint32_t session, PvpDeclineReason why) {
    uint8_t buf[kPvpFrameCap];
    const size_t n = encodePvpDecline(session, why, buf, sizeof(buf));
    if (n) queuePvpFrame(mac, buf, n);
}

// Different builds or different content would resolve the same spec differently, and two
// screens disagreeing about who won is worse than no duel.
bool Game::pvpSpecPlayable(const PvpFrame& f) const {
    return f.rules == kPvpRulesVersion && canBuildPvpCombatant(registry_, f.fighter);
}

// Which of two crossed challenges stands. A flag outranks a friendly, or a challenge sent at
// the right moment would be a way to keep one; otherwise the host's does. Both devices read
// the same two answers from opposite sides, so exactly one of them yields.
bool Game::pvpYieldsTo(const PvpFrame& theirs) const {
    if (theirs.staked() != pvp_->staked()) return theirs.staked();
    return !pvp_->host;
}

// Why this device turns a challenge down, or nothing if it takes it. `crossed` marks one
// that is meeting our own challenge to the same peer.
std::optional<PvpDeclineReason> Game::pvpRefusal(const PvpFrame& f, bool crossed) const {
    // A DIFFERENT session reaching a device already in a duel: that one is busy, and
    // saying so beats letting them wait for a timeout.
    if (pvp_ && !crossed) return PvpDeclineReason::Busy;
    // Consent is a human on the LINK screen. Anywhere else the answer is BUSY: a
    // challenge must not interrupt someone who is not looking for one, and outside that
    // screen the radio may be off. A flag holder gave that consent by carrying a flag with
    // LINK on, and is caught wherever it is.
    if ((!f.staked() && !linkScreenOpen()) || device_.radioKey() == 0)
        return PvpDeclineReason::Busy;
    if (!player_.pet.creature) return PvpDeclineReason::NoPet;
    if (!pvpSpecPlayable(f)) return PvpDeclineReason::Mismatch;
    if (f.staked() && !flagInviteValid(f)) return PvpDeclineReason::FlagGone;
    return std::nullopt;
}

bool Game::onPvpInvite(const PvpFrame& f, uint64_t key, const uint8_t* mac) {
    // A RETRY of the session we are already in. The challenger repeats its INVITE until
    // someone presses a button, so these arrive the whole time the prompt is up, and
    // replying BUSY would decline the very challenge this device is displaying.
    if (pvp_ && pvp_->id == f.session && pvp_->peerKey == key) return false;
    // A verdict still on screen is not a duel, so it is no place to hide a flag.
    if (f.staked() && pvpPhase() == PvpPhase::Result) clearPvpVerdict();
    // Two challenges that crossed in the air: both humans already said yes, so one of the
    // two sessions carries the duel and both devices pick the same one.
    const bool crossed = pvpPhase() == PvpPhase::Inviting && pvp_->peerKey == key;
    if (crossed && !pvpYieldsTo(f)) return false;   // ours stands; they are about to accept it
    if (const auto refusal = pvpRefusal(f, crossed)) {
        sendPvpDecline(mac, f.session, *refusal);
        return false;
    }
    pvp_ = PvpSession::opened(PvpPhase::Invited, f.session, {key, mac, f.fighter.tag},
                              pvpHostIsLocal(device_.radioKey(), key), nowMs_);
    pvp_->remote = f.fighter;
    pvp_->remoteCoin = f.coin;
    if (f.staked()) {
        pvp_->flagBssid = flag_->bssid;
        pvp_->stake = f.stake;
    }
    pvpStatus_[0] = '\0';
    dirty_ = true;
    if (f.staked() || crossed) {
        sendPvpAcceptance();   // not a choice, or one already made
    } else {
        playSound(Sound::Challenge);
        screenWake_ = true;
    }
    return true;
}

bool Game::onPvpAccept(const PvpFrame& f) {
    // Only the challenger is waiting on one, and only once: a repeat after the fight
    // has started is the retry.
    if (pvp_->phase != PvpPhase::Inviting) return false;
    if (!pvpSpecPlayable(f)) {
        endPvpSession("BUILD MISMATCH", PvpNotice::TellPeer);
        return true;
    }
    pvp_->remote = f.fighter;
    pvp_->remoteCoin = f.coin;
    if (f.fighter.tag[0]) pvp_->setTag(f.fighter.tag);
    decidePvp(pvpSeedFromCoins(pvp_->coin, f.coin));
    pvp_->enter(PvpPhase::Arming, nowMs_);
    sendPvpPending();      // the START; the fight opens on their STARTED
    dirty_ = true;
    return true;
}

bool Game::onPvpStart(const PvpFrame& f) {
    if (pvp_->challenger) return false;                 // we send START, not them
    // A repeat, because our STARTED was lost or is still owed on the save.
    if (pvp_->phase == PvpPhase::Caught || pvp_->phase == PvpPhase::Fighting ||
        pvp_->phase == PvpPhase::Result) {
        answerPvpStart();
        return false;
    }
    if (pvp_->phase != PvpPhase::Arming) return false;  // too early
    // A modal took the LINK screen since we answered: there is nowhere to put a friendly
    // fight. A flag fight waits its turn instead (caughtTick).
    if (!pvp_->staked() && !linkScreenOpen()) {
        endPvpSession("DUEL INTERRUPTED", PvpNotice::TellPeer);
        return true;
    }
    // The coin they reveal must be the one they committed to before seeing ours.
    if (pvpCoinCommit(f.coin, pvp_->id) != pvp_->remoteCoin) {
        endPvpSession("FIGHT DESYNC", PvpNotice::TellPeer);
        return true;
    }
    const uint32_t seed = pvpSeedFromCoins(f.coin, pvp_->coin);
    // The divergence guard. Recomputed over OUR copies of the two specs, in the
    // host-then-guest order both devices seat them in; a mismatch means we would have
    // played a different fight, so refuse instead.
    const PvpFighter& host = pvp_->host ? pvp_->local : pvp_->remote;
    const PvpFighter& guest = pvp_->host ? pvp_->remote : pvp_->local;
    if (pvpCommitHash(seed, host, guest) != f.commit) {
        endPvpSession("FIGHT DESYNC", PvpNotice::TellPeer);
        return true;
    }
    decidePvp(seed);
    if (pvp_->staked()) pvp_->enter(PvpPhase::Caught, nowMs_);
    else startPvpBattle();
    answerPvpStart();
    if (pvp_->phase == PvpPhase::Caught) caughtTick();
    return true;
}

// STARTED tells the challenger the flag is already gone from here, so a loss that has not
// reached flash holds it back: a reboot would still find the flag. Their next START asks again.
void Game::answerPvpStart() {
    PvpSession& p = *pvp_;
    if (p.staked() && !p.won && !p.drawn && !p.lossSaved) payFlagLoss();
    if (p.staked() && !p.won && !p.drawn && !p.lossSaved) return;
    uint8_t buf[kPvpFrameCap];
    const size_t n = encodePvpStarted(p.id, buf, sizeof(buf));
    if (n) queuePvpFrame(p.peerMac, buf, n);
}

bool Game::onPvpStarted() {
    PvpSession& p = *pvp_;
    if (!p.challenger || p.phase != PvpPhase::Arming) return false;
    if (p.staked() && !p.won) payFlagLoss();
    // A modal took the LINK screen: the duel still counts, unwatched.
    if (!linkScreenOpen()) {
        if (p.staked()) settleFlagDuel();
        endPvpSession("DUEL INTERRUPTED", PvpNotice::Silent);
        return true;
    }
    startPvpBattle();
    return true;
}

bool Game::onPvpDecline(const PvpFrame& f) {
    if (pvp_->phase != PvpPhase::Inviting) return false;
    const char* why = "DECLINED";
    switch (f.reason) {
        case PvpDeclineReason::Busy:     why = "OPERATOR BUSY"; break;
        case PvpDeclineReason::NoPet:    why = "THEY HAVE NO PET"; break;
        case PvpDeclineReason::Mismatch: why = "BUILD MISMATCH"; break;
        case PvpDeclineReason::FlagGone: why = "FLAG ALREADY BANKED"; break;
        case PvpDeclineReason::Refused:  break;
    }
    endPvpSession(why, PvpNotice::Silent);
    return true;
}

// They walked away. Once the fight is decided that changes nothing: this device plays its own
// copy to the same verdict.
bool Game::onPvpBye() {
    if (pvp_->phase == PvpPhase::Caught || pvp_->phase == PvpPhase::Fighting ||
        pvp_->phase == PvpPhase::Result)
        return false;
    endPvpSession("OPPONENT LEFT", PvpNotice::Silent);
    return true;
}

// --- The fight ---------------------------------------------------------------

void Game::decidePvp(uint32_t seed) {
    PvpSession& p = *pvp_;
    p.seed = seed;
    const PvpFighter& host = p.host ? p.local : p.remote;
    const PvpFighter& guest = p.host ? p.remote : p.local;
    // Combat's verdict is framed around player_, which is the HOST. A guest reads it
    // inverted: same fight, same winner, opposite pronoun.
    // A Draw (the turn limit, level on Health) is a loss for BOTH devices: neither side
    // won, so neither inverts it into a win.
    const Combat::Outcome o = pvpOutcome(registry_, host, guest, seed);
    p.drawn = o == Combat::Outcome::Draw;
    p.won = !p.drawn && p.host == (o == Combat::Outcome::Win);
}

void Game::startPvpBattle() {
    PvpSession& p = *pvp_;
    // Host first on both devices. That fixed seating makes two runs of the same
    // seeded Combat reach the same result.
    const PvpFighter& host = p.host ? p.local : p.remote;
    const PvpFighter& guest = p.host ? p.remote : p.local;
    fight_ = Fight::started(FightCaller::Duel);
    fight_.introLeft = kDuelIntroSteps;
    if (const PeerHello* h = peerSightings_.find(p.peerKey, nowMs_)) {
        std::snprintf(p.peerCrew, sizeof(p.peerCrew), "%s", h->crewName);
        p.peerTeam = h->team;
    }
    beginPvpBattle(fight_.combat, registry_, host, guest, p.seed);
    // The one fight in the game whose opponent is a real species rather than a
    // malbeast/boss/dummy spec, so it is the one that can reveal a creature the
    // operator has never raised. Recorded at the START, not the verdict: facing a
    // species is the glimpse, and a duel that desyncs or is walked out of was still
    // fought. This is reveal state, which pays nothing.
    markCreatureSeen(p.remote.creatureId);
    unlockAchievement(ach::kFirstDuel);
    noteMirrorMatch(p.remote.creatureId);
    p.enter(PvpPhase::Fighting, nowMs_);
    showFight();
    playSound(p.caught() ? Sound::Caught : Sound::Versus);
}

namespace {
// By DuelVerdict.
constexpr Sound kDuelVerdictSounds[] = {
    Sound::BattleWin, Sound::BattleLose, Sound::BattleLose, Sound::FlagTaken,
    Sound::BattleLose, Sound::FlagDefended, Sound::FlagLost,
};
}  // namespace

// Framed for this device: Combat's own outcome is the host's.
DuelVerdict Game::duelVerdict() const {
    const PvpSession& p = *pvp_;
    if (!p.staked())
        return p.won ? DuelVerdict::Won : p.drawn ? DuelVerdict::Draw : DuelVerdict::Lost;
    if (p.challenger) return p.won ? DuelVerdict::FlagTaken : DuelVerdict::FlagMissed;
    // A draw leaves the flag where it was, so it is the holder's defence.
    return p.won || p.drawn ? DuelVerdict::FlagDefended : DuelVerdict::FlagLost;
}

void Game::duelSides(DuelCardSide* local, DuelCardSide* rival) const {
    const auto seat = [this](DuelCardSide* side, const PvpFighter& f, const char* tag) {
        if (const CreatureDef* c = registry_.creature(f.creatureId)) {
            side->sprite = registry_.creatureSprite(*c);
            side->petName = c->displayName;
        }
        side->tag = tag;
    };
    const PvpSession& p = *pvp_;
    seat(local, p.local, p.local.tag);
    seat(rival, p.remote, p.peerTag);
    if (const CrewDef* c = activeCrew()) {
        local->crewName = c->displayName;
        local->team = c->team;
    }
    rival->crewName = p.peerCrew;
    rival->team = p.peerTeam;
}

void Game::finishPvpBattle() {
    PvpSession& p = *pvp_;
    p.enter(PvpPhase::Result, nowMs_);
    lastInputMs_ = nowMs_;   // the verdict gets its whole read, however long the fight ran
    if (p.staked()) settleFlagDuel();
    playSound(kDuelVerdictSounds[static_cast<int>(duelVerdict())]);

    char line[28];
    std::snprintf(line, sizeof(line), "%s %s", p.won ? "BEAT" : p.drawn ? "DREW WITH" : "LOST TO",
                  p.peerTag);
    log_.push(p.won ? LogEventType::CombatWon : LogEventType::CombatLost, line);
    // The lifetime duel-win tally (save v56) is a record and pays nothing, so it is the only
    // thing a friendly win saves.
    if (p.won) {
        ++player_.op.tallies.pvpWins;
        markSaveDirty();
    }
    // No applyCombatResult: no XP, Bits, Fragmentation or care signal comes of a duel.
    show(Nav::Submenu);
}

// --- Input -------------------------------------------------------------------

void Game::dismissPvpVerdict() {
    if (pvp_->verdictStep >= kDuelVerdictSteps) { clearPvpVerdict(); return; }
    pvp_->verdictStep = kDuelVerdictSteps;
    dirty_ = true;
}

void Game::clearPvpVerdict() {
    pvp_.reset();
    pvpStatus_[0] = '\0';
    resumeCaught();
    dirty_ = true;
}

int Game::pvpChallengeableKeys(uint64_t* out, int max) const {
    // Live peers only. A remembered operator cannot be challenged: a duel needs
    // both devices powered, present, and on the same rendezvous channel.
    const PeerSightings::Sighting* live[kPeerVisibleCap];
    const int n = peerSightings_.inRange(live, std::min(max, kPeerVisibleCap), nowMs_);
    for (int i = 0; i < n; ++i) out[i] = live[i]->key;
    return n;
}

}  // namespace mal
