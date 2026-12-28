#include "core/app/game/screen_host.h"

#include "core/app/operator.h"

namespace mal {

const RigAccount& ScreenHost::rig() const { return operatorRecord().rig; }

}  // namespace mal
