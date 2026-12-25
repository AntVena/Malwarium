// update_screen.h: the UPDATES faces and the QR pages of the CFG surface. Unlike the settings
// screens (core/ui/cfg_screen.h), which read and write state this device already holds, these
// run a job (check, confirm, install) or hand a URL to something that can open it.
#pragma once

#include <cstddef>
#include <cstdint>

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

// Where the USB flasher lives, derived from the manifest address this device
// already checks: the publish host serves both, so `.../manifest.json` becomes
// `.../flash/` and nobody has to configure the same host twice. A device pointed
// at a fork, or at a laptop, gets that host's flasher for free.
//
// False (and an empty `out`) when there is no source to derive from, or the
// result wouldn't fit: a device with nowhere to look has no page to offer, and
// the UPDATES screen already says so.
bool updateFlasherUrl(const char* manifestUrl, char* out, size_t cap);

// L3 USB-flasher QR, reached from the UPDATES screen's last row. Encodes the
// address updateFlasherUrl derives from `manifestUrl` and says the two things a
// scanner can't: that the page needs Chrome on a computer, and that A is held
// down while the cable goes in. C exits.
void drawUpdateQr(Framebuffer& fb, const char* manifestUrl);

// L3 'Pedia QR: real, scannable QR pages the player cycles with A, in step order.
// Page 0 = join the local AP (WIFI: payload), then the home-network setup page
// while none is stored, then the 'Pedia URL. Reached by turning the AP on
// (PEDIA AP → ON). The AP address is fixed (192.168.4.1), so every code is static.
// Whether a home network is stored, which is what drops the setup page.
enum class HomeNetwork : uint8_t { Unsaved, Saved };
void drawPediaQr(Framebuffer& fb, int page, HomeNetwork home);

// How many QR pages the carousel offers, so the input handler and the renderer
// agree on what A wraps at. The setup step drops out once a network is stored.
int pediaQrPages(HomeNetwork home);

} // namespace mal
