// combat_cues.h: what the last exchange looks like on the two bodies: which pose a fighter
// holds, whether a hit is big enough to move it, whose strike mark crosses the lane and whose
// colours a borrowed move puts it in. Rules about the fight, asked by the stage that draws
// them (core/ui/combat_fighters.cpp) and by the app, which eases the camouflage.
#pragma once

#include <cstdint>

#include "core/render/camo.h"   // CamoTarget

namespace mal {

class ContentRegistry;
struct SpriteData;
struct Combatant;
struct AnimClip;

// A flinch is a hit that hurtPoseEarned says it answers.
enum class FighterAct : uint8_t { Idle, Swing, Flinch };

// A pose the creature was not drawn falls back to its idle. A wild malbeast has no clips, only a
// sheet: with a second row it attacks on that one, so pass `sprite` for it. nullptr is the plain
// row-0 loop.
const AnimClip* fightPose(const Combatant& c, FighterAct act,
                          const SpriteData* sprite = nullptr);

// The share of its own max Health one hit has to take before a fighter reacts to it. Answering
// every hit would leave it always flinching.
constexpr int kHeavyHitPctOfMax = 20;

// The flinch and the knock-back both ask, so they are one reaction. The flash and the popup do not:
// they show every hit.
bool heavyHit(const Combatant& target, int damage);

// A heavy hit earns it, and a locked fighter holds it throughout. Only the pose: being locked does
// not shove anyone.
bool hurtPoseEarned(const Combatant& target, int damage);

// By the MOVE's line and not the creature's: UI_STRIKE_<LINE> where there is one, or else the
// common one. The variant walks the whole fight's swings (Combat::strikeCount), so no two blows
// running look the same.
struct StrikeMark {
    const SpriteData* sheet;
    int variant;
};
StrikeMark strikeMark(const ContentRegistry& reg, const Combatant& actor, int strikeSeq);

// Whose colours a cast puts `c` in, which only a Metamorphic pet can change: every other line casts
// its own moves (moveAllowedForLine). The rival's when it knows the move or its line does, else the
// line the move came from, else its own.
CamoTarget camoTarget(const Combatant& c, const Combatant& rival);

} // namespace mal
