// home_net_picker.h: choosing the HOME NETWORK from what the radio can hear right now. Two
// screens put it up: CREW, whose membership hangs off that network, and CFG's LINK MODE,
// whose RESPONSIVE guards it. Being open is what arms the scan (Game::radioScanWanted).
//
// It holds only its cursor. This header names no core/ui type, so a screen can hold one by
// value.
#pragma once

#include <cstdint>

#include "core/app/game/screen_host.h"
#include "core/device/platform.h"
#include "core/net/airwaves.h"   // CrewNetRow

namespace mal {

class Framebuffer;

class HomeNetHost : public virtual ScreenHost {
public:
    // The in-range offers, most-sighted first, capped at `max`. Returns the count.
    virtual int crewNetworkRows(CrewNetRow* rows, int max) const = 0;
    // Who holds the radio when the scan cannot run (RadioArbiter's priority).
    virtual bool captureHoldsRadio() const = 0;
    virtual void setHomeNetwork(uint64_t key, const char* name) = 0;

protected:
    ~HomeNetHost() = default;
};

class HomeNetPicker {
public:
    void open() { row_ = 0; }
    void step(const HomeNetHost& host, int dir);
    // B: true once a network was chosen.
    bool choose(HomeNetHost& host);
    void draw(Framebuffer& fb, const HomeNetHost& host) const;

private:
    int row_ = 0;
};

}  // namespace mal
