// hardware_pages.h: CFG's SYSTEM INFO, TRAVEL MODE and FORMAT SD. Holds the NO/YES of the two
// confirms. SYSTEM INFO is the device's summary, so HardwareHost also carries a few reads from
// elsewhere.
#pragma once

#include <cstdint>

#include "core/app/game/cfg_page.h"
#include "core/app/game/device_status.h"
#include "core/app/game/screen_host.h"

namespace mal {

class Framebuffer;

class HardwareHost : public virtual ScreenHost {
public:
    virtual SdCardUse sdCardUse() const = 0;
    virtual void requestSdFormat() = 0;
    virtual void clearSdFormatResult() = 0;
    virtual void requestSdRecheck() = 0;
    virtual uint32_t uptimeMs() const = 0;
    virtual void requestTravelSleep() = 0;
    virtual void clearTravelSleep() = 0;
    // SYSTEM INFO's B arms the hold that reveals the Factory Reset; the page shows how
    // far along it is.
    virtual int32_t heldBMs() const = 0;
    // What SYSTEM INFO summarises from the rest of the device.
    virtual const char* equippedTitleName() const = 0;

protected:
    ~HardwareHost() = default;
};

class HardwarePages {
public:
    // Both confirms open on NO, and spend a result left on screen.
    void open(HardwareHost& host, CfgScreen page);

    CfgMove onSysInfo(HardwareHost& host, const ButtonEvent& ev);
    CfgMove onTravel(HardwareHost& host, const ButtonEvent& ev);
    CfgMove onFormatSd(HardwareHost& host, const ButtonEvent& ev);

    void drawSysInfo(Framebuffer& fb, const HardwareHost& host) const;
    void drawTravel(Framebuffer& fb, const HardwareHost& host) const;
    void drawFormatSd(Framebuffer& fb, const HardwareHost& host) const;

private:
    int pick_ = 0;   // the open confirm's NO/YES; never open together, so one field
};

}  // namespace mal
