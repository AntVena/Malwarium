#include "core/ui/cfg_rows.h"

// DEV_CFG_RESET_ROW, read only by #ifdef, which the include scan does not count.
#include "dev_config.h"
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
    // Six rows = exactly kVisibleRows, so the release list never scrolls: anything
    // that would be a seventh belongs in one of the two group screens below. The
    // DEV reset row is appended only in dev builds (and is the one thing that does
    // push the list into scrolling: a dev build, deliberately).
    static const CfgRow kRows[] = {
        {"SYSTEM INFO", &ASSET_ICON_CFG_SYSINFO, CfgScreen::SysInfo},
        {"HACKERTAG", &ASSET_ICON_CFG_TAG, CfgScreen::HackerTag},
        {"TITLE", &ASSET_ICON_CFG_TITLE, CfgScreen::Titles},
        {"DEVICE", &ASSET_ICON_CFG_DEVICE, CfgScreen::Device},
        {"RADIO", &ASSET_ICON_CFG_RADIO, CfgScreen::Radio},
        {"UPDATES", &ASSET_ICON_CFG_UPDATE, CfgScreen::Update},
        // SD RECHECK is not a row: it acts on the SD line it reports through, so it
        // is the A press on System Info. PEDIA QR isn't one either: it's reached
        // from PEDIA AP (turning the AP ON opens the QR to connect).
#ifdef DEV_CFG_RESET_ROW
        {"RESET TO HATCH", &ASSET_ICON_CFG, CfgScreen::ResetHatch},
#endif
    };
    return rowsOf(kRows);
}

CfgRows cfgGroupRows(CfgScreen group) {
    // The device itself, rather than the world in it: how it presents, whether it is
    // running at all, and the card in its slot. None of them is worth a top-level row.
    static const CfgRow kDevice[] = {
        {"UI MODE", &ASSET_ICON_CFG_UIMODE, CfgScreen::UiMode},
        // CARE ALERTS beside it: the "!" marks are drawn on the same shelf UI MODE
        // styles. It is a switch rather than a screen: B flips it in place (onCfgGroup).
        {"CARE ALERTS", &ASSET_ICON_CFG_ALERTS, CfgScreen::CareAlerts},
        {"BRIGHTNESS", &ASSET_ICON_CFG_BRIGHTNESS, CfgScreen::Brightness},
        {"SOUND", &ASSET_ICON_CFG_SOUND, CfgScreen::Sound},
        {"VOLUME", &ASSET_ICON_CFG_VOLUME, CfgScreen::Volume},
        // THEME sits with them for the same reason BACKGROUND does (it is what the
        // device LOOKS like), and above it, because it is the wider of the two: the
        // background repaints one band of one screen, a theme repaints all of them.
        {"THEME", &ASSET_ICON_CFG_THEME, CfgScreen::Theme},
        // BACKGROUND belongs beside them and not on the top-level list: the release list
        // is exactly six rows so it never scrolls, and this is a presentation setting
        // like the two above it. What the device shows, not what it does. Its glyph
        // is a framed scene, the place the pet stands rather than the panel it stands in.
        {"BACKGROUND", &ASSET_ICON_CFG_BACKGROUND, CfgScreen::Background},
        // TIPS: every one-time card the device has shown, to read again. Not a device
        // setting, but the top-level list is held at six rows, and this is the group
        // about how the device presents itself, which includes how it explains itself.
        {"TIPS", &ASSET_ICON_CFG_TIPS, CfgScreen::Tips},
        {"TRAVEL MODE", &ASSET_ICON_CFG_TRAVEL, CfgScreen::Travel},
        // FORMAT SD is the group's other action, and last because it is the one row
        // here that destroys something. It lives with the device rather than beside
        // the SD line on System Info because a second action on that screen would be
        // a second meaning for a button press there, and this one cannot be taken back.
        {"FORMAT SD", &ASSET_ICON_CFG_FORMATSD, CfgScreen::FormatSd},
    };
    // The three radio TOGGLES, listed in the arbiter's own priority order, highest
    // first, so "the one nearest the top wins" is a rule the reader can check
    // against the screen instead of being told. PEDIA AP hosts, LINK transmits,
    // AUDIT listens. LINK MODE is the consent to be heard; the Hacker face's LINK slot is
    // the duel that consent enables.
    // Each is still its own affirmative choice on its own screen:
    // grouping them says they contend for one radio, not that switching one on
    // switches another.
    //
    // A running update job outranks all three and is NOT here, because it is not a
    // toggle: nothing about it is set in advance. drawCfgRadio draws it in above
    // them for exactly as long as it holds the radio. None of them names an icon: the mark
    // that says who is on the air is this group's glyph.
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
        // UPDATES is a plain L3 screen and no group, but backing out to it is what leaves
        // the cursor on the row that opened the code.
        case CfgScreen::UpdateQr: return CfgScreen::Update;
        default: return s;
    }
}

} // namespace mal
