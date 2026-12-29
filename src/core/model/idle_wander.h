// idle_wander.h: where a resting creature stands in the habitat. A short trip, a pause, another
// trip, read by its Locomotion (content/creature_defs.h).
//
// Offsets are LOGICAL px from the anchor, +x right and +y UP off the shelf; the habitat scales
// them. The random stream is its own and never Game::rng_: this advances every heartbeat, and a
// loot roll must not depend on how long the player left the pet on its shelf.
#pragma once

#include <cstdint>

#include "core/content/defs.h"   // Locomotion
#include "core/render/sprite.h"   // Facing

namespace mal {

// Logical px. The pet's cell has 36 to spare either side and more overhead; short of both, so the
// widest sprite clears the bezel and the caption band and hunger alert keep the air above it.
constexpr int kWanderHalfSpanX = 24;
constexpr int kWanderRiseMax = 22;

class IdleWander {
public:
    // One heartbeat. The locomotion comes every beat, so a hatch, an evolution or a loaded save
    // needs no reset.
    void step(Locomotion loco);

    // Held on the anchor, for an egg, whose readout is drawn directly above it.
    void park();
    // Straight for (x, y) at a chase pace, turned `toward` (core/model/idle_feeding.h). A floor
    // mover's y stays 0. The next step() rests here and then picks a trip of its own.
    void chase(Locomotion loco, int x, int y, Facing toward);

    int offsetX() const { return x_; }   // logical px, + right of the anchor
    int offsetY() const { return y_; }   // logical px above the shelf, never below it

    // Mid-trip, so a walk clip steps on exactly the beats the anchor moves. Distance alone would
    // walk a parked creature on the spot: the next trip is already chosen while it rests.
    bool travelling() const {
        return rest_ == 0 && (x_ != targetX_ || y_ != targetY_);
    }

    // The last direction it moved in, which a resting pet keeps. Right before its first trip, the
    // way the roster's sheets face (core/render/sprite.h).
    Facing heading() const { return heading_; }

    // Whether the shelf bob rides on top. A swimmer already moves continuously, and a Ground mover
    // never leaves the floor.
    static bool bobs(Locomotion loco) {
        return loco != Locomotion::Swim && loco != Locomotion::Ground;
    }

    // So several on one screen (a worm and its copies) do not march in step.
    void seed(uint32_t s) { rng_ = s; }

private:
    void moveAs(Locomotion loco);   // a different way of moving starts from the anchor
    void retarget();
    // Somewhere new on one axis: `reach` px at most from `from`, inside [lo,hi].
    int hop(int from, int reach, int lo, int hi);
    uint32_t roll(uint32_t span);   // 0..span-1, off this component's own stream

    int x_ = 0, y_ = 0;             // where the anchor is now
    int targetX_ = 0, targetY_ = 0; // ...and where this trip is taking it
    int rest_ = 0;                  // heartbeats left parked before the next trip
    Facing heading_ = Facing::Right;   // last direction actually travelled; see heading()
    Locomotion loco_ = Locomotion::Walk;
    uint32_t rng_ = 0x2545f491u;
};

}  // namespace mal
