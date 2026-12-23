#include "core/model/maint_rules.h"

#include "core/model/pet_model.h"

namespace mal {

int maintMethodCount(MaintKind kind) { return kind == MaintKind::Defrag ? 3 : 2; }

MaintMethod maintMethodAt(MaintKind kind, int row) {
    if (row <= 0) return MaintMethod::Quick;
    return row >= maintMethodCount(kind) - 1 ? MaintMethod::Played : MaintMethod::Tool;
}

bool maintNothingToDo(MaintKind kind, const PetModel& m) {
    if (m.fragmentation() > 0) return false;
    return kind == MaintKind::Defrag || (m.debuffs() == 0 && !m.hasGhost());
}

MaintAnswer maintAnswer(MaintKind kind, MaintMethod method, const PetModel& m,
                        const MaintMeans& means) {
    if (maintNothingToDo(kind, m)) return MaintAnswer::NothingToDo;
    if (means.bits < means.cost) return MaintAnswer::NotEnoughBits;
    if (method == MaintMethod::Tool && means.tools <= 0) return MaintAnswer::NoTool;
    return MaintAnswer::CanRun;
}

}  // namespace mal
