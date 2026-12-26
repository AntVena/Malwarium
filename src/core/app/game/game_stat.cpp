// game_stat.cpp (STAT): what the reader's pages read off the game (StatReader,
// game/stat_reader.h).
#include "core/app/game.h"

#include "core/ui/stat_pages.h"

namespace mal {

StatSources Game::statSources() const {
    StatSources s{player_.pet, registry_, log_};
    s.xpToNext = player_.pet.xpToNextLevel();
    s.hasNextEvo = player_.pet.hasNextStage(registry_);
    s.evoRemainMs = player_.pet.nextStageInMs(registry_, nowMs_);
    // The deadlines are on the device's uptime clock, which the pet does not keep.
    s.buffs.backupRemainMs = player_.pet.armed.backupShield.leftMs(lifetimeUptimeMs());
    s.buffs.patchRemainMs = player_.pet.armed.patchBuff.leftMs(lifetimeUptimeMs());
    for (int z = 0; z < kEndlessZoneCount; ++z) s.buffs.arming[z] = depthArming(z);
    return s;
}

}  // namespace mal
