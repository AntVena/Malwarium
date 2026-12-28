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

// One per artifact the check found newer.
static int updateInstallRows(const UpdateStatus& status) {
    int n = 0;
    for (const UpdateTarget t : kUpdateArtifacts) n += status.offers(t) ? 1 : 0;
    return n;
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
    for (const UpdateTarget t : kUpdateArtifacts)
        if (status.offers(t) && --row == 0) return t;
    return UpdateTarget::None;
}

namespace {

const char* artifactName(UpdateTarget t) {
    return t == UpdateTarget::Firmware ? "FIRMWARE" : "PEDIA SITE";
}

// What is installed, and where this device looks for what would replace it.
void drawInstalledLine(Framebuffer& fb, const UpdateCheckView& v) {
    drawText(fb, kMargin, 28, "INSTALLED", palColor(Pal::INK_DIM));

    drawTextRight(fb, 28, "FROM", palColor(Pal::INK_DIM));
    // The version draws whole: a clipped "V0.81" reads as a real, older one. The host has what is
    // left, and loses its tail, since its head is what says which server.
    char host[24];
    updateHost(v.manifestUrl, host, sizeof(host));
    drawText(fb, kMargin, 40, v.firmwareVersion, palColor(Pal::INK));
    const int hostX = kMargin + textWidth(v.firmwareVersion) + kMargin;
    const int hostRoom = kActiveW - kMargin - hostX;
    if (hostRoom > 0) {
        // A port goes whole or not at all: ":8000" cut short is ":80", a real and different one.
        if (textWidth(host) > hostRoom)
            if (char* colon = std::strchr(host, ':')) *colon = '\0';
        const int w = std::min(textWidth(host), hostRoom);
        drawTextMarquee(fb, {kActiveW - kMargin - w, 40, w},
                        {host, v.sourceKnown ? palColor(Pal::INK) : palColor(Pal::INK_DIM)}, 0,
                        Overflow::Clip);
    }
}

// The check, an install row per newer artifact, and the flasher. Returns how many rows that was.
int drawUpdateRows(Framebuffer& fb, const UpdateStatus& status, const UpdateCheckView& v) {
    const bool busy = status.state == UpdateState::Checking;
    const int rows = updateCheckRows(status);
    for (int i = 0; i < rows; ++i) {
        const int y = 56 + i * 18;
        const UpdateRowKind kind = updateCheckRowKind(status, i);
        // The flasher needs no network of this device's, only a host to name.
        const bool live = kind == UpdateRowKind::FlashQr ? v.sourceKnown : v.ready;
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
            drawText(fb, 24, y + 3, artifactName(t), palColor(Pal::INK));
            drawTextRight(fb, y + 3, status.offered(t), palColor(Pal::ACCENT));
        }
    }
    return rows;
}

// What stops a check from running, and the screen that fixes it.
void drawUpdateBlocked(Framebuffer& fb, const UpdateCheckView& v, int y) {
    const auto line = [&](int n, const char* text) {
        drawText(fb, kMargin, y + 12 * n, text, palColor(Pal::WARN));
    };
    if (!v.provisioned) {
        line(0, "NO NETWORK SAVED:");
        line(1, "SET ONE UP FROM PEDIA AP");
    } else if (!v.sourceKnown) {
        line(0, "NO UPDATE SOURCE SET:");
        line(1, "THIS BUILD HAS NOWHERE");
        line(2, "TO LOOK.");
    }
}

void drawUpdateVerdict(Framebuffer& fb, const UpdateStatus& status, const NetStatus& net, int y) {
    const auto line = [&](int n, const char* text, Pal ink) {
        drawText(fb, kMargin, y + 12 * n, text, palColor(ink));
    };
    switch (status.state) {
        case UpdateState::Idle: line(0, "NOT CHECKED YET.", Pal::INK_DIM); break;
        case UpdateState::Checking:
            // Joining and fetching fail for different reasons, so they are told apart.
            if (net.state == NetState::Connecting) {
                line(0, "JOINING YOUR NETWORK...", Pal::WARN);
                break;
            }
            line(0, "FETCHING THE LIST...", Pal::WARN);
            if (net.state == NetState::Online) line(1, net.ip, Pal::INK_DIM);
            break;
        case UpdateState::UpToDate: line(0, "UP TO DATE.", Pal::ACCENT); break;
        case UpdateState::Available: line(0, "UPDATE READY.", Pal::ACCENT); break;
        case UpdateState::Failed:
            line(0, "CHECK FAILED:", Pal::WARN);
            line(1, updateFailText(status.fail), Pal::WARN);
            if (status.fail == UpdateFail::NoNetwork)
                line(2, "CHECK SETUP FROM PEDIA AP", Pal::WARN);
            break;
    }
}

}  // namespace

void drawUpdateCheck(Framebuffer& fb, const UpdateStatus& status, const NetStatus& net,
                     const UpdateCheckView& v) {
    drawHeaderBand(fb, "UPDATES");
    drawInstalledLine(fb, v);
    const int rows = drawUpdateRows(fb, status, v);
    const int verdictY = std::max(118, 56 + rows * 18 + 8);
    if (v.ready) drawUpdateVerdict(fb, status, net, verdictY);
    else drawUpdateBlocked(fb, v, verdictY);

    drawText(fb, kMargin, 164, "NOTHING INSTALLS WITHOUT", palColor(Pal::INK_DIM));
    drawText(fb, kMargin, 176, "ASKING YOU FIRST.", palColor(Pal::INK_DIM));
    drawHintBand(fb, "A NEXT  B DO  C BACK");
}

void drawUpdateConfirm(Framebuffer& fb, UpdateTarget target, const char* fromVersion,
                       const char* toVersion, int pick) {
    drawHeaderBand(fb, "INSTALL?");

    drawText(fb, kMargin, 30, artifactName(target), palColor(Pal::INK));

    drawText(fb, kMargin, 48, "NOW", palColor(Pal::INK_DIM));
    // The first 'Pedia onto a card replaces nothing.
    drawText(fb, 64, 48, fromVersion[0] ? fromVersion : "NONE FOUND", palColor(Pal::INK));
    drawText(fb, kMargin, 60, "NEW", palColor(Pal::INK_DIM));
    drawText(fb, 64, 60, toVersion, palColor(Pal::ACCENT));

    if (target == UpdateTarget::Firmware) {
        drawText(fb, kMargin, 80, "DOWNLOADS, CHECKS ITSELF,", palColor(Pal::INK_DIM));
        drawText(fb, kMargin, 92, "THEN RESTARTS.", palColor(Pal::INK_DIM));
        drawText(fb, kMargin, 104, "YOUR PET IS NOT TOUCHED.", palColor(Pal::INK_DIM));
    } else {
        drawText(fb, kMargin, 80, "REPLACES THE SITE ON THE", palColor(Pal::INK_DIM));
        drawText(fb, kMargin, 92, "SD CARD. NEEDS A CARD.", palColor(Pal::INK_DIM));
        drawText(fb, kMargin, 104, "YOUR PET IS NOT TOUCHED.", palColor(Pal::INK_DIM));
    }

    drawConfirmRows(fb, pick, "YES, INSTALL");
}

namespace {

// Nothing is written where it will be used until the digest has matched. An install joins for
// itself, which is a phase of its own and not a download stuck at zero.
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
        // A half download is never installed.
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
