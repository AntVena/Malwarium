// combat_enemy.h: the spec an enemy is built from. A wild, a boss, a guardian and a Sim dummy are
// all one of these until makeEnemyCombatant (combat_factory.h) stands them up in a fight.
#pragma once

#include <vector>

namespace mal {

struct CombatEnemy {
    const char* name;
    const char* spriteName;             // SPR_PET_* reused for the enemy frame
    int diffPips;
    int maxHealth;
    int speed;
    std::vector<const char*> moveIds;   // resolved against the registry
    bool isWild = false;                // EXPL wild malbeast → the challenge buff
                                        // (kWildEnemy*Pct) applies; bosses/Sim don't
    // The move that is THIS creature's at any depth. Beside moveIds, which the depth ladder
    // REPLACES (applyWildSubAreaRamp). A win teaches it (movesTaughtBy), so it is the reason to
    // hunt one creature over another.
    const char* signatureMoveId = nullptr;
    // The other two of the four stats a pet levels, for a row whose body leans into them
    // (kWildRoster).
    int powerMultPct = 100;             // attack lean, same units as Combatant's
    int defense = 0;                    // DEF rating, same units as Combatant's
    int level = 0;                      // a ladder enemy's band centre until
                                        // applyLevelBand moves it; drives wildWinXp
    bool hasLevel = false;              // false = unranked: the combat screen shows "???"
    // Drawn as a flock with no sheet (FX_SWARM, core/render/swarm.h), so `spriteName` is null. An
    // area GUARDIAN: a pet's frame made the thing watching the network look like somebody's dog.
    bool isSwarm = false;
    // Where its lock resistance starts and never falls below (Combatant::lockResistFloor). Bosses.
    int lockResist = 0;
};

// A NEW FIELD GOES AT THE END. The malbeast rows are POSITIONAL (kWildRoster), so one in the middle
// re-points every value after it, and `const char*` to `bool` converts without a warning.

} // namespace mal
