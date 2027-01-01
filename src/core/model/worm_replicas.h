// worm_replicas.h: the Worm line's copies: what one is worth when it spawns, and which body
// a hit lands on. Total functions of a Combatant's own replica array, so the balance they
// encode is assertable without resolving a fight.
#pragma once

#include <cstdint>
#include <vector>

#include "core/content/content_passives.h"
#include "core/content/defs.h"

namespace mal {

struct Combatant;

// One live copy a Worm has made (Combatant::wormReplicas). A piece of its parent and not a
// Combatant: it never takes a turn, and a third actor would be a third thing for a duel's two RNG
// streams to disagree about. It SOAKS an attack aimed at it (wormTargetWeights) and, if an
// attacker, PILES onto its parent's swings (wormReplicaDamage).
struct WormReplica {
    bool defender = false;  // spawned by a Defend move (soaks); else an attacker (piles on)
    int health = 0;
    int maxHealth = 0;
    // An attacker's damage per parent swing, banked whole at spawn; 0 on a defender.
    int attack = 0;
    int clog = kWormClogPct;   // what an attacker slows the rival by
};

// Put the copy `mv` makes into the next free slot, which the caller has checked for: a
// Defend move makes a body that soaks, an Attack one that piles on. The swarm grows by the same row.
void spawnReplica(Combatant& parent, const MoveDef& mv);

// Every attacker comes home as a defender of `mv`'s, keeping the wounds it has.
void callReplicasHome(Combatant& parent, const MoveDef& mv);

// What `c`'s attackers take off the speed of the rival they are on, in %.
int wormClog(const Combatant& c);

// How many of `c`'s live replicas play the given role.
enum class ReplicaRole : uint8_t { Attacker, Defender };
int wormReplicaCount(const Combatant& c, ReplicaRole role);

// Whether `c` can leave another copy: a worm has all its slots, and a pet passing for one has the
// pips it counts everything on (wearLine).
bool wormHasRoom(const Combatant& c);

// What one ATTACKER adds to a swing: its share of the move that made it, by its parent's Power as it
// spawns.
int wormAttackerDamage(const Combatant& parent, int movePower, int pct);

// The damage `c`'s ATTACKER replicas add to one of its parent's swings: the sum of what
// each banked when it spawned.
int wormReplicaDamage(const Combatant& c);

// A copy's Health at spawn, `pct` of the parent's max. Banked, because it is chipped down and cannot
// be recomputed after a hit.
int wormReplicaHealth(const Combatant& parent, int pct);

// The per-target draw weights an incoming attack picks its victim from: index 0 is the
// PARENT and index 1+i is replica i, so the vector is always 1 + c.wormReplicaCount long.
// Weights come from content_passives.h.
std::vector<int> wormTargetWeights(const Combatant& c);

// Resolve `roll` (the caller's own rng draw) against wormTargetWeights: -1 for the parent,
// else the index into c.wormReplicas that eats the hit. Pure, so the same roll names the
// same victim on both devices of a duel.
int wormTargetPick(const Combatant& c, uint32_t roll);

} // namespace mal
