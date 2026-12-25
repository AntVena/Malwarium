// level_curves.h: what a stat point buys. Every curve and rung a level feeds, as pure
// functions of a point count, and the Defence curve a hit is read through. The magnitudes are
// in tunables.h; applyLevelStatPoints (combat_factory.h) is what lands them on a fighter.
#pragma once

namespace mal {

// The level-Power % bonus for `points` earned Power points, and the max-Health % bonus (of
// the pet's body) for `points` earned max-Health points. Both ACCELERATE past their
// specialisation point (tunables.h), and neither caps.
int levelPowerPct(int points);
int levelHealthPct(int points);

// Defence's investment tiers, each a total function of the earned Defence points: what
// the stat buys past a rung besides more rating (tunables.h explains which and why).
//
// pierce resist: the % an attack's own armorPiercePct is cut by before it is applied. brace
// retain: what Defence investment ADDS to the baseline share of an unspent one-shot brace
// that carries to the next hit (kBraceRetainBasePct). 0 below the threshold, so an
// uncommitted pet keeps only the baseline.
int levelDefensePierceResistPct(int points);
int levelDefenseBraceRetainPct(int points);
int levelDefenseBackscatterPct(int points);

// Power's and max-Health's own tiers, the same shape: a total function of the earned
// points, 0 below the rung. (Their T1 is not here: it is the accelerating band, which
// levelPowerPct/levelHealthPct already carry.)
int levelPowerPiercePct(int points);
int levelPowerGuardSmashPct(int points);
int levelHealthScrubPct(int points);
int levelHealthOwnDamagePct(int points);

// Speed's three. T1 and T3 are totals like the rest; T2 is the exception: the underdog
// bonus needs an opponent, so it takes both sides' point counts and applySpeedRivalry
// (combat.h) calls it once both exist. It returns the EXTRA initiative, already clamped so the
// catch-up can reach parity and never pass it (a rung that let 16 points out-run 20
// would invert the stat it is attached to).
int levelSpeedFirstStrikeMult(int points);
int levelSpeedAdrenalinePerStep(int points);
int levelSpeedUnderdogBonus(int points, int enemyPoints);

// The Defence stat's DEF rating, for `points` earned Defence points: linear and uncapped
// (kLevelDefensePerPoint). Shared with the DeepWeb dive's rolled enemies, held to the same
// curve the pet is.
int levelDefenseRating(int points);

// THE DEFENCE CURVE: what a hit of `dmg` is worth after a DEF rating of `defense`. At or
// above zero it lands at dmg * 100 / (100 + defense): every point is +1% effective Health
// and no rating reaches immunity, so nothing needs a cap. Below zero it lands at
// dmg * (2 - 100 / (100 - defense)), so shredded armour costs up to double and never more.
// Every site that puts damage through a fighter's Defence calls this, so the curve is one
// answer rather than one per mechanic.
int defendedDamage(int dmg, int defense);
// The same curve read as the share of a hit it removes, in whole percent: negative when
// the rating is (a hit lands heavier). For prose and panels, and for mechanics authored
// against "the wall's cut" (kRansomSeizedWallPct); the attack path uses defendedDamage.
int defenseCutPct(int defense);

// OVERFLOW: what a bonus the brace cap refused is worth instead, in max-Health. The one
// pool nothing caps. `body` is healthBody (combatant.h) of the fighter being paid. A pet
// already at the brace cap earns nothing from the next Defence point or absorbed move
// otherwise, and no screen says so.
//
// Paid at the level table's rate: `perPointPct` is what one point bought of the clamped
// stat, converted into max-Health. One max-Health point's % of `body` per point refused.
// Nothing new to tune, and overflowing is never worth MORE than not overflowing. Pays a
// pet's EARNED bonuses only, never a spec-built enemy.
int capOverflowHealth(int overflowPct, int perPointPct, int body);

} // namespace mal
