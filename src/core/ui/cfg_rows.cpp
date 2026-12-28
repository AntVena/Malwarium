#include "core/ui/cfg_rows.h"

#include <iterator>

// DEV_CFG_RESET_ROW, read only by #ifdef, which the include scan does not count.
#include "dev_config.h"
#include "core/ui/layout.h"   // kVisibleRows
#include "generated/assets.h"

namespace mal {

namespace {

template <int N>
CfgRows rowsOf(const CfgRow (&rows)[N]) { return {rows, N}; }

}  // namespace

int CfgRows::indexOf(CfgScreen target) const {
    for (int i = 0; i < n; ++i)
        if (row[i].target == target) return i;
    return -1;
}

CfgRows cfgRows() {
    static const CfgRow kRows[] = {
        {"SYSTEM INFO", &ASSET_ICON_CFG_SYSINFO, CfgScreen::SysInfo},
        {"HACKERTAG", &ASSET_ICON_CFG_TAG, CfgScreen::HackerTag},
        {"TITLE", &ASSET_ICON_CFG_TITLE, CfgScreen::Titles},
        {"DEVICE", &ASSET_ICON_CFG_DEVICE, CfgScreen::Device},
        {"RADIO", &ASSET_ICON_CFG_RADIO, CfgScreen::Radio},
        {"UPDATES", &ASSET_ICON_CFG_UPDATE, CfgScreen::Update},
#ifdef DEV_CFG_RESET_ROW
        {"RESET TO HATCH", &ASSET_ICON_CFG, CfgScreen::ResetHatch},
#endif
    };
#ifndef DEV_CFG_RESET_ROW
    static_assert(std::size(kRows) <= kVisibleRows, "the list never scrolls: use a group");
#endif
    return rowsOf(kRows);
}

CfgRows cfgGroupRows(CfgScreen group) {
    // How the device presents itself, then its two actions, the one that destroys last.
    static const CfgRow kDevice[] = {
        {"UI MODE", &ASSET_ICON_CFG_UIMODE, CfgScreen::UiMode},
        {"CARE ALERTS", &ASSET_ICON_CFG_ALERTS, CfgScreen::CareAlerts},
        {"BRIGHTNESS", &ASSET_ICON_CFG_BRIGHTNESS, CfgScreen::Brightness},
        {"SOUND", &ASSET_ICON_CFG_SOUND, CfgScreen::Sound},
        {"VOLUME", &ASSET_ICON_CFG_VOLUME, CfgScreen::Volume},
        {"THEME", &ASSET_ICON_CFG_THEME, CfgScreen::Theme},
        {"BACKGROUND", &ASSET_ICON_CFG_BACKGROUND, CfgScreen::Background},
        {"TIPS", &ASSET_ICON_CFG_TIPS, CfgScreen::Tips},
        {"TRAVEL MODE", &ASSET_ICON_CFG_TRAVEL, CfgScreen::Travel},
        {"FORMAT SD", &ASSET_ICON_CFG_FORMATSD, CfgScreen::FormatSd},
    };
    // In RadioOwner's priority order, highest first: the screen says the nearest the top wins.
    static const CfgRow kRadio[] = {
        {"PEDIA AP", nullptr, CfgScreen::PediaAp},
        {"LINK MODE", nullptr, CfgScreen::Link},
        {"AUDIT", nullptr, CfgScreen::Audit},
    };
    if (group == CfgScreen::Device) return rowsOf(kDevice);
    if (group == CfgScreen::Radio) return rowsOf(kRadio);
    return {};
}

CfgScreen cfgParentGroup(CfgScreen s) {
    for (CfgScreen group : {CfgScreen::Device, CfgScreen::Radio})
        if (cfgGroupRows(group).indexOf(s) >= 0) return group;
    // The screens with no row of their own, each opened from another.
    switch (s) {
        case CfgScreen::PediaQr: return CfgScreen::Radio;
        case CfgScreen::HomeNet: return CfgScreen::Link;
        case CfgScreen::UpdateQr: return CfgScreen::Update;
        default: return s;
    }
}

} // namespace mal
