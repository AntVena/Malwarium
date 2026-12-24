// game_stat.cpp (STAT): what the reader's pages read off the game (StatReader,
// game/stat_reader.h).
#include "core/app/game.h"

#include "core/ui/stat_pages.h"

namespace mal {

StatSources Game::statSources() const {
    StatSources s{pet_, registry_, log_};
    s.xpToNext = xpToNextLevel();
    s.hasNextEvo = hasNextEvolution();
    s.evoRemainMs = evolveRemainMs();
    // The deadlines are on the device's uptime clock, which the pet does not keep.
    s.buffs.backupRemainMs = pet_.armed.backupShield.leftMs(lifetimeUptimeMs());
    s.buffs.patchRemainMs = pet_.armed.patchBuff.leftMs(lifetimeUptimeMs());
    s.buffs.dive = diveArming();
    return s;
}

}  // namespace mal
