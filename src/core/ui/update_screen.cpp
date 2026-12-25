#include "core/ui/update_screen.h"

#include <algorithm>
#include <cstdio>
#include <cstring>

#include "core/net/update_source.h"
#include "core/render/canvas.h"
#include "core/render/font.h"
#include "core/render/framebuffer.h"
#include "core/render/palette.h"
#include "core/ui/layout.h"
#include "core/ui/button_hints.h"
#include "core/ui/gauges.h"
#include "core/ui/widgets.h"

namespace mal {

const char* updateFailText(UpdateFail f) {
    switch (f) {
        case UpdateFail::NoSource:   return "NOWHERE TO LOOK.";
        case UpdateFail::NoNetwork:  return "COULD NOT JOIN.";
        case UpdateFail::NoAnswer:   return "THE HOST DID NOT ANSWER.";
        case UpdateFail::NoManifest: return "NO LIST PUBLISHED.";
        case UpdateFail::Malformed:  return "THE LIST MADE NO SENSE.";
        case UpdateFail::None:       break;
    }
    return "UNKNOWN.";
}

const char* installFailText(InstallFail f) {
    switch (f) {
        case InstallFail::NoNetwork:   return "LOST THE CONNECTION.";
        case InstallFail::NotOffered:  return "THE HOST NO LONGER HAS IT.";
        case InstallFail::Truncated:   return "THE DOWNLOAD CUT SHORT.";
        case InstallFail::Corrupt:     return "IT ARRIVED DAMAGED.";
        case InstallFail::NoRoom:      return "NOT ENOUGH ROOM.";
        case InstallFail::WriteFailed: return "COULD NOT WRITE IT.";
        case InstallFail::None:        break;
    }
    return "UNKNOWN.";
}

// The install rows exist only for what a check actually found. No check, no rows:
// there is nothing to install and nothing to name. Split out because both the
// row count and the row→kind mapping need the same number and must never differ.
static int updateInstallRows(const UpdateStatus& status) {
    if (status.state != UpdateState::Available) return 0;
    return (status.firmwareNewer ? 1 : 0) + (status.webNewer ? 1 : 0);
}

int updateCheckRows(const UpdateStatus& status) {
    return 1 + updateInstallRows(status) + 1;   // check · installs · flasher
}

UpdateRowKind updateCheckRowKind(const UpdateStatus& status, int row) {
    if (row <= 0) return UpdateRowKind::Check;
    if (row <= updateInstallRows(status)) return UpdateRowKind::Install;
    return UpdateRowKind::FlashQr;              // the last row, always
}

UpdateTarget updateCheckRowTarget(const UpdateStatus& status, int row) {
    if (updateCheckRowKind(status, row) != UpdateRowKind::Install)
        return UpdateTarget::None;
    int n = 0;
    if (status.firmwareNewer && ++n == row) return UpdateTarget::Firmware;
    if (status.webNewer && ++n == row) return UpdateTarget::Web;
    return UpdateTarget::None;
}

namespace {

const char* artifactName(UpdateTarget t) {
    return t == UpdateTarget::Firmware ? "FIRMWARE" : "PEDIA SITE";
}

// What is installed, and where this device looks for what would replace it.
void drawInstalledLine(Framebuffer& fb, const UpdateCheckView& v) {
    // What is on this device right now, so the verdict below has something to be
    // newer THAN. The web bundle's own version is only known once a check has read
    // the card's marker, so it appears with the result rather than here.
    drawText(fb, kMargin, 28, "INSTALLED", palColor(Pal::INK_DIM));

    // WHERE it looks, beside what it would replace. The full manifest URL is set
    // from the 'Pedia and is far too long for this panel, so this shows the host:
    // the part that answers "is this device still pointed at my publish server?".
    // A card-less device has no 'Pedia to read it from, which is the whole reason
    // it has to be legible here.
    drawTextRight(fb, 28, "FROM", palColor(Pal::INK_DIM));
    //
    // The version is the one that never gives way: it is what the verdict below is
    // measured against, and a clipped "V0.81" reads as a real, older version rather
    // than as a cut. So it draws whole and the host takes what is left, right-aligned
    // when it fits and cut from its tail when it doesn't: the head of a host is the
    // part that says which server. drawLabelValue has the opposite priority (its
    // value is whole, its label gives way), which is why this row doesn't use it.
    char host[24];
    updateHost(v.manifestUrl, host, sizeof(host));
    drawText(fb, kMargin, 40, v.firmwareVersion, palColor(Pal::INK));
    const int hostX = kMargin + textWidth(v.firmwareVersion) + kMargin;
    const int hostRoom = kActiveW - kMargin - hostX;
    if (hostRoom > 0) {
        // A port loses whole or not at all: cut mid-way, ":8000" reads as ":80", a
        // real and different port. The name before it is what says which server.
        if (textWidth(host) > hostRoom)
            if (char* colon = std::strchr(host, ':')) *colon = '\0';
        const int w = textWidth(host) < hostRoom ? textWidth(host) : hostRoom;
        drawTextMarquee(fb, {kActiveW - kMargin - w, 40, w},
                        {host, v.sourceKnown ? palColor(Pal::INK) : palColor(Pal::INK_DIM)}, 0,
                        Overflow::Clip);
    }
}

// The check row, an install row per newer artifact, and the flasher row. Returns how
// many rows were drawn.
int drawUpdateRows(Framebuffer& fb, const UpdateStatus& status, const UpdateCheckView& v) {
    // Row 0 is always the check, the last is always the flasher, and between them
    // sit what the check found. An install row names the artifact AND the version
    // it would bring, so the confirm that follows is never the first time the
    // operator sees what they are agreeing to.
    //
    // The flasher row is the one that does not depend on a network: it is the
    // answer to "the check can't run" and to "an update needs the cable", so it is
    // live whenever this device knows a host at all. That makes `v.sourceKnown`
    // rather than `v.ready` what lights it.
    const bool busy = status.state == UpdateState::Checking;
    const int rows = updateCheckRows(status);
    for (int i = 0; i < rows; ++i) {
        const int y = 56 + i * 18;
        const UpdateRowKind kind = updateCheckRowKind(status, i);
        const bool live = (kind == UpdateRowKind::FlashQr) ? v.sourceKnown : v.ready;
        if (i == v.row) drawFocusPlate(fb, y - 2, 18, y + 3, live ? Pal::ACCENT : Pal::INK_DIM);
        if (kind == UpdateRowKind::Check) {
            drawText(fb, 24, y + 3, busy ? "CHECKING..." : "CHECK NOW",
                     palColor(v.ready && !busy ? Pal::INK : Pal::INK_DIM));
        } else if (kind == UpdateRowKind::FlashQr) {
            drawText(fb, 24, y + 3, "FLASH OVER USB",
                     palColor(live ? Pal::INK : Pal::INK_DIM));
            drawTextRight(fb, y + 3, "SHOW QR", palColor(Pal::INK_DIM));
        } else {
            const UpdateTarget t = updateCheckRowTarget(status, i);
            const char* ver = (t == UpdateTarget::Firmware) ? status.firmwareVersion
                                                            : status.webVersion;
            drawText(fb, 24, y + 3, artifactName(t), palColor(Pal::INK));
            drawTextRight(fb, y + 3, ver, palColor(Pal::ACCENT));
        }
    }
    return rows;
}

void drawUpdateVerdict(Framebuffer& fb, const UpdateStatus& status, const NetStatus& net,
                       const UpdateCheckView& v, int verdictY) {
    // Why a check can't run, most-blocking first: each names the screen that
    // fixes it, since none of them is fixable from here. Both are SETUP: there is
    // no "turn the internet on" step to forget, because pressing CHECK NOW is what
    // grants the connection and finishing the job is what gives it back.
    if (!v.ready) {
        if (!v.provisioned) {
            drawText(fb, kMargin, verdictY, "NO NETWORK SAVED:", palColor(Pal::WARN));
            drawText(fb, kMargin, verdictY + 12, "SET ONE UP FROM PEDIA AP", palColor(Pal::WARN));
        } else if (!v.sourceKnown) {
            drawText(fb, kMargin, verdictY, "NO UPDATE SOURCE SET:", palColor(Pal::WARN));
            drawText(fb, kMargin, verdictY + 12, "THIS BUILD HAS NOWHERE", palColor(Pal::WARN));
            drawText(fb, kMargin, verdictY + 24, "TO LOOK.", palColor(Pal::WARN));
        }
    } else {
        // The verdict. Every state names itself in words, so the screen reads the
        // same in grayscale as in colour.
        switch (status.state) {
            case UpdateState::Idle:
                drawText(fb, kMargin, verdictY, "NOT CHECKED YET.", palColor(Pal::INK_DIM));
                break;
            // A check is two steps and they fail for different reasons, so the screen
            // separates them: joining the network is reported here because a job on
            // this screen is the only thing that ever asks for one.
            case UpdateState::Checking:
                if (net.state == NetState::Connecting) {
                    drawText(fb, kMargin, verdictY, "JOINING YOUR NETWORK...",
                             palColor(Pal::WARN));
                } else {
                    drawText(fb, kMargin, verdictY, "FETCHING THE LIST...",
                             palColor(Pal::WARN));
                    if (net.state == NetState::Online && net.ip[0])
                        drawText(fb, kMargin, verdictY + 12, net.ip, palColor(Pal::INK_DIM));
                }
                break;
            case UpdateState::UpToDate:
                drawText(fb, kMargin, verdictY, "UP TO DATE.", palColor(Pal::ACCENT));
                break;
            case UpdateState::Available:
                // The rows above say what and which version.
                drawText(fb, kMargin, verdictY, "UPDATE READY.", palColor(Pal::ACCENT));
                break;
            case UpdateState::Failed: {
                drawText(fb, kMargin, verdictY, "CHECK FAILED:", palColor(Pal::WARN));
                drawText(fb, kMargin, verdictY + 12, updateFailText(status.fail),
                         palColor(Pal::WARN));
                // A join that never came up is the one failure with somewhere to go
                // fix it, so it says where: the stored credentials are only ever
                // written from the setup portal.
                if (status.fail == UpdateFail::NoNetwork)
                    drawText(fb, kMargin, verdictY + 24, "CHECK SETUP FROM PEDIA AP",
                             palColor(Pal::WARN));
                break;
            }
        }
    }
}

}  // namespace

void drawUpdateCheck(Framebuffer& fb, const UpdateStatus& status, const NetStatus& net,
                     const UpdateCheckView& v) {
    drawHeaderBand(fb, "UPDATES");
    drawInstalledLine(fb, v);
    const int rows = drawUpdateRows(fb, status, v);
    // The verdict sits under the rows, not at a fixed line: only the Available
    // state grows the list past three, and it is also the only state whose verdict
    // is a single line, so the block below never runs into the standing promise.
    const int verdictY = std::max(118, 56 + rows * 18 + 8);
    drawUpdateVerdict(fb, status, net, v, verdictY);

    // The standing promise, on the screen where it matters: looking is not
    // installing, and the operator gets asked again before anything is written.
    drawText(fb, kMargin, 164, "NOTHING INSTALLS WITHOUT", palColor(Pal::INK_DIM));
    drawText(fb, kMargin, 176, "ASKING YOU FIRST.", palColor(Pal::INK_DIM));
    drawHintBand(fb, "A NEXT  B DO  C BACK");
}

void drawUpdateConfirm(Framebuffer& fb, UpdateTarget target, const char* fromVersion,
                       const char* toVersion, int pick) {
    drawHeaderBand(fb, "INSTALL?");

    drawText(fb, kMargin, 30, artifactName(target), palColor(Pal::INK));

    // From → to on separate lines: the operator is agreeing to a REPLACEMENT, and
    // seeing only the new version hides half of what that means.
    drawText(fb, kMargin, 48, "NOW", palColor(Pal::INK_DIM));
    // The first 'Pedia onto a card replaces nothing, and says so rather than leaving a gap.
    drawText(fb, 64, 48, fromVersion[0] ? fromVersion : "NONE FOUND", palColor(Pal::INK));
    drawText(fb, kMargin, 60, "NEW", palColor(Pal::INK_DIM));
    drawText(fb, 64, 60, toVersion, palColor(Pal::ACCENT));

    // What it actually costs, per target, in plain words.
    if (target == UpdateTarget::Firmware) {
        drawText(fb, kMargin, 80, "DOWNLOADS, CHECKS ITSELF,", palColor(Pal::INK_DIM));
        drawText(fb, kMargin, 92, "THEN RESTARTS.", palColor(Pal::INK_DIM));
        drawText(fb, kMargin, 104, "YOUR PET IS NOT TOUCHED.", palColor(Pal::INK_DIM));
    } else {
        drawText(fb, kMargin, 80, "REPLACES THE SITE ON THE", palColor(Pal::INK_DIM));
        drawText(fb, kMargin, 92, "SD CARD. NEEDS A CARD.", palColor(Pal::INK_DIM));
        drawText(fb, kMargin, 104, "YOUR PET IS NOT TOUCHED.", palColor(Pal::INK_DIM));
    }

    // NO first, and NO is where the cursor starts: an install is never one press
    // away from the row that offered it.
    drawConfirmRows(fb, pick, "YES, INSTALL");
}

namespace {

// The phase, named. Which one it is IS the safety story: nothing is written where it will be
// used until the digest has already matched. An install raises its own association, so
// joining is the phase before any byte arrives, and it is named rather than shown as a
// download stuck at zero.
const char* installPhase(InstallState state, NetState net) {
    switch (state) {
        case InstallState::Idle: return "WAITING...";
        case InstallState::Downloading:
            return net == NetState::Connecting ? "JOINING YOUR NETWORK..." : "DOWNLOADING...";
        case InstallState::Verifying: return "CHECKING IT ARRIVED WHOLE";
        case InstallState::Installing: return "WRITING...";
        case InstallState::Done: return "DONE.";
        case InstallState::Failed: return "STOPPED.";
    }
    return "";
}

}  // namespace

void drawUpdateProgress(Framebuffer& fb, const InstallStatus& install,
                        const NetStatus& net) {
    drawHeaderBand(fb, "INSTALLING");

    drawText(fb, kMargin, 30, artifactName(install.target), palColor(Pal::INK));
    drawText(fb, kMargin, 50, installPhase(install.state, net.state),
             palColor(install.state == InstallState::Failed ? Pal::WARN
                      : install.state == InstallState::Done ? Pal::ACCENT
                                                            : Pal::INK));

    // Dual-coded progress: a filled bar AND the counts, so the bar is never the
    // only thing carrying how far along this is.
    if (install.total > 0) {
        const uint32_t recv = std::min(install.received, install.total);
        drawProgressBar(fb, {kMargin, 72, kActiveW - 2 * kMargin, 10},
                        static_cast<float>(recv) / static_cast<float>(install.total),
                        palColor(Pal::ACCENT));
        char counts[32];
        std::snprintf(counts, sizeof(counts), "%luK OF %luK",
                      static_cast<unsigned long>(recv / 1024),
                      static_cast<unsigned long>(install.total / 1024));
        drawText(fb, kMargin, 88, counts, palColor(Pal::INK_DIM));
    }

    if (install.state == InstallState::Failed) {
        drawText(fb, kMargin, 112, installFailText(install.fail), palColor(Pal::WARN));
        // The reassurance that makes a failure boring: a half-download is never
        // installed, so the device is still running exactly what it was.
        drawText(fb, kMargin, 132, "NOTHING WAS CHANGED.", palColor(Pal::INK_DIM));
        drawText(fb, kMargin, 144, "SAFE TO TRY AGAIN.", palColor(Pal::INK_DIM));
    } else if (install.state == InstallState::Done) {
        if (install.restartNeeded)
            drawText(fb, kMargin, 112, "RESTARTING...", palColor(Pal::ACCENT));
        else
            drawText(fb, kMargin, 112, "THE SITE IS UP TO DATE.", palColor(Pal::ACCENT));
    } else {
        drawText(fb, kMargin, 112, "KEEP THE DEVICE POWERED.", palColor(Pal::WARN));
        drawText(fb, kMargin, 132, "YOU CAN LEAVE THIS SCREEN;", palColor(Pal::INK_DIM));
        drawText(fb, kMargin, 144, "IT KEEPS GOING.", palColor(Pal::INK_DIM));
    }
    drawHintBand(fb, "C BACK");
}

}  // namespace mal
