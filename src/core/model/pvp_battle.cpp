#include "core/model/pvp_battle.h"

#include <algorithm>
#include <memory>

#include "core/content/registry.h"
#include "core/model/lcg.h"
#include "core/model/loadout.h"
#include "core/model/move_loadout.h"
#include "core/model/combat_factory.h"

namespace mal {

bool canBuildPvpCombatant(const ContentRegistry& reg, const PvpFighter& f) {
    return f.creatureId[0] != '\0' && reg.creature(f.creatureId) != nullptr;
}

void buildPvpLoadouts(const ContentRegistry& reg, const PvpFighter& f,
                      MoveLoadout& moves, ModSlots& mods) {
    // Equipping stores the id POINTER, so it must be the registry's stable copy: the
    // spec's own char arrays live on a transient wire struct.
    for (int i = 0; i < kMaxMoveSlots; ++i) {
        if (!f.moveIds[i][0]) continue;
        // An id this build doesn't know leaves the slot empty, which makePlayerCombatant
        // fills with the innate default: the same shape as an unequipped slot, so an
        // unknown move costs a slot's worth of kit instead of desyncing the fight.
        if (const MoveDef* m = reg.move(f.moveIds[i])) {
            moves.grant(m->id);
            moves.equip(i, m->id);
        }
    }
    // setEquipped, not equip: whoever owns this spec already paid for these mods. This
    // is a restore, and consuming from an empty spare pool would install nothing.
    for (int i = 0; i < kModSlots; ++i) {
        if (!f.modIds[i][0]) continue;
        if (const ModDef* m = reg.mod(f.modIds[i])) mods.setEquipped(i, m->id);
    }
}

Combatant makePvpCombatant(const ContentRegistry& reg, const PvpFighter& f) {
    const CreatureDef* pet = f.creatureId[0] ? reg.creature(f.creatureId) : nullptr;
    if (!pet) return Combatant{};   // caller gates on canBuildPvpCombatant

    // Rehydrate the two loadouts, then hand them to the SAME makePlayerCombatant every
    // PVE fight uses, without re-deriving stats here: a duel's two devices must apply the branch multipliers, the
    // stage scaling, the move fallbacks and every mod effect identically, and the only
    // way to guarantee that is for there to be one implementation.
    MoveLoadout moves;
    ModSlots mods;
    buildPvpLoadouts(reg, f, moves, mods);

    Combatant c = makePlayerCombatant(reg, *pet, moves, mods);
    const int statPoints[4] = {f.statPoints[0], f.statPoints[1], f.statPoints[2],
                               f.statPoints[3]};
    applyLevelStatPoints(c, statPoints);
    // For the combat screen's "Lv" readout: a duel pays no XP, so nothing here scales off it.
    c.level = f.level;
    c.hasLevel = true;
    return c;
}

void levelPvpFighters(PvpFighter& a, PvpFighter& b, uint32_t seed) {
    PvpFighter& low = a.level < b.level ? a : b;
    const uint16_t top = std::max(a.level, b.level);
    for (; low.level < top; ++low.level) {
        lcgAdvance(seed);
        uint8_t& points = low.statPoints[(seed >> 16) % kLevelStatCount];
        if (points < 255) ++points;
    }
}

void beginPvpBattle(Combat& combat, const ContentRegistry& reg, const PvpFighter& host,
                    const PvpFighter& guest, uint32_t seed) {
    PvpFighter h = host, g = guest;
    levelPvpFighters(h, g, seed);
    combat.begin(makePvpCombatant(reg, h), makePvpCombatant(reg, g),
                 {Combat::Stakes::Safe, seed, Combat::Opener::BySpeed,
                 /*carryPlayerHealth=*/-1, /*exploitUses=*/0});
}

Combat::Outcome pvpOutcome(const ContentRegistry& reg, const PvpFighter& host,
                           const PvpFighter& guest, uint32_t seed) {
    // On the heap: a Combat is too big for the device's loop stack.
    const auto fight = std::make_unique<Combat>();
    beginPvpBattle(*fight, reg, host, guest, seed);
    while (fight->outcome() == Combat::Outcome::Ongoing) fight->step();   // kCombatTurnCap ends it
    return fight->outcome();
}

}  // namespace mal
