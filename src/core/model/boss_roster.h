// boss_roster.h: the authored fights. A sub-area's boss, the area gauntlet that ends a
// zone, and the guardian that watches its walk, each built from the area's own row.
#pragma once

#include <vector>

#include "core/model/combat_enemy.h"

namespace mal {

// A boss run. `rounds` is the ordered gauntlet: a single boss is a gauntlet of length 1;
// a multi-boss run fights them back-to-back with Health carried across. `stageRank` is the
// opponent's stage-rank R used by the Bits payout (Process 2, Script 3, Daemon 4); `name`
// banners the confrontation.
struct BossGauntlet {
    const char* name;
    int stageRank;
    std::vector<CombatEnemy> rounds;
};

// A SUB-AREA boss: a strong malbeast, unlocked by a 10-win streak and fought manually.
// `area` picks the roster + tier; `sub` scales the Health/speed climb (sub 4 = the
// signature apex). Usually one round, but a row may author escorts (SubBossDef::rounds)
// which run back-to-back on the area boss's carried-Health plumbing, so a caller never has
// to know which shape it got.
BossGauntlet subAreaBoss(int area, int sub);

// The AREA boss: a gauntlet of the area's five sub-area bosses fought back-to-back with
// carried Health. Unlocked once all five sub-areas are cleared; beating it clears the area
// and grants the Title. Always exactly kSubAreasPerArea rounds: each sub-area's boss
// itself, without the escorts from its own fight, so a row that gains an escort leaves the
// finale's length alone. The area's own move rides only on the last round, which makes
// clearing all five its price.
BossGauntlet areaBoss(int area);

// The area's GUARDIAN, as a single enemy. Met on the WALK rather than the ladder. An
// EXPL Wi-Fi event whose sighting queue came up empty is what summons it
// (game_shiboleet.cpp), so it is one enemy and not a gauntlet, and there is no clear
// flag it can set.
//
// Drawn on the same depth spine every boss is, at the rung `sub` the pet is standing on,
// then stepped up by the shared kGuardian* margin (tunables.h): losing to it ends the run, so
// it is a step above the stretch it was met in rather than a wall at the area's deepest. It
// does not carry that area's apexThreatMoveId, so the signature boss stays the only way to
// earn it.
CombatEnemy guardianEnemy(int area, int sub);

} // namespace mal
