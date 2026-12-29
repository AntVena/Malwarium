#pragma once

// Private, engine-internal helpers shared by more than one Game unit
// (src/core/app/game/*.cpp). NOT part of the public contract: keep this out of
// game.h. Anything used by only a single unit belongs in that unit's own
// anonymous namespace, not here.

#include "core/app/game.h"
#include "core/content/level_stat.h"  // levelStatWord
#include "core/is_index.h"
#include "core/model/combat.h"        // Combatant::BackupUse / Combat::Outcome

namespace mal {

// A C tap, as handed to a screen's own onButton when a list's C settles as a cancel.
constexpr ButtonEvent kTapC{Button::C, true, false};

// The list and hold targets for a screen type that owns its list or its hold. Here, beside
// each other, because the per-screen table (game_screens.cpp) names them for its rows
// and the menu tree's per-slot answers (game_listnav.cpp, game_holds.cpp) name them too.
template <auto Screen>
Game::ListTarget Game::screenList() {
    return {[](Game& g, int dir) { (g.*Screen).stepList(g, dir); },
            [](Game& g) { (g.*Screen).onButton(g, kTapC); }};
}

template <auto Screen>
Game::HoldTarget Game::screenHold() {
    return {[](Game& g, uint32_t held) { return (g.*Screen).holdB(g, held); },
            [](Game& g) { (g.*Screen).releaseB(g); }};
}

// Which of the three Backup Drive achievements a finished fight earned, or nullptr: the drive
// unused, or a Fled fight that settled nothing. Declared here for the gates;
// Game::settleBackupDrive is its one caller.
const char* backupDriveAchievement(Combatant::BackupUse used, Combat::Outcome outcome);

// The Sealed Cache a new network drops. `roll` is 0..99.
const char* rollNetworkDiscoveryCacheId(int roll);
// The Sealed Cache a new handshake capture drops, and the one a flag held for its whole
// window adds. `roll` is 0..99. Defined in game_net.cpp; game_link.cpp also rolls it.
const char* rollHandshakeCaptureCacheId(int roll);

// Combat-stat labels ---------------------------------------------
// Indexed by LevelStat, as Pet::statPoints and Pet::lastLevelUpStat are.
inline const char* levelStatName(int i) {
    return isIndex(i, kLevelStatCount) ? levelStatWord(i) : "?";
}

}  // namespace mal
