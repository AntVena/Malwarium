#include "core/model/move_loadout.h"

#include <cstring>

#include "core/content/registry.h"
#include "tunables.h"

namespace mal {

static_assert(kMoveSlotsByStage[stageIndex(Stage::Daemon)] == kMaxMoveSlots,
              "a Daemon has every slot there is");

bool MoveLoadout::owns(const char* id) const {
    for (const char* m : owned_)
        if (std::strcmp(m, id) == 0) return true;
    return false;
}

bool MoveLoadout::isInnate(const char* id) const {
    return std::strcmp(id, defaultId_) == 0;
}

void MoveLoadout::grant(const char* id) {
    if (id && !owns(id)) owned_.push_back(id);
}

void MoveLoadout::equip(int slot, const char* id) {
    if (!slots_.has(slot) || !id || !owns(id) || isInnate(id)) return;
    slots_.put(slotOf(id), nullptr);
    slots_.put(slot, id);
}

int MoveLoadout::slotsForStage(Stage stage) { return kMoveSlotsByStage[stageIndex(stage)]; }

Stage MoveLoadout::stageUnlockingSlot(int slot) {
    for (int s = 0; s < 4; ++s)
        if (kMoveSlotsByStage[s] > slot) return static_cast<Stage>(s);
    return Stage::Daemon;
}

MoveLoadout MoveLoadout::startingForLine(const ContentRegistry& registry, const char* line) {
    MoveLoadout l;
    l.grant(l.defaultId_);
    const char* firstAttack = nullptr;
    for (const MoveDef* m : registry.allMoves()) {
        if (!line || !m->line || std::strcmp(m->line, line) != 0) continue;
        l.owned_.push_back(m->id);
        if (!firstAttack && m->kind == MoveDef::Kind::Attack) firstAttack = m->id;
    }
    l.equip(0, firstAttack);
    return l;
}

} // namespace mal
