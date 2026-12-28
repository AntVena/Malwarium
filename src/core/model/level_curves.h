// level_curves.h: what a stat point buys, as functions of a point count, and the curve Defence is
// read through. tunables.h has the magnitudes and why each rung is what it is.
#pragma once

namespace mal {

// Of attack power, and of the body. Each speeds up past its first rung, and neither caps.
int levelPowerPct(int points);
int levelHealthPct(int points);

// Defence's rungs, 0 below each: the % taken off an attack's pierce, the % ADDED to
// kBraceRetainBasePct, and the % of absorbed damage dealt back.
int levelDefensePierceResistPct(int points);
int levelDefenseBraceRetainPct(int points);
int levelDefenseBackscatterPct(int points);

// Power's and Health's. Their first is the faster rate above.
int levelPowerPiercePct(int points);
int levelPowerGuardSmashPct(int points);
int levelHealthScrubPct(int points);
int levelHealthOwnDamagePct(int points);

// Speed's. The underdog bonus is EXTRA initiative against that rival's points, and stops at drawing
// level.
int levelSpeedFirstStrikeMult(int points);
int levelSpeedAdrenalinePerStep(int points);
int levelSpeedUnderdogBonus(int points, int enemyPoints);

// Linear and uncapped. Endless zones roll their enemies on it too.
int levelDefenseRating(int points);

// What a hit of `dmg` lands for: dmg * 100 / (100 + defense), so no rating is immunity. Below zero,
// dmg * (2 - 100 / (100 - defense)), which never quite doubles. All damage through Defence comes
// here.
int defendedDamage(int dmg, int defense);
// The same as the share of a hit removed, negative below zero. For what a panel says, and for
// kRansomSeizedWallPct.
int defenseCutPct(int defense);

// The max Health paid for a bonus the brace cap turned away, at one Health point's rate for each
// point refused, so going past the cap is never worth more than staying under it. `perPointPct` is
// what one point bought of the capped stat, and `body` is healthBody. For what a pet earned, never
// for a built enemy.
int capOverflowHealth(int overflowPct, int perPointPct, int body);

} // namespace mal
