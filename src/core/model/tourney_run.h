// tourney_run.h: one ROCK THE DOCK bracket, a run (CONTRIBUTING, "Where state lives").
// From the draw on the EXPL arena row until the operator dismisses its verdict. Each
// bout is its own Fight; this holds the bracket between them. Every entrant is derived
// from the seed (core/model/tournament.h), so the run is four bytes plus the opponent it
// has seated. It survives a reboot, so it maps itself to the save (SaveTourney) the way
// a record does.
//
// Game holds it only while a bracket is in play, verdict included: dismissing the
// verdict drops it.
#pragma once

#include <cstdint>
#include <optional>

#include "core/model/save.h"
#include "core/model/tournament.h"
#include "tunables.h"

namespace mal {

// Ready is a bracket still being fought. The other two are terminal banners the operator
// has yet to dismiss, and they persist, so a device put down on the verdict still shows
// it after a reboot.
enum class TourneyPhase : uint8_t { Ready, Eliminated, Champion };

// What taking the title landed, after the operator's own bonuses.
struct TourneyPurse {
    int bits = 0;
    int xp = 0;
    bool modKept = false;   // false: the storage already held its cap of the mod drawn
};

struct TourneyRun {
    uint32_t seed = 1;   // never 0: a zero seed in the save means no run
    uint8_t alive = 0;   // survivor bitmask over kTourneySlots
    uint8_t round = 0;   // 0..kTourneyRounds-1
    TourneyPhase phase = TourneyPhase::Ready;
    // The next bout's opponent, built from the seed rather than saved. Building one walks
    // the move and mod tables, so it is seated once per round (seatOpponent) and the
    // bracket screen and the bout both read the held copy.
    TourneyFighter opponent;
    // Set as the title pays. Not saved: a verdict read again after a reboot says only that
    // the purse was paid.
    std::optional<TourneyPurse> purse;

    // A fresh bracket, round one's other pairings already settled, so the field the operator
    // reads before their own opening bout is the true one.
    static TourneyRun drawn(const ContentRegistry& reg, uint32_t seed) {
        TourneyRun r;
        r.seed = seed ? seed : 1u;
        r.alive = static_cast<uint8_t>((1u << kTourneySlots) - 1);
        tourneyResolveRound(reg, r.seed, r.round, r.playerSlot(), r.alive);
        return r;
    }

    int playerSlot() const { return tourneyPlayerSlot(seed); }
    // The slot the operator faces next, or -1 once the run has a verdict.
    int opponentSlot() const {
        if (phase != TourneyPhase::Ready) return -1;
        return tourneyOpponentSlot(alive, playerSlot(), round);
    }
    void seatOpponent(const ContentRegistry& reg) {
        const int opp = opponentSlot();
        opponent = opp >= 0 ? tourneyEntrant(reg, seed, opp) : TourneyFighter{};
    }
    // The operator's own bout is over. Anything but a win ends the run: a loss, a draw or a
    // walk-out. A win takes the title, or opens the next round, its other pairings settled
    // before the operator sees who they climbed to.
    void settleBout(const ContentRegistry& reg, bool won) {
        const int opp = opponentSlot();
        const int beaten = won ? opp : playerSlot();
        if (opp >= 0) alive &= static_cast<uint8_t>(~(1u << beaten));
        if (!won) phase = TourneyPhase::Eliminated;
        else if (++round >= kTourneyRounds) phase = TourneyPhase::Champion;
        else tourneyResolveRound(reg, seed, round, playerSlot(), alive);
        seatOpponent(reg);
    }

    SaveTourney saved() const {
        SaveTourney s;
        s.seed = seed;
        s.alive = alive;
        s.round = round;
        s.phase = static_cast<uint8_t>(phase);
        return s;
    }
    // A zero seed is no run. A round past the last is held on the last, and a phase byte
    // this build does not have reads as Ready, so a stale save resumes a fightable run
    // rather than a screen stuck on a verdict it cannot dismiss. A Ready run with nobody
    // left to face could never end, so it is no run either. The opponent is not seated
    // here: the bracket screen seats it on entry.
    static std::optional<TourneyRun> loaded(const SaveTourney& s) {
        if (s.seed == 0) return std::nullopt;
        TourneyRun r;
        r.seed = s.seed;
        r.alive = s.alive;
        r.round = s.round < kTourneyRounds ? s.round : static_cast<uint8_t>(kTourneyRounds - 1);
        r.phase = s.phase <= static_cast<uint8_t>(TourneyPhase::Champion)
                      ? static_cast<TourneyPhase>(s.phase)
                      : TourneyPhase::Ready;
        if (r.phase == TourneyPhase::Ready && r.opponentSlot() < 0) return std::nullopt;
        return r;
    }
};

}  // namespace mal
