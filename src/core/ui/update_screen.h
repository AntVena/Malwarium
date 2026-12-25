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

// L3 update check, and the ONLY screen that ever puts this device on a network.
// CHECK NOW, plus an install row per artifact the last check found to be newer.
//
// There is no separate internet consent to arm first: pressing CHECK NOW is the
// directive to go online, and the job hands the radio back when it reaches a
// terminal outcome (Game::netConnectWanted). So the association's own progress is
// reported HERE, as the first step of a job: `net` drives the CONNECTING → FETCHING
// split and a failed join names the setup portal that fixes it.
//
struct UpdateCheckView {
    // Whether a check is even possible: a stored network and a manifest source, both of
    // which are SETUP rather than permission. When it isn't, the screen names the
    // missing piece instead of offering a button that would no-op.
    bool ready = false;
    bool provisioned = false;        // a network is stored
    bool sourceKnown = false;        // a manifest source is set; lights the flasher row
    const char* firmwareVersion = "";
    // Shown host-only beside the installed version: where this device looks, which a
    // card-less one can read nowhere else.
    const char* manifestUrl = "";
    int row = 0;                     // the focused row
};
void drawUpdateCheck(Framebuffer& fb, const UpdateStatus& status, const NetStatus& net,
                     const UpdateCheckView& v);

// How many rows drawUpdateCheck offers, so the input handler and the renderer
// agree on what A cycles through: CHECK NOW, then one install row per artifact
// reported newer, then FLASH OVER USB. Row 0 is always the check and the last row
// is always the flasher, which is why the middle is the only part that varies.
int updateCheckRows(const UpdateStatus& status);

// What B on `row` actually does. Three different acts share one cursor (start a
// check, open an install confirm, open the flasher QR), so both the input handler
// and the renderer ask this instead of deriving it from the index twice and
// eventually disagreeing.
enum class UpdateRowKind : unsigned char { Check, Install, FlashQr };
UpdateRowKind updateCheckRowKind(const UpdateStatus& status, int row);

// Which artifact an INSTALL row selects; None for any other row. Paired with
// updateCheckRowKind above, so a row can never install the artifact next to the
// one it names.
UpdateTarget updateCheckRowTarget(const UpdateStatus& status, int row);

// The second yes. Names what is about to be replaced and what it is replaced with,
// and starts on NO: an install is never one press away from the row that offered
// it. `pick` is 0 = NO, 1 = YES.
void drawUpdateConfirm(Framebuffer& fb, UpdateTarget target, const char* fromVersion,
                       const char* toVersion, int pick);

// A running (or finished) install: which artifact, how far in, and what it cost if
// it failed. Progress is dual-coded (a bar AND the byte counts), so the screen
// still reports in grayscale. `net` names the join an install does for itself,
// which is the phase before any byte arrives.
void drawUpdateProgress(Framebuffer& fb, const InstallStatus& install,
                        const NetStatus& net);

} // namespace mal
