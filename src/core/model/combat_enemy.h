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
    // The one move that is THIS creature's, whatever depth it was met at. Beside moveIds
    // rather than in it because the depth ladder REPLACES that list (applyWildSubAreaRamp),
    // so a kit written into the row would survive only the shallowest sub-area. A win
    // teaches out of the beaten enemy's whole kit (rollEnemyMoveDrop), so
    // a signature is the legible reason to hunt one creature over another; being generic
    // (MoveDef::line null) it drops to whatever the player hatched.
    const char* signatureMoveId = nullptr;
    // The other two of the four stats a PET levels. Here, beside the signature, so a
    // roster row can state a body that leans into them (kWildRoster) without spelling out
    // the fields below. The defaults are the neutral values.
    int powerMultPct = 100;             // attack lean, same units as Combatant's
    int defense = 0;                    // DEF rating, same units as Combatant's
    int level = 0;                      // a ladder enemy's band centre until
                                        // applyLevelBand moves it; drives wildWinXp
    bool hasLevel = false;              // false = unranked: the combat screen shows "???"
    // This fighter has NO SHEET and is drawn as a flock instead (FX_SWARM,
    // core/render/swarm.h). An area GUARDIAN is the only thing that sets it: it is not
    // shaped like the creatures the pet has met, and borrowing a pet's frame for it made
    // the thing that has been watching a network for years appear as somebody's dog.
    // `spriteName` is null on such a row, and every draw path already treats a null sheet
    // as an empty standard seat, so this says which of those empties is a creature.
    bool isSwarm = false;
    // The lock resistance this fighter starts on and never sheds below
    // (Combatant::lockResistFloor). Bosses set it; everything else fights at 0.
    int lockResist = 0;
};

// A NEW FIELD GOES AT THE END OF THAT STRUCT, always. The malbeast rows are authored as
// POSITIONAL aggregate initialisers (kWildRoster, wild_roster.cpp), so a field spliced into
// the middle silently re-points every value after it at the wrong member, and a
// `const char*` landing on a `bool` is a legal conversion, so the compiler has nothing to
// say about it.

} // namespace mal
