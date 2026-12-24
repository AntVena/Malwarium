#include "core/app/game/encounter_screen.h"

#include "core/content/registry.h"
#include "core/ui/walk_screens.h"
#include "core/ui/layout.h"

namespace mal {

void EncounterScreen::onButton(EncounterHost& host, const ButtonEvent& ev) {
    const ItemDef* bypass = host.heldEncounterBypass();
    if (ev.button == Button::A) {
        stepList(host, +1);
    } else if (ev.button == Button::B) {
        if (choice_ == 0) host.fightWild(wild_);
        else if (choice_ == 1) host.resolveFlee(wild_);
        else if (bypass) host.resolveSinkhole(*bypass);
    } else if (ev.button == Button::C) {
        host.resolveFlee(wild_);                    // flee shortcut
    }
}

void EncounterScreen::stepList(const EncounterHost& host, int dir) {
    choice_ = stepRow(choice_, host.heldEncounterBypass() ? 3 : 2, dir);
}

void EncounterScreen::draw(Framebuffer& fb, const EncounterHost& host) const {
    EncounterIntroView v;
    v.enemyName = wild_.name;
    v.enemySprite = host.content().sprite(wild_.spriteName);
    v.level = wild_.level;
    v.diffPips = wild_.diffPips;
    if (const ItemDef* bypass = host.heldEncounterBypass()) v.bypassName = bypass->displayName;
    v.choice = choice_;
    v.beat = host.screenBeat();
    drawEncounterIntro(fb, v);
}

}  // namespace mal
