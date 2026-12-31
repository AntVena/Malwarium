// port_knock.h: the rules of PORT KNOCK, with no rendering and no Game.
// The daemon knocks a sequence on three ports, and the player knocks it back. Each one repeated
// makes the next a knock longer, and the first wrong knock ends the run.
// The only clock is the daemon's own playing: an answer can take as long as it likes, which makes
// this the cabinet for a player whose hands are slower than their head.
#pragma once

#include <cstdint>

#include "core/model/run_clock.h"

namespace mal {

// Three buttons, so three ports.
constexpr int kKnockPorts = 3;
constexpr int kKnockFirstLength = 3;
// The longest sequence there is. A run that gets here keeps being asked for this many.
constexpr int kKnockMaxLength = 99;

// Grown keeps every knock already learned and adds one. Fresh is a new sequence every round.
enum class KnockOrder : uint8_t { Grown, Fresh };

class PortKnock {
  public:
    enum class State : uint8_t {
        Listening,   // the daemon is knocking
        Answering,   // the player is
        Shut,        // a wrong knock: the run is over
    };
    // What one press did.
    enum class Knock : uint8_t { Ignored, Right, Opened, Wrong };

    // `stepMs` is the time from one of the daemon's knocks to the next.
    void reset(uint32_t seed, uint32_t stepMs, KnockOrder order);

    void tick(uint32_t dtMs);
    // Ignored while the daemon is still knocking, so an eager press costs nothing.
    Knock knock(int port);

    State state() const { return state_; }
    bool running() const { return state_ != State::Shut; }
    // The port lit up right now, whoever is knocking, or -1.
    int lit() const;
    int length() const { return length_; }
    int answered() const { return answered_; }   // knocks of this sequence already repeated
    int heard() const;                           // ...and already played
    int best() const { return best_; }           // the longest sequence repeated
    int missed() const { return missed_; }       // the wrong port, or -1
    int wanted() const { return sequence_[answered_]; }   // the port the next answer needs

    RunClock& clock() { return clock_; }
    const RunClock& clock() const { return clock_; }

  private:
    void listen();
    uint8_t draw();

    uint8_t sequence_[kKnockMaxLength] = {0};
    uint32_t rng_ = 1;
    RunClock clock_;
    uint32_t stepMs_ = 1;
    uint32_t elapsed_ = 0;   // into the daemon's playing
    uint32_t flash_ = 0;     // left of the light on the player's own knock
    int length_ = kKnockFirstLength;
    int answered_ = 0;
    int best_ = 0;
    int pressed_ = -1;
    int missed_ = -1;
    KnockOrder order_ = KnockOrder::Grown;
    State state_ = State::Listening;
};

}  // namespace mal
