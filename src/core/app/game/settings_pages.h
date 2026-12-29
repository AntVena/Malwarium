// settings_pages.h: CFG's pages over the Settings record: UI MODE, BRIGHTNESS, SOUND and VOLUME,
// and the CARE ALERTS switch. Changed only through SettingsHost, so a setting lands once, applied
// and saved, whichever page changes it.
#pragma once

#include "core/app/game/cfg_page.h"
#include "core/app/game/screen_host.h"
#include "core/audio/sound.h"           // SoundMode

namespace mal {

class Framebuffer;

class SettingsHost : public virtual ScreenHost {
public:
    virtual void setUiMode(UiMode m) = 0;
    virtual void setBrightness(int level) = 0;
    virtual void setSoundMode(SoundMode m) = 0;
    virtual void previewVolume(int level) = 0;   // heard while the focus moves
    virtual void setVolume(int level) = 0;
    virtual void setCareAlerts(bool on) = 0;

protected:
    ~SettingsHost() = default;
};

class SettingsPages {
public:
    // Seeds the focus at the applied value.
    void open(const SettingsHost& host, CfgScreen page);

    CfgMove onUiMode(SettingsHost& host, const ButtonEvent& ev);
    CfgMove onBrightness(SettingsHost& host, const ButtonEvent& ev);
    CfgMove onSound(SettingsHost& host, const ButtonEvent& ev);
    CfgMove onVolume(SettingsHost& host, const ButtonEvent& ev);
    // CARE ALERTS is a switch, not a page: the DEVICE group flips it where it stands.
    void flipCareAlerts(SettingsHost& host);

    void drawUiMode(Framebuffer& fb, const SettingsHost& host) const;
    void drawBrightness(Framebuffer& fb, const SettingsHost& host) const;
    void drawSound(Framebuffer& fb, const SettingsHost& host) const;
    void drawVolume(Framebuffer& fb, const SettingsHost& host) const;

private:
    int pick_ = 0;   // the open picker's value; never open together, so one field
};

}  // namespace mal
