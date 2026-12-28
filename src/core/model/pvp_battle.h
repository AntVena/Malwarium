// pvp_battle.h: two exchanged fighters, made into the same fight on both devices. Combat follows
// from its seed, so devices that build identical Combatants play it out alike and send no turns.
//
// THE HOST IS player_ ON BOTH SCREENS (pvpHostIsLocal). Combat tells its two sides apart, so
// seating each player's own pet first would be two different fights. The guest's screen puts its
// own name on the enemy's row (CombatSides).
#pragma once

#include <cstdint>

#include "core/model/combat.h"
#include "core/net/pvp_link.h"

namespace mal {

class ContentRegistry;
class ModSlots;
class MoveLoadout;
struct Pet;

// `pet` under the operator's `tag`: what a duel sends AND what it builds its own side from. False
// with no pet.
bool petFighter(const Pet& pet, const char* tag, PvpFighter* out);

// The one path for both sides, so whatever the spec cannot carry applies to neither. A species this
// build does not know gives an empty fighter, so ask canBuildPvpCombatant first.
Combatant makePvpCombatant(const ContentRegistry& reg, const PvpFighter& f);

// Only the two loadouts, for the arena's opponent sheet. An id this build does not know leaves its
// slot empty.
void buildPvpLoadouts(const ContentRegistry& reg, const PvpFighter& f,
                      MoveLoadout& moves, ModSlots& mods);

// False means the two devices hold different content, and the duel is refused. The handshake's
// rules version catches most of those first.
bool canBuildPvpCombatant(const ContentRegistry& reg, const PvpFighter& f);

// Raise the lower one to the other's level, a random stat point for each, as a level gives. The
// seed picks them, so both devices agree.
void levelPvpFighters(PvpFighter& a, PvpFighter& b, uint32_t seed);

// Level the two, seat them and start. Nothing is at stake, and there are no Exploits: the picker
// waits for a person, and the other device's copy would not.
//
// An egg loses without a blow, and two of them draw. It has to be possible to duel one, or setting
// a pet aside for an egg would keep a flag out of reach.
void beginPvpBattle(Combat& combat, const ContentRegistry& reg, const PvpFighter& host,
                    const PvpFighter& guest, uint32_t seed);

// The HOST's outcome, without playing it. A flag duel settles on it before the first blow
// (link_play.h).
Combat::Outcome pvpOutcome(const ContentRegistry& reg, const PvpFighter& host,
                           const PvpFighter& guest, uint32_t seed);

}  // namespace mal
