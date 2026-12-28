// gear_prep_screen.h: the screen in front of an endless run (Nav::GearPrep), worded by its zone
// (EndlessZoneDef::gear). Four fixed rows, so a fuller bag adds nothing to press past. The loadout
// is Operator::gear and stands for every later run; the screen holds only its cursor and where it
// came from.
#pragma once

#include "core/app/game/screen_host.h"
#include "core/app/nav.h"
#include "core/app/operator.h"   // GearLoadout, GearSlot
#include "core/device/platform.h"

namespace mal {

class Framebuffer;
struct ItemDef;

class GearPrepHost : public virtual ScreenHost {
public:
    // What `s` would arm if a run of `zone` started now.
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
    // On the first row, so the common case is one press.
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
