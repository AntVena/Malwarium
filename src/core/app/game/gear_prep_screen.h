// gear_prep_screen.h: the prep screen (Nav::GearPrep) in front of an endless run, DIVE PREP
// and CRAWL PREP by the zone's own words (EndlessZoneDef::gear).
//
// Four fixed rows, so a fuller bag adds nothing to press past: go now, the START and DEVICE
// slots of the zone's standing loadout, and its auto-restart. B on a slot steps its pick
// (nothing, the best held, then each held item); B on the auto-restart flips it; B on the
// first row arms the loadout and starts the run; C backs out with nothing spent. The
// loadout is the Operator's (Operator::gear) and stands for every later run. The screen
// holds only its cursor, its zone and where it opened from.
#pragma once

#include "core/app/game/screen_host.h"
#include "core/app/nav.h"
#include "core/app/operator.h"   // GearLoadout, GearSlot
#include "core/device/platform.h"

namespace mal {

class Framebuffer;
struct ItemDef;

// What the prep screen needs from the game. Game implements it; a test can too.
class GearPrepHost : public virtual ScreenHost {
public:
    // The item `s` would arm if a run of `zone` started now: its pick resolved against the
    // bag.
    virtual const ItemDef* gearPickItem(int zone, GearSlot s) const = 0;
    virtual void cycleGearPick(int zone, GearSlot s) = 0;
    virtual void toggleAutoRestart(int zone) = 0;
    virtual void goWithLoadout(int zone) = 0;
    virtual void leaveGearPrep(Nav backTo) = 0;

protected:
    ~GearPrepHost() = default;
};

// The rows, in screen order.
enum class GearPrepRow : uint8_t { Go, Start, Device, AutoRestart };
inline constexpr int kGearPrepRows = 4;

class GearPrepScreen {
public:
    // Every opening lands on the first row, so the common case is one press.
    void open(int zone, Nav backTo) { zone_ = zone; row_ = 0; backTo_ = backTo; }
    void stepList(const GearPrepHost& host, int dir);
    void onButton(GearPrepHost& host, const ButtonEvent& ev);
    void draw(Framebuffer& fb, const GearPrepHost& host) const;

private:
    int zone_ = 0;
    int row_ = 0;
    Nav backTo_ = Nav::Idle;
};

}  // namespace mal
