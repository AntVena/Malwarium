// pet_growth.cpp: how a pet grows up. The branch its care has earned, what it becomes
// next and when, and the move slots each stage opens (core/model/pet.h).
#include "core/content/registry.h"
#include "core/model/pet.h"

namespace mal {

CareBranch Pet::pathBranch() const {
    // A Dying pet has no branch: 5/5 is Critical System Failure, which no USB overrides.
    const CareBranch earned = model.careBranch();
    if (earned == CareBranch::Dying) return earned;
    switch (usb.device) {
        case UsbDevice::Signed: return CareBranch::Good;
        case UsbDevice::Bad:    return CareBranch::Bad;
        default: break;
    }
    return earned;
}

const CreatureDef* Pet::successor(const ContentRegistry& reg) const {
    if (!creature) return nullptr;
    const bool bad = pathBranch() == CareBranch::Bad;
    if (creature->evolvesToGoodId && creature->evolvesToBadId)
        return reg.creature(bad ? creature->evolvesToBadId : creature->evolvesToGoodId);
    return creature->evolvesToId ? reg.creature(creature->evolvesToId) : nullptr;
}

const CreatureDef* Pet::trojanDivert(const ContentRegistry& reg) const {
    if (!creature) return nullptr;
    // The divert takes the pet's line away, and not the care the player spent the stage on.
    const bool bad = creature->evolvesToTrojanBadId && pathBranch() == CareBranch::Bad;
    return reg.creature(bad ? creature->evolvesToTrojanBadId : creature->evolvesToTrojanId);
}

uint32_t Pet::stageDwellMs() const {
    // The soak multiplies the WAIT, against the XP it also multiplies (xpWorth). A Script waits
    // double, because its boundary is the branch the whole raise was aimed at.
    // The longest, 32h by a x8 soak doubled, is 512h in ms: under half of what a u32 holds.
    const bool script = creature && creature->stage == Stage::Script;
    const uint32_t base = script ? kEvolveScriptToDaemonMs : kEvolveProcessToScriptMs;
    if (usb.soakFactor <= 1) return base;
    return base * static_cast<uint32_t>(script ? 2 * usb.soakFactor : usb.soakFactor);
}

bool Pet::hasNextStage(const ContentRegistry& reg) const {
    if (inEggPhase()) return true;
    return !usb.holds(UsbDevice::Halt) && successor(reg);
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
        if (held && (held->kind != slotTakes(i) || !moveUnlockedAtStage(*held, creature->stage)))
            moves.unequip(i);
    }
    for (int i = open; i < kMaxMoveSlots; ++i) {
        moves.unequip(i);
        slotKinds[i] = SlotKind::Unset;
    }
    // Only once every misfit is out, so a move pulled from one slot can go to one it fits.
    for (int i = 0; i < open; ++i)
        if (!moves.equipped(i))
            if (const MoveDef* m = moveForSlot(*this, reg, i)) moves.equip(i, m->id);
}

}  // namespace mal
