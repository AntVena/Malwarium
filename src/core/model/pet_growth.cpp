// pet_growth.cpp: how a pet grows up. The branch its care has earned, what it becomes
// next and when, and the move slots each stage opens (core/model/pet.h).
#include "core/content/registry.h"
#include "core/model/pet.h"

namespace mal {

CareBranch Pet::pathBranch() const {
    // A Dying pet has no branch: 5/5 is Critical System Failure, which no USB overrides.
    const CareBranch earned = model.careBranch();
    if (earned == CareBranch::Dying) return earned;
    switch (usb.branch) {
        case BranchOverride::Good: return CareBranch::Good;
        case BranchOverride::Bad:  return CareBranch::Bad;
        case BranchOverride::None: break;
    }
    return earned;
}

const CreatureDef* Pet::successor(const ContentRegistry& reg) const {
    if (!creature) return nullptr;
    const bool bad = pathBranch() == CareBranch::Bad;
    // A care branch when the row defines both successors, otherwise the linear hop (null at
    // a terminus).
    if (creature->evolvesToGoodId && creature->evolvesToBadId)
        return reg.creature(bad ? creature->evolvesToBadId : creature->evolvesToGoodId);
    return creature->evolvesToId ? reg.creature(creature->evolvesToId) : nullptr;
}

const CreatureDef* Pet::trojanDivert(const ContentRegistry& reg) const {
    if (!creature) return nullptr;
    // A divert that lands on a Daemon is a branch, read off the same care the normal hop
    // reads. It takes the pet's line away, not what the player spent the stage deciding.
    const bool bad = creature->evolvesToTrojanBadId && pathBranch() == CareBranch::Bad;
    return reg.creature(bad ? creature->evolvesToTrojanBadId : creature->evolvesToTrojanId);
}

uint32_t Pet::stageDwellMs() const {
    // The soak multiplies the WAIT; xpWorth multiplies the other half of the trade. On a
    // Script the wait costs double what the XP pays: a Script's boundary is the branch the
    // whole raise was aimed at, so stretching it is the more expensive thing to do. A soak
    // is spent at the boundary it stretched, so the stage cannot change while it is in.
    //
    // Nothing overflows: the longest stage is 32h, the deepest soak x8 (the Hypervisor-USB,
    // items/rare_kit.h), doubled on a Script = x16, so 512h in ms. Under half of what a
    // u32 holds.
    const bool script = creature && creature->stage == Stage::Script;
    const uint32_t base = script ? kEvolveScriptToDaemonMs : kEvolveProcessToScriptMs;
    if (usb.soakFactor <= 1) return base;
    return base * static_cast<uint32_t>(script ? 2 * usb.soakFactor : usb.soakFactor);
}

bool Pet::hasNextStage(const ContentRegistry& reg) const {
    if (inEggPhase()) return true;
    return !usb.hold && successor(reg);
}

uint32_t Pet::nextStageInMs(const ContentRegistry& reg, uint32_t nowMs) const {
    if (inEggPhase()) return bootHatchRemainMs;
    if (!hasNextStage(reg)) return 0;
    const uint32_t dwell = stageDwellMs();
    const uint32_t elapsed = nowMs - stageEnteredMs;
    return elapsed >= dwell ? 0 : dwell - elapsed;
}

bool Pet::readyToEvolve(const ContentRegistry& reg, uint32_t nowMs) const {
    // The hatch owns an egg's boundary, and a Dying pet's leads to Critical System Failure.
    return !inEggPhase() && pathBranch() != CareBranch::Dying && hasNextStage(reg) &&
           nextStageInMs(reg, nowMs) == 0;
}

void Pet::learnLine(const ContentRegistry& reg) {
    moves = MoveLoadout::startingForLine(reg, creature ? creature->line : nullptr);
    for (SlotKind& k : slotKinds) k = SlotKind::Unset;
    settleSlots(reg);
}

namespace {

// The first owned move, in roster order, that slot `slot` could hold and no slot does.
const MoveDef* moveForSlot(const Pet& pet, const ContentRegistry& reg, int slot) {
    for (const MoveDef* m : reg.allMoves()) {
        if (!pet.moves.owns(m->id) || m->kind != pet.slotTakes(slot)) continue;
        if (pet.moves.isInnate(m->id)) continue;       // not slottable (equip refuses)
        if (!moveUnlockedAtStage(*m, pet.creature->stage)) continue;
        if (!moveAllowedForLine(*m, pet.creature->line)) continue;
        if (pet.moves.slotOf(m->id) >= 0) continue;
        return m;
    }
    return nullptr;
}

}  // namespace

void Pet::settleSlots(const ContentRegistry& reg) {
    if (!creature) return;
    const int open = MoveLoadout::slotsForStage(creature->stage);
    for (int i = 0; i < open; ++i) {
        if (slotKinds[i] == SlotKind::Unset)
            slotKinds[i] = creature->slotKinds[i] == MoveKind::Defend ? SlotKind::Defend
                                                                      : SlotKind::Attack;
        const MoveDef* held = reg.move(moves.equipped(i));
        if (held && held->kind != slotTakes(i)) moves.unequip(i);
    }
    // Filled only once every misfit is out, so a move pulled from one slot can go to the
    // slot it does fit.
    for (int i = 0; i < open; ++i)
        if (!moves.equipped(i))
            if (const MoveDef* m = moveForSlot(*this, reg, i)) moves.equip(i, m->id);
}

}  // namespace mal
