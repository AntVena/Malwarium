#include "core/app/game/updates_page.h"

#include "core/app/game/device_status.h"

#include "core/ui/layout.h"
#include "core/ui/qr_screen.h"
#include "core/ui/update_screen.h"

namespace mal {

// Leaving does not cancel a job. The job holds the radio, so a download finishes and
// its outcome waits here.
CfgMove UpdatesPage::onButton(UpdatesHost& host, const ButtonEvent& ev) {
    const UpdateJob& job = host.updateJob();
    if (job.live() || job.install().state != InstallState::Idle) {
        if (ev.button != Button::C) return CfgMove::stay();
        // Only a finished job's report is cleared on the way out; a live one keeps its
        // progress to come back to.
        if (!job.live()) host.clearInstallReport();
        return CfgMove::leave();
    }
    if (confirm_ != UpdateTarget::None) return onConfirm(host, ev);
    return onRows(host, ev);
}

CfgMove UpdatesPage::onConfirm(UpdatesHost& host, const ButtonEvent& ev) {
    if (ev.button == Button::A) confirmPick_ ^= 1;      // NO <-> YES
    else if (ev.button == Button::B) {
        // The second yes, and the only path to a write.
        if (confirmPick_ == 1) host.requestUpdateInstall(confirm_);
        confirm_ = UpdateTarget::None;
        confirmPick_ = 0;
    } else if (ev.button == Button::C) {
        confirm_ = UpdateTarget::None;
        confirmPick_ = 0;
    }
    host.markDirty();
    return CfgMove::stay();
}

CfgMove UpdatesPage::onRows(UpdatesHost& host, const ButtonEvent& ev) {
    const UpdateStatus& status = host.updateJob().status();
    if (ev.button == Button::A) {
        row_ = stepRow(row_, updateCheckRows(status), +1);
        host.markDirty();
    } else if (ev.button == Button::B) {
        switch (updateCheckRowKind(status, row_)) {
            case UpdateRowKind::Check:
                host.requestUpdateCheck();      // no-ops unless ready
                row_ = 0;                       // a fresh check invalidates the rows
                break;
            case UpdateRowKind::Install:
                confirm_ = updateCheckRowTarget(status, row_);
                confirmPick_ = 0;               // ask before anything is written, on NO
                host.markDirty();
                break;
            case UpdateRowKind::FlashQr:
                // Needs no radio and no network: the code is drawn from an address this
                // device already holds, so it opens even when a check cannot run.
                if (host.updateJob().sourceKnown()) {
                    host.markDirty();
                    return CfgMove::show(CfgScreen::UpdateQr);
                }
                break;
        }
    } else if (ev.button == Button::C) {
        return CfgMove::leave();
    }
    return CfgMove::stay();
}

// C returns to UPDATES with its cursor still on the row that opened this. The defocus
// and the sleep are held off while it shows (qrScreenActive): a phone takes longer
// than the idle window to read it.
CfgMove UpdatesPage::onFlashQr(const ButtonEvent& ev) const {
    return ev.button == Button::C ? CfgMove::leave() : CfgMove::stay();
}

void UpdatesPage::draw(Framebuffer& fb, const UpdatesHost& host) const {
    const UpdateJob& job = host.updateJob();
    const UpdateStatus& status = job.status();
    const InstallStatus& install = job.install();
    UpdateCheckView checkView;
    checkView.ready = host.updateCheckReady();
    checkView.provisioned = host.deviceStatus().netProvisioned();
    checkView.sourceKnown = job.sourceKnown();
    checkView.firmwareVersion = host.deviceStatus().firmwareVersion();
    checkView.manifestUrl = job.manifestUrl();
    checkView.row = row_;
    // The input handler's three faces, in its order: a live or just-finished job outranks
    // the confirm, which outranks the list.
    if (job.live() || install.state != InstallState::Idle) {
        if (job.target() == UpdateTarget::None && install.state == InstallState::Idle)
            drawUpdateCheck(fb, status, host.updateJob().net(), checkView);
        else
            drawUpdateProgress(fb, install, host.updateJob().net());
    } else if (confirm_ != UpdateTarget::None) {
        const bool fw = confirm_ == UpdateTarget::Firmware;
        const DeviceStatus& device = host.deviceStatus();
        drawUpdateConfirm(fb, confirm_, fw ? device.firmwareVersion() : device.webBundleVersion(),
                          fw ? status.firmwareVersion : status.webVersion, confirmPick_);
    } else {
        drawUpdateCheck(fb, status, host.updateJob().net(), checkView);
    }
}

void UpdatesPage::drawFlashQr(Framebuffer& fb, const UpdatesHost& host) const {
    drawUpdateQr(fb, host.updateJob().manifestUrl());
}

}  // namespace mal
