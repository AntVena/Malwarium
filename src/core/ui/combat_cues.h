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

// What a fighter's body does this beat. A flinch is a hit that hurtPoseEarned says it
// answers.
enum class FighterAct : uint8_t { Idle, Swing, Flinch };

// Which authored clip shows `act`. A creature missing the pose it is asked for falls back
// to its idle, so a sheet may author any subset.
//
// A combatant with no creature behind it (a sprite-named enemy spec, i.e. a wild malbeast)
// has no clips to name, so its poses come from the SHEET: one with a second row is idle on
// row 0 and attack on row 1 (tools/gen_malbeast_art.py), and shows row 1 only while it
// swings. Pass that fighter's `sprite` for this; without one, or with a one-row sheet, the
// answer is nullptr and the draw reads the row-0 breathe loop as before.
const AnimClip* fightPose(const Combatant& c, FighterAct act,
                          const SpriteData* sprite = nullptr);

// How big a single hit has to be, as a percentage of the TARGET's own maxHealth, before
// the target reacts with its body (the authored `hurt` pose and the knock-back that
// carries it). Fighters alternate, so a reaction to any landed damage would fire every
// other beat and a permanently flinching creature has no idle left to flinch out of.
// Measured against maxHealth rather than flat, so the bar asks the same question of a
// Process form and a Daemon with four times the pool.
constexpr int kHeavyHitPctOfMax = 20;

// Is a hit of `damage` a heavy one for `target`, by the bar above? Both BODY cues ask it
// (the authored flinch and the knock-back), so the two are one reaction. The impact flash
// and damage popup do not ask; they fire for every landed hit, so this reserves the
// REACTION without hiding the damage.
bool heavyHit(const Combatant& target, int damage);

// Has `target` earned the flinch for a hit of `damage`? A heavy hit earns it, and a
// locked fighter always holds it, as the state it is stuck in. The SHOVE does not follow
// the lock: a fighter that cannot act is not being hit harder.
bool hurtPoseEarned(const Combatant& target, int damage);

// The strike mark a fighter's last swing draws: which source's sheet, and which half of
// that source's pair.
//
// Keyed on the MOVE's line, not the creature's, because what is being shown is what was
// SWUNG. The sheet is the line's UI_STRIKE_<LINE> where one is drawn, else the common one,
// so a new family gets its mark by drawing it. So a wild with no line still shows a line's mark
// when it casts a line's move; a Metamorphic pet shows the mark of whatever its wildcard rolled;
// and a cast with no line (the common pool) shows the common mark.
//
// The variant walks the FIGHT's swing count (Combat::strikeCount), so no two blows in a
// row draw the same frame. Counting per FIGHTER instead makes two same-line fighters
// advance in lockstep, so every second pair of consecutive attacks repeats.
struct StrikeMark {
    const SpriteData* sheet;
    int variant;
};
StrikeMark strikeMark(const ContentRegistry& reg, const Combatant& actor, int strikeSeq);

// Whose colours `c`'s live cast puts it in, against the fighter opposite: the state
// CombatCamo's level eases toward. Gated on the CAST rather than on who is casting,
// following a wildcard slot through to what it rolled: moveAllowedForLine (content/move_defs.h)
// holds every other line to its own moves, so a cast whose line differs from its caster's
// belongs to a metamorphic pet. A state: lastMoveIdx and lastRolled change only when that
// fighter acts, so an answer holds across any number of rival turns.
//
// THE RIVAL comes first: the pet swings the thing in front of it in that thing's own
// palette. A cast is theirs when the rolled move sits in their kit (matched by id) or
// belongs to their line. THE LINE answers when the roll came from another line's pool and
// the rival has nothing to do with it: the common case in a wild encounter. OWN colours
// are what a roll into the generic roster leaves.
CamoTarget camoTarget(const Combatant& c, const Combatant& rival);

} // namespace mal
