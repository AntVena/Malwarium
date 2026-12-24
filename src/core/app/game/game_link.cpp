#include "core/app/game.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <memory>
#include <utility>

#include "core/app/game_internal.h"
#include "core/content/content_crews.h"
#include "core/model/pvp_battle.h"
#include "core/ui/duel_card.h"
#include "tunables.h"

// game_link.cpp: the game's side of other operators in range. What they are to each other is
// LinkPlay's (game/link_play.h) and who has been heard is Airwaves' (core/net/airwaves.h);
// this is what each asks of the game: what this device says about itself, the log, and a
// screen for the fight.
//
// Announcing is gated on linkWanted(), the persisted opt-in plus the stretch the PEERS and
// LINK screens raise it for, so a device with LINK off neither sends nor listens.

namespace mal {

void Game::setLinkMode(LinkMode m) {
    if (!settings_.setLink(m)) return;
    markSaveDirty();
    dirty_ = true;
}

void Game::setLocalRadioMac(const uint8_t* mac) { device_.setRadioKey(packPeerKey(mac)); }

// --- Operators in range --------------------------------------------------------

void Game::buildPeerHello(PeerHello* out) const {
    if (!out) return;
    PeerHello h;
    std::strncpy(h.tag, player_.op.hackerTag, sizeof(h.tag) - 1);
    // With no pet yet the species stays empty, and the row reads "no pet".
    if (const CreatureDef* c = player_.pet.creature) {
        std::strncpy(h.petName, c->displayName, sizeof(h.petName) - 1);
        h.stage = static_cast<uint8_t>(c->stage);
    }
    if (const CrewDef* c = activeCrew()) {
        std::strncpy(h.crewName, c->displayName, sizeof(h.crewName) - 1);
        h.team = c->team;
    }
    // Rank is unbounded in the model but one byte on the wire; clamping beats wrapping a
    // rank-260 operator back to 4.
    h.rank = static_cast<uint8_t>(std::min(player_.op.hackerRank, 255));
    linkPlay_.advertise(*this, &h);
    *out = h;
}

bool Game::registerPeer(const uint8_t* mac, const uint8_t* payload, size_t len) {
    PeerHello hello;
    const PeerHeard heard = air_.hearPeer(mac, payload, len, nowMs_, &hello);
    if (heard == PeerHeard::NotAPeer || heard == PeerHeard::StillHere) return false;
    log_.push(LogEventType::ItemGained, hello.tag[0] ? hello.tag : "UNKNOWN OP");
    dirty_ = true;
    return heard == PeerHeard::MetNew;
}

void Game::meetPeer(uint64_t key, const PeerHello& hello) {
    air_.meetPeer(key, hello, nowMs_);
    dirty_ = true;
}

void Game::noteScanSweepDone() {
    air_.networks().clearSweepAsk();
    linkPlay_.sweepDone(*this);
}

// --- A duel's screen -----------------------------------------------------------

void Game::payHeldFlag() { takeFoundCache(rollHandshakeCaptureCacheId(rollD100())); }

DuelRoom Game::duelRoom() const {
    if (nav_ == Nav::ModalCSF) return DuelRoom::NoPet;
    return screenRow(nav_).caught == Caught::Interrupts ? DuelRoom::Open : DuelRoom::Waits;
}

void Game::openLinkScreen(uint64_t focus) {
    face_ = Face::Hacker;
    cursor_ = 0;
    while (enteredHackerId() != HackerSlotId::Link) ++cursor_;
    show(Nav::Submenu);
    const PeerSightings::Sighting* near[kPeerVisibleCap];
    int row = air_.peers().inRange(near, kPeerVisibleCap, nowMs_);   // the list's own order
    while (row > 0 && near[row - 1]->key != focus) --row;
    link_.enter(row > 0 ? row - 1 : 0);
}

void Game::cutInForDuel() {
    caughtFrom_.reset(new CaughtFrom{face_, nav_, cursor_, fight_});
    openLinkScreen();
    lastInputMs_ = nowMs_;
}

void Game::showDuel(const PvpSession& s) {
    fight_ = Fight::started(FightCaller::Duel);
    fight_.introLeft = kDuelIntroSteps;
    // Host first on both devices: that fixed seating is what makes two runs of the same
    // seeded Combat reach the same result.
    beginPvpBattle(fight_.combat, registry_, s.host ? s.local : s.remote,
                   s.host ? s.remote : s.local, s.seed);
    // The opponent is a real species, so facing it reveals one the operator may never have
    // raised, whatever becomes of the fight.
    markCreatureSeen(s.remote.creatureId);
    unlockAchievement(ach::kFirstDuel);
    noteMirrorMatch(s.remote.creatureId);
    showFight();
}

void Game::finishDuel() {
    lastInputMs_ = nowMs_;   // the verdict gets its whole read, however long the fight ran
    linkPlay_.fightFinished(*this);
    show(Nav::Submenu);
}

void Game::duelClosed() {
    if (!caughtFrom_) return;
    const std::unique_ptr<CaughtFrom> from = std::move(caughtFrom_);
    // Off the LINK screen, something else owns the device now, as it would have done had it
    // cut into the held screen directly.
    if (!linkScreenOpen()) return;
    // Not show(): the held screen carries on from where it stood, its rules page still open
    // if it was.
    face_ = from->face;
    nav_ = from->nav;
    cursor_ = from->cursor;
    fight_ = std::move(from->fight);
    lastInputMs_ = nowMs_;
}

}  // namespace mal
