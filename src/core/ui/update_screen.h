// update_screen.h: the UPDATES faces of the CFG surface: check, confirm, install. Unlike the
// settings screens (core/ui/cfg_screen.h), which read and write state this device already
// holds, these follow a job that runs on the network.
#pragma once

#include "core/device/net_status.h"
#include "core/device/update_status.h"

namespace mal {

class Framebuffer;

// What the UPDATES screen says a check or an install died of, one line each.
const char* updateFailText(UpdateFail f);
const char* installFailText(InstallFail f);

// L3 update check, the ONLY screen that ever puts this device on a network: CHECK NOW is the
// consent, and the job hands the radio back when it ends (Game::netConnectWanted). `net` is how the
// join is going, a job's first step.
struct UpdateCheckView {
    // A stored network and a manifest source. Without them the screen names what is missing.
    bool ready = false;
    bool provisioned = false;        // a network is stored
    bool sourceKnown = false;        // a manifest source is set; lights the flasher row
    const char* firmwareVersion = "";
    // Shown as its host alone.
    const char* manifestUrl = "";
    int row = 0;                     // the focused row
};
void drawUpdateCheck(Framebuffer& fb, const UpdateStatus& status, const NetStatus& net,
                     const UpdateCheckView& v);

// How many rows A cycles through: CHECK NOW, one per artifact offered, then FLASH OVER USB.
int updateCheckRows(const UpdateStatus& status);

// What B on `row` does.
enum class UpdateRowKind : unsigned char { Check, Install, FlashQr };
UpdateRowKind updateCheckRowKind(const UpdateStatus& status, int row);

// Which artifact an INSTALL row selects; None for any other row.
UpdateTarget updateCheckRowTarget(const UpdateStatus& status, int row);

// The second yes, which starts on NO. `pick` is 0 = NO, 1 = YES.
void drawUpdateConfirm(Framebuffer& fb, UpdateTarget target, const char* fromVersion,
                       const char* toVersion, int pick);

// A running or finished install. `net` is the join it does for itself, before any byte arrives.
void drawUpdateProgress(Framebuffer& fb, const InstallStatus& install,
                        const NetStatus& net);

} // namespace mal
