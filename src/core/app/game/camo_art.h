// camo_art.h: which creature's art a borrowed coat of colours is sampled from (FX_CAMO), in a
// fight and at rest. Registry lookups only, so a tick can ask every beat; turning the answer
// into tones is the draw's (core/render/camo.h).
#pragma once

#include "core/content/defs.h"
#include "core/render/camo.h"

namespace mal {

class ContentRegistry;
struct SpriteData;

// The art `t` names, or null for nothing to wear. Rival answers with `rivalSprite`; Line with
// that line's own creature at the wearer's stage, so a pet channelling Ransomware looks like a
// Ransomware of its own tier rather than like that line's hatchling.
const SpriteData* camoTargetSprite(const ContentRegistry& reg, const CamoTarget& t,
                                   const char* rivalSprite, Stage wearer);

// The family a resting `pet`'s `slot`-th drift reaches for (core/model/idle_camo.h), at the pet's
// own tier: every family but its own, in roster order, so no two in a row wear the same colours.
const SpriteData* restingCamoSprite(const ContentRegistry& reg, const CreatureDef* pet, int slot);

}  // namespace mal
