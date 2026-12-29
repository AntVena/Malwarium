// updates_page.h: CFG's UPDATES page and the flash QR behind it. Three faces: a job's progress, the
// confirm an install row opens, and the row list. The job is the game's (UpdatesHost).
#pragma once

#include <cstdint>

#include "core/app/game/cfg_page.h"
#include "core/app/game/inline_confirm.h"
#include "core/app/game/screen_host.h"
#include "core/app/game/update_job.h"
#include "core/device/net_status.h"
#include "core/device/update_status.h"

namespace mal {

class Framebuffer;

// What UPDATES needs from the game: the update job, what it reports, and whether a
// check could run at all.
class UpdatesHost : public virtual ScreenHost {
public:
    virtual const UpdateJob& updateJob() const = 0;
    virtual bool updateCheckReady() const = 0;
    virtual void requestUpdateCheck() = 0;
    virtual void requestUpdateInstall(UpdateTarget t) = 0;
    virtual void clearInstallReport() = 0;

protected:
    ~UpdatesHost() = default;
};

class UpdatesPage {
public:
    CfgMove onButton(UpdatesHost& host, const ButtonEvent& ev);
    void draw(Framebuffer& fb, const UpdatesHost& host) const;
    // The flash QR: one page, so A does nothing and C goes back to the rows.
    CfgMove onFlashQr(const ButtonEvent& ev) const;
    void drawFlashQr(Framebuffer& fb, const UpdatesHost& host) const;

private:
    CfgMove onConfirm(UpdatesHost& host, const ButtonEvent& ev);
    CfgMove onRows(UpdatesHost& host, const ButtonEvent& ev);

    // The focused row. The rows an install or a new address takes away leave it on the last.
    int cursor(const UpdateStatus& status) const;

    int row_ = 0;
    // The yes/no over the rows, and what it would install.
    InlineConfirm confirm_;
    UpdateTarget asked_ = UpdateTarget::None;
};

}  // namespace mal
