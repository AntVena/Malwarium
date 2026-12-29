// content_homes.h: which backdrop stands behind a creature in the habitat, and in a fight with no
// place of its own. DERIVED, in this order:
//
//   1. ITS LINE, when that has earned a place of its own.
//   2. ITS LOCOMOTION, which always answers, and keeps the place agreeing with how the habitat
//      moves it (core/model/idle_wander.h): no swimmer over a plank floor.
//
// Not a field on CreatureDef, where every row would restate its line's answer. A creature that
// wants its own place gains a row here.
#pragma once

#include <cstring>

#include "core/content/defs.h"
#include "core/render/scene_id.h"

namespace mal {

// The lines with a place of their own. Everything not named here falls through to how
// the creature moves, which is the answer for most of the roster and is not a gap.
struct LineHome {
    const char* line;
    SceneId scene;
};
inline constexpr LineHome kLineHomes[] = {
    // Phishing lives under a pier with a lure hanging in it: the water is the setting,
    // the bait is the point, and half this line walks anyway.
    {"phishing", SceneId::BaitShallows},
    // Ransomware is kept behind someone else's fence, looking at what it has shut.
    {"ransomware", SceneId::RansomLot},
};

// How a creature moves, and therefore what is around it when nothing more specific is
// known. Every Locomotion answers: this is the floor of the chain, not a default that
// might be missing.
inline constexpr SceneId sceneForLocomotion(Locomotion loco) {
    switch (loco) {
        case Locomotion::Swim: return SceneId::KelpDrift;
        case Locomotion::Fly:  return SceneId::CirrusDeck;
        case Locomotion::Ground: return SceneId::StrataBurrow;
        // Walk and Static share the yard. An egg is not going anywhere, and where it
        // sits is where the thing inside it will stand once it can.
        default: return SceneId::ServerYard;
    }
}

// The chain: the creature's line if that line has a place, otherwise how it moves.
inline SceneId sceneForCreature(const CreatureDef& c) {
    if (c.line)
        for (const LineHome& h : kLineHomes)
            if (std::strcmp(h.line, c.line) == 0) return h.scene;
    return sceneForLocomotion(c.locomotion);
}

}  // namespace mal
