#include "core/app/game/explore_control_screen.h"

#include "core/app/operator.h"
#include "core/app/settings.h"
#include "core/model/explore_walk.h"
#include "core/ui/walk_screens.h"
#include "core/ui/layout.h"

namespace mal {

void ExploreControlScreen::onButton(ExploreControlHost& host, const ButtonEvent& ev) {
    // The chord only opens this: driving the overlay with it would be awkward, since A
    // registers on its own first. A cycles, B does the focused thing, C backs out.
    if (ev.button == Button::A) { stepList(host, +1); return; }
    if (ev.button == Button::C) { host.leaveToIdle(); return; }
    if (ev.button != Button::B) return;
    switch (static_cast<ExploreControlRow>(row_)) {
        case ExploreControlRow::Ping: host.pingWalk(); break;
        // Inert with no key to spend: the row stays, and says so.
        case ExploreControlRow::Warp: if (host.hasWarpKey()) host.openWarpPicker(); break;
        // The two modes leave the overlay open, so the ON/OFF just changed is what the
        // player is looking at.
        case ExploreControlRow::AutoProgress:
            if (host.exploreWalk().zone())
                host.toggleAutoRestart(host.exploreWalk().zoneIndex());
            else host.toggleAutoProgress();
            break;
        case ExploreControlRow::Sinkhole: host.toggleEncounterBypass(); break;
        case ExploreControlRow::Sound:
            host.setExploreSound(!host.settingsRecord().exploreSound);
            break;
        case ExploreControlRow::Stop: host.stopWalk(); break;
    }
}

void ExploreControlScreen::stepList(const ExploreControlHost&, int dir) {
    row_ = stepRow(row_, kExploreControlRows, dir);
}

void ExploreControlScreen::draw(Framebuffer& fb, const ExploreControlHost& host) const {
    host.drawHabitat(fb, -1);
    const Operator& op = host.operatorRecord();
    const Settings& settings = host.settingsRecord();
    ExploreControlView v;
    v.cursor = row_;
    v.hasWarpKey = host.hasWarpKey();
    const ExploreWalk& walk = host.exploreWalk();
    v.autoOn = op.autoProgress;
    if (const EndlessZoneDef* z = walk.zone()) {
        v.autoLabel = z->gear.autoRestart;
        v.autoOn = op.gear[walk.zoneIndex()].autoRestart;
    }
    v.sinkholeOn = op.useEncounterBypass;
    v.sinkholesHeld = host.encounterBypassHeld();
    v.sound = !soundModeAllows(settings.soundMode, SoundTier::Event) ? ExploreSound::OffInCfg
              : settings.exploreSound                                ? ExploreSound::On
                                                                     : ExploreSound::Muted;
    v.xpEfficiencyPct = host.exploreXpEfficiencyPct();
    drawExploreControl(fb, v);
}

}  // namespace mal
