// combat_stage.h: where the two fighters stand, and how far either may be moved from there.
// Published apart from the draw because the app resets a guardian's flock into a seat and the
// gates sample the bands, and both must read the stage's own numbers.
#pragma once

namespace mal {

struct SpriteData;

// Where the fighters' feet sit: high enough that the tallest cell the game can field clears
// the chrome above, low enough that the pet's own block below (status strip, passive strip,
// gauge and numeric, last-move line) is not packed against the hint band.
constexpr int kCombatSpriteShelf = 140;

// The stage's scale, stated rather than measured by the gates that sample a body: a band
// sized for a different scale would go quiet instead of failing.
constexpr int kCombatStageNum = 1, kCombatStageDen = 1;
// The tallest creature cell the game may field (CONTRIBUTING: max 128x64 logical), at
// stage scale, so the seat band runs kCombatMaxBodyH up from the shelf.
constexpr int kCombatMaxBodyH = 64 * kCombatStageNum / kCombatStageDen;
// The furthest a fighter is ever displaced from its seat: it may be lunging and taking a
// hit on the same beat, so a window that must contain a whole fighter has to allow both.
constexpr int kCombatMaxMotionPx = 32;

// Where the two fighters stand, in active px, and the CLASH LANE between them.
//
// The lane keeps two creatures from merging into one unreadable mass, and is where the
// strike mark is drawn, so it is reserved FIRST and each fighter seated against one of its
// edges. Fixed boxes with the gap left over cannot do this: the widest Daemon draws 96px
// against a 60px box, so the two biggest fighters would meet in the middle. The bands
// measure the drawing (SpriteData::contentX0), because a cell is often much wider than
// what is drawn in it.
//
// EVERY fight is framed at 1/1 (the creature's authored pixels, one panel pixel each)
// for two reasons. It resamples nothing, where the device's usual x1.75 cannot hold two
// content-full Daemon cells (336px against the stage's 220; at 1/1 the same pair wants
// 192). And it is ONE scale, which is what keeps SIZE meaning STAGE: a per-fight camera
// drew a Daemon at 73px beside a Process at 70. Held at 1/1 a Process is 27-40px and a
// Daemon 73-96 in every fight.
//
// The room this frees goes to motion: the lane is wide enough for a strike mark to cross,
// and the lunge and recoil are big enough to see (kAttackHop, kImpactNudge). CROPPING
// survives as a last resort for a pair too wide even at 1/1: it cuts at the outer screen
// edges, and only on whichever fighter is over half the room. No pairing in the roster
// reaches it.
struct CombatStage {
    int localX = 0, localW = 0; // the local pet's drawn band (localX may be negative)
    int rivalX = 0, rivalW = 0; // its rival's
    int laneX = 0, laneW = 0;   // the clash lane, always fully on canvas
    // The stage's scale, as the blitter's num/den. Carried on the stage rather than read
    // from a constant at each draw, so everything seated here (fighters, replicas, a
    // worm's slot pitch, the strike mark, the wind-up marker) is at ONE scale.
    int num = 1, den = 1;
};

// The seat a fighter with NO SHEET holds, in active px at the stage's 1/1 scale: one
// standard creature cell. Two kinds of fighter use it, told apart by `isSwarm`
// (CombatEnemy, core/model/combat.h): one whose art is missing draws nothing, and an area
// guardian, which has no sheet, draws its flock into this box (FX_SWARM,
// core/render/swarm.h).
//
// Published because the ENGINE resets that flock into the cell (Game::startGuardianCombat)
// and a flock is told how big its box is and never where it is, so this is the one number
// the model and the stage have to agree on.
constexpr int kSwarmSeatW = 56;
constexpr int kSwarmSeatH = 56;

// Seat a fight. Either sprite may be null: a fighter with no art still holds a
// standard-cell seat, so a missing sprite's side stays empty and the other fighter
// keeps its place.
CombatStage combatStage(const SpriteData* localSprite, const SpriteData* rivalSprite);

// A fighter's motion this beat, held inside the canvas. `motion` is its total offset from
// its seat in active px, `bandX`/`bandW` the seat, and `outward` the seat's direction away
// from the clash lane: -1 left, +1 right.
//
// Every cue that moves a struck fighter pushes it outward, where the stage has least room:
// the widest pairings stand closest to the screen edge, so a flat shove would walk a
// fighter off it. The motion is therefore HELD rather than sized down for the worst
// pairing: a fighter with room takes the full travel and one without takes what it has.
// INWARD motion is never held, the lane being reserved for it.
int heldOnStage(int motion, int bandX, int bandW, int outward);

} // namespace mal
