#include "core/app/game/updates_page.h"

#include <algorithm>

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
    if (confirm_.isOpen()) return onConfirm(host, ev);
    return onRows(host, ev);
}

CfgMove UpdatesPage::onConfirm(UpdatesHost& host, const ButtonEvent& ev) {
    // The second yes, and the only path to a write.
    if (confirm_.onButton(ev) == InlineConfirm::Answer::Yes) host.requestUpdateInstall(asked_);
    return CfgMove::stay();
}

int UpdatesPage::cursor(const UpdateStatus& status) const {
    return std::min(row_, updateCheckRows(status) - 1);
}

CfgMove UpdatesPage::onRows(UpdatesHost& host, const ButtonEvent& ev) {
    const UpdateStatus& status = host.updateJob().status();
    if (ev.button == Button::A) {
        row_ = stepRow(cursor(status), updateCheckRows(status), +1);
    } else if (ev.button == Button::B) {
        switch (updateCheckRowKind(status, cursor(status))) {
            case UpdateRowKind::Check:
                host.requestUpdateCheck();      // no-ops unless ready
                break;
            case UpdateRowKind::Install:
                asked_ = updateCheckRowTarget(status, row_);
                confirm_.open();                // ask before anything is written, on NO
                break;
            case UpdateRowKind::FlashQr:
                // Needs no radio and no network: the code is drawn from an address this
                // device already holds, so it opens even when a check cannot run.
                if (host.updateJob().sourceKnown()) {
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
    checkView.row = cursor(status);
    if (install.state != InstallState::Idle) {
        drawUpdateProgress(fb, install, job.net());
    } else if (confirm_.isOpen()) {
        const DeviceStatus& device = host.deviceStatus();
        drawUpdateConfirm(fb, asked_,
                          asked_ == UpdateTarget::Firmware ? device.firmwareVersion()
                                                           : device.webBundleVersion(),
                          status.offered(asked_), confirm_.choice());
    } else {
        drawUpdateCheck(fb, status, job.net(), checkView);
    }
}

void UpdatesPage::drawFlashQr(Framebuffer& fb, const UpdatesHost& host) const {
    drawUpdateQr(fb, host.updateJob().manifestUrl());
}

}  // namespace mal
