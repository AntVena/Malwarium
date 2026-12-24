#include "core/app/game.h"

#include <cstring>

#include "core/content/content_crews.h"

// game_crew.cpp: crew membership and the HOME NETWORK it hangs off (content_crews.h),
// and the in-range rows the CREW screen's picker offers. The screen itself is
// CrewScreen (game/crew_screen.h).
//
// Membership's payoff in play is the crew's signature Exploit: crewExploitOption()
// hands it to Combat as the A+C picker's last row (Game::openExploitPicker -> openOverride).

namespace mal {


// --- Membership + home network --------------------------------------------

void Game::setHomeNetwork(uint64_t key, const char* name) {
    player_.op.homeNetworkKey = key;
    std::strncpy(player_.op.homeNetworkName, name ? name : "",
                 sizeof(player_.op.homeNetworkName) - 1);
    player_.op.homeNetworkName[sizeof(player_.op.homeNetworkName) - 1] = '\0';
    if (key == 0) {
        player_.op.homeNetworkName[0] = '\0';
        player_.op.crewIndex = -1;   // membership can't outlive the network it defends
    }
    markSaveDirty();
    dirty_ = true;
}

bool Game::joinCrew(int index) {
    if (!crew(index)) return false;
    if (!player_.op.hasHomeNetwork()) return false;   // a crew member is always somebody's defender
    if (player_.op.crewIndex == index) return true;
    player_.op.crewIndex = index;
    // Taking a side at all, once. Fired on the first join. A player belongs to at most
    // one crew and can switch freely, so there is nothing to count.
    unlockAchievement(ach::kCrewEnlisted);
    log_.push(LogEventType::ItemGained, kCrews[index].displayName);
    markSaveDirty();
    dirty_ = true;
    return true;
}

void Game::leaveCrew() {
    if (player_.op.crewIndex < 0) return;
    player_.op.crewIndex = -1;
    markSaveDirty();
    dirty_ = true;
}

CrewExploit Game::crewExploitOption() const {
    const CrewDef* c = activeCrew();
    if (!c || c->exploit.kind == CrewExploitKind::None) return {};
    return {c->exploit.name, c->exploit.kind, c->exploit.magnitude};
}

}  // namespace mal
