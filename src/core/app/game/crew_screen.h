// crew_screen.h: the Hacker face's CREW slot, as a feature that owns its own state.
//
// Four views over one slot (CrewView): the Hub (who you are, and the two sides), a side's
// Team roster, one crew's Detail page, and the home-network Picker, a modal over the Hub.
// The screen holds which view is up and the cursor inside each. Membership and the home
// network are the Operator record's, which the screen reads by const reference and changes
// only through CrewHost.
//
// This header names no core/ui type, so game.h can hold a CrewScreen by value.
#pragma once

#include <cstdint>

#include "core/content/content_crews.h"   // CrewTeam
#include "core/app/game/home_net_picker.h"
#include "core/device/platform.h"

namespace mal {

class Framebuffer;

// The CREW screen's four views, deepest last. `Picker` is a modal over the Hub, because
// the rest of the screen needs a home network first.
enum class CrewView : uint8_t { Hub, Picker, Team, Detail };

// What CREW needs from the game. Game implements it; a test can too.
class CrewHost : public HomeNetHost {
public:
    virtual bool joinCrew(int index) = 0;     // refused without a home network
    virtual void leaveCrew() = 0;

protected:
    ~CrewHost() = default;
};

// The most lines an Exploit's description wraps to: what the crew's page draws, whole and
// without paging. The content gate holds every row of the crew table to it.
constexpr int kCrewProseLines = 6;

class CrewScreen {
public:
    // Every entry opens at the top of the Hub.
    void enter() { *this = CrewScreen{}; }
    void onButton(CrewHost& host, const ButtonEvent& ev);
    // The Hub, Team and Picker are row lists; Detail pages its prose on A instead.
    void stepList(const CrewHost& host, int dir);
    void draw(Framebuffer& fb, const CrewHost& host) const;

    CrewView view() const { return view_; }

private:
    // A and B on each view; C is onButton's own.
    void onHub(const CrewHost& host, Button button);
    void onTeam(const CrewHost& host, Button button);
    void onDetail(CrewHost& host, Button button);

    void drawHub(Framebuffer& fb, const CrewHost& host) const;
    void drawTeam(Framebuffer& fb, const CrewHost& host) const;
    void drawDetail(Framebuffer& fb, const CrewHost& host) const;

    // Rows on the Hub: HOME NET, then one per side. The sides are the fixed pair, not
    // a count over the roster: an empty side still has to be visitable, or a crew
    // added to it would have nowhere to appear.
    static constexpr int kHubRows = 3;

    CrewView view_ = CrewView::Hub;
    int hubRow_ = 0;                  // 0 = HOME NET, 1 = RED, 2 = BLUE
    CrewTeam team_ = CrewTeam::Red;   // the side Team and Detail are showing
    int teamRow_ = 0;                 // cursor within that side's roster
    int detail_ = -1;                 // the kCrews row Detail is showing
    HomeNetPicker picker_;
};

}  // namespace mal
