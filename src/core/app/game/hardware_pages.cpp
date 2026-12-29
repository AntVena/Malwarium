#include "core/app/game/hardware_pages.h"

#include <cstdio>

#include "tunables.h"
#include "core/app/operator.h"
#include "core/app/settings.h"
#include "core/model/hacker_rank.h"
#include "core/ui/cfg_screen.h"

namespace mal {

void HardwarePages::open(HardwareHost& host, CfgScreen page) {
    switch (page) {
        case CfgScreen::Travel:
            pick_ = 0;
            if (!host.deviceStatus().travelSleepRequested()) host.clearTravelSleep();
            break;
        case CfgScreen::FormatSd:
            pick_ = 0;
            if (host.deviceStatus().sdFormatState() != SdFormatState::Working) host.clearSdFormatResult();
            break;
        default: break;
    }
}

// A re-checks the card (a card inserted after boot is picked up, and the result lands
// on this page's SD line). B arms the hidden hold (CfgMenu::holdB).
CfgMove HardwarePages::onSysInfo(HardwareHost& host, const ButtonEvent& ev) {
    if (ev.button == Button::A) host.requestSdRecheck();
    else if (ev.button == Button::B) host.armHoldB();
    else if (ev.button == Button::C) return CfgMove::leave();
    return CfgMove::stay();
}

// Once the request is latched every button is inert: the device tier is already landing
// a save and powering the panel down, and a press that half-cancelled that would leave
// the operator guessing which state they are in. A refusal is read, then any button leaves.
CfgMove HardwarePages::onTravel(HardwareHost& host, const ButtonEvent& ev) {
    const TravelSleepState st = host.deviceStatus().travelSleepState();
    if (st == TravelSleepState::Requested) return CfgMove::stay();
    CfgMove move = CfgMove::stay();
    if (st == TravelSleepState::NotSaved) {
        host.clearTravelSleep();
        move = CfgMove::leave();
    } else if (ev.button == Button::A) pick_ ^= 1;
    else if (ev.button == Button::B) {
        if (pick_ == 1) host.requestTravelSleep();
        else move = CfgMove::leave();
    } else if (ev.button == Button::C) move = CfgMove::leave();
    return move;
}

// Working: every button is inert, as travel's are once latched, since nothing pressed
// here could stop a format. A result is read, then any button leaves. YES on a busy
// card is refused by the request itself.
CfgMove HardwarePages::onFormatSd(HardwareHost& host, const ButtonEvent& ev) {
    const SdFormatState st = host.deviceStatus().sdFormatState();
    if (st == SdFormatState::Working) return CfgMove::stay();
    CfgMove move = CfgMove::stay();
    if (st != SdFormatState::Idle) {
        host.clearSdFormatResult();
        move = CfgMove::leave();
    } else if (ev.button == Button::A) {
        pick_ ^= 1;
    } else if (ev.button == Button::B) {
        if (pick_ == 0) move = CfgMove::leave();
        else host.requestSdFormat();
    } else if (ev.button == Button::C) {
        move = CfgMove::leave();
    }
    return move;
}

void HardwarePages::drawSysInfo(Framebuffer& fb, const HardwareHost& host) const {
    const Operator& op = host.operatorRecord();
    // RANK reads "R{n} {title}" so the endless numeric rank shows beside its title, the
    // same "R%d %s" form as STAT.
    char rankLine[28];
    std::snprintf(rankLine, sizeof(rankLine), "R%d %s", op.hackerRank,
                  hackerRankTitle(op.hackerRank));
    SysInfoView v;
    v.owner = host.deviceStatus().radioOwner();
    v.sd = host.deviceStatus().sdStatus();
    v.power = host.deviceStatus().powerStatus();
    v.uptimeMs = host.uptimeMs();
    v.fwVersion = host.deviceStatus().firmwareVersion();
    v.uiMode = host.settingsRecord().uiMode;
    v.rankTitle = rankLine;
    v.networksSeen = op.networksSeen;
    v.equippedTitle = host.equippedTitleName();
    v.captureEnabled = host.settingsRecord().audit == AuditMode::ScanCapture;
    v.handshakesSeen = op.cant.handshakesSeen;
    if (const int32_t held = host.heldBMs(); held >= 0)
        v.holdFrac = static_cast<float>(held) / kFactoryRevealMs;
    mal::drawSysInfo(fb, v);
}

// The question, then what became of the yes.
void HardwarePages::drawTravel(Framebuffer& fb, const HardwareHost& host) const {
    const TravelSleepState st = host.deviceStatus().travelSleepState();
    if (st == TravelSleepState::Idle) drawTravelConfirm(fb, pick_);
    else drawTravelStatus(fb, st);
}

void HardwarePages::drawFormatSd(Framebuffer& fb, const HardwareHost& host) const {
    const DeviceStatus& device = host.deviceStatus();
    if (device.sdFormatState() == SdFormatState::Idle)
        drawSdFormatConfirm(fb, pick_, device.sdStatus(), host.sdCardUse());
    else
        drawSdFormatStatus(fb, device.sdFormatState(), device.sdStatus());
}

}  // namespace mal
