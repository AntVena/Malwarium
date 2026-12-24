// pvp_battle.h: turning two exchanged fighter specs into one identical fight.
//
// This is the piece that makes a linked duel work without broadcasting a single turn.
// Combat resolution is deterministic from a seed (combat.h), so two devices that build
// byte-identical Combatants and call begin() with the same seed independently play out
// the same fight, hit for hit, and reach the same winner. Everything here exists to
// make "byte-identical" true.
//
// THE HOST OWNS THE PLAYER SLOT, ON BOTH SCREENS. Combat is not a symmetric structure
// (it has a player_ and an enemy_), so the two devices must agree on which fighter
// goes where, or they would resolve mirror-image fights. The rule is fixed:
// beginPvpBattle always seats the HOST as player_ (pvpHostIsLocal, core/net/pvp_link.h).
// The guest's screen therefore renders its own pet on the "enemy" row, which
// combat_screen.h's CombatSides relabelling exists to caption honestly. Sides are a
// display concern; resolution never flips.
//
// PURE + HOST-TESTABLE: no radio, no Game. Feed it two PvpFighter specs and a seed and
// it hands back a running Combat, which is exactly how the determinism is asserted in
// the native tests.
#pragma once

#include <cstdint>

#include "core/model/combat.h"
#include "core/net/pvp_link.h"

namespace mal {

class ContentRegistry;
class ModSlots;
class MoveLoadout;
struct Pet;

// What `pet` is, as a spec under the operator's `tag`: what a duel sends and builds its own side
// from, so the two devices cannot differ by a local shortcut, and what the arena's scout
// sheet reads the operator's own row off. False with no pet.
bool petFighter(const Pet& pet, const char* tag, PvpFighter* out);

// Rebuild a Combatant from a wire spec: resolve the species, moves and mods against
// the local registry, then fold in the level stat points (applyLevelStatPoints).
//
// Deliberately the SAME path for the local and the remote fighter. A device builds its
// own side from its encoded spec, the same path the other device uses. Anything the
// spec cannot carry therefore cannot silently apply to one side only, which is what
// would otherwise desync the two screens.
//
// An unresolvable species yields a combatant with no moves and zero Health; callers
// check `canBuildPvpCombatant` first rather than fighting a hollow pet.
Combatant makePvpCombatant(const ContentRegistry& reg, const PvpFighter& f);

// Rehydrate just the two LOADOUTS a spec names, resolved against the local registry.
// makePvpCombatant's own first step, split out because a spec is also something a
// screen wants to READ rather than fight: the arena's opponent sheet renders a rolled
// entrant's kit through the same buildLoadoutRows the player reads their own kit
// through (core/ui/stat_screen.h), and a second rehydrator for that would be a second
// answer to "which slot is this move in".
//
// An id this build doesn't know leaves its slot empty: and the fight treats it
// as an unequipped slot.
void buildPvpLoadouts(const ContentRegistry& reg, const PvpFighter& f,
                      MoveLoadout& moves, ModSlots& mods);

// Whether `f` names a species this build knows. False means the two devices are
// carrying different content and the duel is refused because the fights would
// diverge. (The rules-version check in the handshake catches the common case of
// mismatched builds; this catches the rest.)
bool canBuildPvpCombatant(const ContentRegistry& reg, const PvpFighter& f);

// Raise the lower-level fighter to the other's level, each missing level one stat point in
// a random stat: the grant a level-up makes (Game::addCombatXp). How the points fall is the
// luck of the duel; the seed picks it, so both devices deal the same ones. Species, stage,
// moves and mods stay as they are.
void levelPvpFighters(PvpFighter& a, PvpFighter& b, uint32_t seed);

// Level the two fighters, seat them and start the fight. Host is always player_ (see the header
// note). Stakes are Safe (a duel costs nothing, so a loss must not touch
// Fragmentation), and the Exploit allowance is zero, because the A+C picker pauses the
// fight for a human and there is no way to pause the OTHER device's copy of it.
//
// AN EGG LOSES WITHOUT A BLOW (two of them draw). It can hold a flag and be challenged for it,
// since a pet set aside for an egg would otherwise keep that flag out of reach.
void beginPvpBattle(Combat& combat, const ContentRegistry& reg, const PvpFighter& host,
                    const PvpFighter& guest, uint32_t seed);

// How that fight ends, without playing it: the HOST's outcome. The fight is decided the
// moment the seed is agreed, which is what lets a flag duel settle before the first blow
// (link_play.h).
Combat::Outcome pvpOutcome(const ContentRegistry& reg, const PvpFighter& host,
                           const PvpFighter& guest, uint32_t seed);

}  // namespace mal
