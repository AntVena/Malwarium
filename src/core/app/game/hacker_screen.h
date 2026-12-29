// hacker_screen.h: the Hacker face's home (Nav::Idle and Nav::Cursor on that face) and its
// read-only PROFILE. Holds nothing: both show the Operator (HackerHost). The carousel's cursor is
// the game's.
#pragma once

#include "core/app/game/device_status.h"
#include "core/app/game/screen_host.h"
#include "core/device/platform.h"
#include "core/net/network_sightings.h"

namespace mal {

class Framebuffer;
struct CrewDef;
struct PowerStatus;

// What the Hacker face needs from the game. Game implements it; a test can too.
class HackerHost : public virtual ScreenHost {
public:
    virtual const CrewDef* activeCrew() const = 0;          // null with no crew
    virtual const char* equippedTitleName() const = 0;
    virtual const NetworkSightings& networkSightings() const = 0;   // the QUEUED readout
    virtual int bandwidth() const = 0;
    virtual bool hackerSlotAccessible(int slot) const = 0;  // the same answer B is given

protected:
    ~HackerHost() = default;
};

class HackerScreen {
public:
    // The home: the operator's identity and standing over the carousel, `cursor` the
    // focused slot or -1 at rest.
    void drawHome(Framebuffer& fb, const HackerHost& host, int cursor) const;
    void onProfile(HackerHost& host, const ButtonEvent& ev);
    void drawProfile(Framebuffer& fb, const HackerHost& host) const;
};

}  // namespace mal
