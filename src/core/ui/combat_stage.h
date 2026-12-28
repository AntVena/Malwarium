// combat_stage.h: where the two fighters stand, and how far either may be moved from there. Apart
// from the draw because the app resets a guardian's flock into a seat by the same numbers.
#pragma once

namespace mal {

struct SpriteData;

// Where the feet sit: the tallest cell clears the chrome above, and the pet's own block below is
// clear of the hint band.
constexpr int kCombatSpriteShelf = 140;

// The tallest cell a creature may have (CONTRIBUTING.md).
constexpr int kCombatMaxBodyH = 64;
// From the screen's edge, for a body holding its seat.
constexpr int kStageEdge = 2;
// The furthest a fighter moves from its seat, lunging and being hit on the same beat.
constexpr int kCombatMaxMotionPx = 32;

// In active px. The lane keeps two creatures from merging, and holds the strike mark, so it is
// reserved FIRST and each fighter seated against an edge of it. The bands measure the drawing
// (SpriteData::contentX0), since a cell is often much wider than what is in it.
//
// Every fight is drawn at 1/1. Two of the widest Daemons fit no larger, and one scale is what keeps
// size meaning stage. Between those two the lane is exactly as wide as the mark, so no art may be
// drawn wider than 96px.
struct CombatStage {
    int localX = 0, localW = 0;   // the local pet's drawn band
    int rivalX = 0, rivalW = 0;   // its rival's
    int laneX = 0, laneW = 0;     // the clash lane
};

// The seat of a fighter with no sheet, one standard cell: a guardian's flock is drawn in it, and
// one whose art is missing leaves it empty. Game::startGuardianCombat resets the flock into the
// same box.
constexpr int kSwarmSeatW = 56;
constexpr int kSwarmSeatH = 56;

// Either sprite may be null, and that side still holds its seat.
CombatStage combatStage(const SpriteData* localSprite, const SpriteData* rivalSprite);

// A fighter's whole offset from its seat, held inside the canvas. `bandX` and `bandW` are the seat,
// and `outward` points away from the lane: -1 left, +1 right. The widest pairs stand nearest the
// edge, so a blow moves a fighter as far as it has room for. Inward is never held: the lane is
// there for it.
int heldOnStage(int motion, int bandX, int bandW, int outward);

} // namespace mal
