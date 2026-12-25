#include "core/app/game/radio_pages.h"

#include "core/app/operator.h"
#include "core/app/settings.h"
#include "core/ui/cfg_pickers.h"
#include "core/ui/cfg_screen.h"
#include "core/ui/layout.h"
#include "core/ui/update_screen.h"      // the QR pages

namespace mal {

namespace {
HomeNetwork homeNetwork(const RadioHost& host) {
    return host.deviceStatus().netProvisioned() ? HomeNetwork::Saved : HomeNetwork::Unsaved;
}

// The LINK picker's order: how much of the radio each takes, like AUDIT's.
constexpr LinkMode kLinkLadder[kLinkModeCount] = {LinkMode::Off, LinkMode::Responsive,
                                                  LinkMode::On};
int linkRow(LinkMode m) {
    for (int i = 0; i < kLinkModeCount; ++i)
        if (kLinkLadder[i] == m) return i;
    return 0;
}
}  // namespace

void RadioPages::open(const RadioHost& host, CfgScreen page) {
    switch (page) {
        case CfgScreen::Audit: pick_ = static_cast<int>(host.auditMode()); break;
        case CfgScreen::PediaAp: pick_ = host.settingsRecord().ap ? 1 : 0; break;
        case CfgScreen::Link: pick_ = linkRow(host.settingsRecord().link); break;
        default: break;
    }
}

// Escalating picker: OFF -> SCAN -> SCAN+CAP -> OFF.
CfgMove RadioPages::onAudit(RadioHost& host, const ButtonEvent& ev) {
    return pickerPress(ev, [&] { pick_ = stepRow(pick_, 3, +1); }, [&] {
        host.setAuditMode(static_cast<AuditMode>(pick_));
        return CfgMove::leave();
    });
}

CfgMove RadioPages::onAp(RadioHost& host, const ButtonEvent& ev) {
    return pickerPress(ev, [&] { pick_ ^= 1; }, [&] {
        host.setApEnabled(pick_ != 0);
        // Turning the AP ON leads straight to the QR to connect (also the "see the QR"
        // path when it is already on). OFF has no QR to show.
        if (pick_ == 0) return CfgMove::leave();
        qrPage_ = 0;             // start on the join-network QR
        return CfgMove::show(CfgScreen::PediaQr);
    });
}

// RESPONSIVE with nothing to guard asks for the network first, and is switched on by the
// choice. HOME NET changes it at any time.
CfgMove RadioPages::onLink(RadioHost& host, const ButtonEvent& ev) {
    return pickerPress(ev, [&] { pick_ = stepRow(pick_, kLinkHomeRow + 1, +1); }, [&] {
        const bool responsive =
            pick_ != kLinkHomeRow && kLinkLadder[pick_] == LinkMode::Responsive;
        if (pick_ == kLinkHomeRow || (responsive && !host.operatorRecord().hasHomeNetwork())) {
            pickForResponsive_ = responsive;
            picker_.open();
            return CfgMove::show(CfgScreen::HomeNet);
        }
        host.setLinkMode(kLinkLadder[pick_]);
        return CfgMove::leave();
    });
}

CfgMove RadioPages::onHomeNet(RadioHost& host, const ButtonEvent& ev) {
    return pickerPress(ev, [&] { picker_.step(host, +1); }, [&] {
        if (!picker_.choose(host)) return CfgMove::stay();
        if (pickForResponsive_) host.setLinkMode(LinkMode::Responsive);
        return CfgMove::leave();
    });
}

// Two QR pages: A cycles join-network and the 'Pedia URL; C exits.
CfgMove RadioPages::onPediaQr(RadioHost& host, const ButtonEvent& ev) {
    if (ev.button == Button::A) {
        qrPage_ = stepRow(qrPage_, pediaQrPages(homeNetwork(host)), +1);
        host.markDirty();
    } else if (ev.button == Button::C) {
        return CfgMove::leave();
    }
    return CfgMove::stay();
}

void RadioPages::drawGroup(Framebuffer& fb, const RadioHost& host, int cursor) const {
    CfgRadioView v;
    v.cursor = cursor;
    v.owner = host.deviceStatus().radioOwner();
    v.audit = host.auditMode();
    v.link = host.settingsRecord().link;
    v.apOn = host.settingsRecord().ap;
    v.updateLive = host.netConnectWanted();
    drawCfgRadio(fb, v);
}

void RadioPages::drawAudit(Framebuffer& fb, const RadioHost& host) const {
    drawAuditMode(fb, pick_, static_cast<int>(host.auditMode()));
}

void RadioPages::drawAp(Framebuffer& fb, const RadioHost& host) const {
    drawApToggle(fb, pick_, host.settingsRecord().ap ? OnOff::On : OnOff::Off);
}

void RadioPages::drawLink(Framebuffer& fb, const RadioHost& host) const {
    LinkNotes notes;
    const Operator& op = host.operatorRecord();
    if (op.hasHomeNetwork()) notes.homeNet = op.homeNetworkName;
    notes.beat = host.screenBeat();
    notes.peersOnly = host.linkAmbientStarved();
    drawLinkMode(fb, pick_, linkRow(host.settingsRecord().link), notes);
}

void RadioPages::drawPediaQr(Framebuffer& fb, const RadioHost& host) const {
    mal::drawPediaQr(fb, qrPage_, homeNetwork(host));
}

}  // namespace mal
