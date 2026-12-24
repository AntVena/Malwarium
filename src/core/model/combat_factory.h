// combat_factory.h: stands a fighter up. Every Combatant in the game is built here, from a pet's
// live state or from an enemy's spec, with everything the registry knows already resolved so
// the turn engine never reads it.
#pragma once

#include "core/content/defs.h"
#include "core/model/combat.h"
#include "core/model/combat_enemy.h"

namespace mal {

class ContentRegistry;
class ModSlots;       // MODS: combat passives
class MoveLoadout;    // equipped moves

// Fill `c.chainFollow` from each equipped move's MoveDef::chainNextId, resolved against
// the chain-step table. Called by every Combatant builder (the player's pet, a PVE
// enemy and a duel/arena fighter), because a chain belongs to the move and so to
// whoever holds it. Idempotent; safe to call after `moves` is final.
void resolveChains(const ContentRegistry& reg, Combatant& c);

// Build the wildcard draw pools for every slot of `c` holding a metamorphic row, resolved
// against `stage` (see the definition). Sets Combatant::polymorphic when any slot does.
void buildWildPools(const ContentRegistry& reg, Combatant& c, Stage stage);

// Build the player Combatant from live game state (active pet + loadouts + mods).
Combatant makePlayerCombatant(const ContentRegistry& reg, const CreatureDef& pet,
                              const MoveLoadout& moves, const ModSlots& mods);

// Fold a pet's earned per-level stat points into an already-built Combatant, in the
// order power / defense / speed / maxHealth. Additive on top of the branch multipliers
// and mods, and it refills Health so the raised maximum starts full.
//
// A free function rather than part of makePlayerCombatant because two callers must
// produce byte-identical results from it: the Game building its own pet
// (game_combat.cpp) and makePvpCombatant rebuilding a REMOTE pet from its wire spec
// (core/model/pvp_battle.h). A duel's two devices resolve the same seeded fight only
// while both sides' stats agree exactly, so this arithmetic lives in exactly one place.
void applyLevelStatPoints(Combatant& c, const int statPoints[kLevelStatCount]);

// Build an enemy Combatant from a spec.
Combatant makeEnemyCombatant(const ContentRegistry& reg, const CombatEnemy& spec);

} // namespace mal
