// game_titles.cpp: the zone-completion Titles the operator earns and equips in CFG.

#include "core/app/game.h"
#include "core/is_index.h"

#include "core/ui/expl_rows.h"

namespace mal {

void Game::unlockTitle(int sector) {
    // Grant the sector's Title (player-level). Idempotent: re-clearing a sector
    // (or a migrated save that already had it) never double-logs. Auto-equip the
    // first Title earned so the reward is visible without a trip to CFG.
    if (!isIndex(sector, kAreaCount)) return;
    if (player_.op.world.titlesUnlocked & (1u << sector)) return;      // already earned
    player_.op.world.titlesUnlocked |= (1u << sector);
    // first Title auto-equips
    if (player_.op.world.equippedTitle < 0) player_.op.world.equippedTitle = sector;
    log_.push(LogEventType::CombatWon, "TITLE UNLOCKED");
    markSaveDirty();
}

const char* Game::equippedTitleName() const {
    return player_.op.world.titleUnlocked(player_.op.world.equippedTitle)
        ? sectorTitle(player_.op.world.equippedTitle) : "NONE";
}

int Game::nextSelectableTitle(int cur) const {
    // Selectable ring: NONE (-1), then each unlocked sector in ascending order.
    // Walk forward from `cur`, wrapping through -1, to the next selectable value.
    for (int step = 0; step < kAreaCount + 1; ++step) {
        cur = (cur + 1 > kAreaCount - 1) ? -1 : cur + 1;   // ... , n-1, -1, 0, ...
        if (cur < 0 || player_.op.world.titleUnlocked(cur)) return cur;
    }
    return -1;   // nothing unlocked → only NONE is selectable
}

}  // namespace mal
