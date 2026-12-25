// worm_replicas.h: the Worm line's copies: what one is worth when it spawns, and which body
// a hit lands on. Total functions of a Combatant's own replica array, so the balance they
// encode is assertable without resolving a fight.
#pragma once

#include <cstdint>
#include <vector>

#include "core/content/defs.h"

namespace mal {

struct Combatant;

// One live copy a Worm has replicated into a replication slot (Combatant::wormReplicas).
// Not a Combatant: a replica never takes a turn, rolls a move or enters the speed
// scheduler. It is a piece of its parent's state that happens to be drawn separately. A
// third actor with its own initiative would be a third thing for a linked duel's two RNG
// streams to disagree about (core/model/pvp_battle.h).
//
// So a replica does two things: it SOAKS an attack aimed at it (wormTargetWeights) and, if
// an attacker, PILES onto its parent's swings (wormReplicaDamage). Transient, per-fight.
struct WormReplica {
    bool defender = false;  // spawned by a Defend move (soaks); else an attacker (piles on)
    int health = 0;
    int maxHealth = 0;
    // An attacker's damage per parent swing, banked whole at spawn; 0 on a defender. The
    // parent's attack lean and the defenders standing at that moment are already in this
    // number (wormAttackerDamage), so nothing afterwards moves it.
    int attack = 0;
};

// Put the copy `mv` makes into the next free slot, which the caller has checked for: a
// Defend move makes a body that soaks, an Attack one that piles on.
void spawnReplica(Combatant& parent, const MoveDef& mv);

// How many of `c`'s live replicas play the given role.
enum class ReplicaRole : uint8_t { Attacker, Defender };
int wormReplicaCount(const Combatant& c, ReplicaRole role);

// What one ATTACKER is worth at the moment it spawns: its share of the move that made it,
// times the parent's attack lean, times the defenders already standing (floored at
// kWormReplicaMultFloor). The cross-multiplier is read only here, so spawn order matters:
// defenders first makes later attackers stronger, and attackers first keep their base
// value.
int wormAttackerDamage(const Combatant& parent, int movePower, int pct);

// The damage `c`'s ATTACKER replicas add to one of its parent's swings: the sum of what
// each banked when it spawned.
int wormReplicaDamage(const Combatant& c);

// A DEFENDER's Health at spawn: `pct` of the parent's maxHealth times the live ATTACKER
// count (same floor). Banked, because a defender's Health is chipped down and cannot be
// recomputed after a hit.
int wormDefenderHealth(const Combatant& parent, int pct);

// The per-target draw weights an incoming attack picks its victim from: index 0 is the
// PARENT and index 1+i is replica i, so the vector is always 1 + c.wormReplicaCount long.
// Weights come from content_passives.h.
std::vector<int> wormTargetWeights(const Combatant& c);

// Resolve `roll` (the caller's own rng draw) against wormTargetWeights: -1 for the parent,
// else the index into c.wormReplicas that eats the hit. Pure, so the same roll names the
// same victim on both devices of a duel.
int wormTargetPick(const Combatant& c, uint32_t roll);

} // namespace mal
