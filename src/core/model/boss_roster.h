// boss_roster.h: the authored fights, each built from its area's own row. A sub-area's boss, the
// gauntlet that ends an area, and the guardian that watches its walk.
#pragma once

#include <vector>

#include "core/model/combat_enemy.h"

namespace mal {

// Rounds fought back to back with Health carried; a single boss is one round. `stageRank` prices
// the Bits payout (Process 2, Script 3, Daemon 4), and `name` banners it.
struct BossGauntlet {
    const char* name;
    int stageRank;
    std::vector<CombatEnemy> rounds;
};

// Unlocked by a 10-win streak and fought by hand. `sub` climbs its Health and speed, 4 being the
// signature apex. Usually one round, unless its row authors escorts (SubBossDef::rounds).
BossGauntlet subAreaBoss(int area, int sub);

// The five sub-area bosses, once all are beaten; it clears the area and grants the Title. Exactly
// kSubAreasPerArea rounds, without the escorts. The area's own move rides only on the last.
BossGauntlet areaBoss(int area);

// Met on the WALK, by a Wi-Fi event that finds nothing (game_shiboleet.cpp), so it sets no clear
// flag. On the pet's own rung plus the kGuardian* margin (tunables.h), since losing to it ends the
// run. It does not carry the area's apexThreatMoveId: only the signature boss teaches that.
CombatEnemy guardianEnemy(int area, int sub);

} // namespace mal
