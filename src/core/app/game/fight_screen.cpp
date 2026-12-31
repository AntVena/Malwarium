#include "core/app/game/fight_screen.h"
#include "core/app/game/camo_art.h"

#include <algorithm>

#include "core/app/game/link_play.h"
#include "core/content/registry.h"
#include "core/render/camo.h"
#include "core/render/canvas.h"   // kCombatAnimMs: the stage clock
#include "core/render/sprite.h"
#include "core/model/shiboleet_meeting.h"
#include "core/ui/combat_screen.h"
#include "core/ui/duel_card.h"
#include "core/ui/swarm_view.h"

namespace mal {

namespace {

void onExploitPicker(FightScreenHost& host, Combat& combat, Button button) {
    if (button == Button::A) combat.picker().next();
    else if (button == Button::B) {
        // B opens a band, then commits inside it. A picker with one band starts inside.
        if (combat.picker().enterBand()) return;
        if (!combat.commitPick()) return;
        host.playSound(Sound::ExploitFire);
        // Combat has patched Health already; the item and the rest of its effects are the host's.
        if (const char* id = combat.takeCommittedItem()) host.consumeCombatItem(id);
    } else if (button == Button::C) {
        if (!combat.picker().leaveBand()) combat.picker().close();
    }
}

}  // namespace

void FightScreen::onButton(FightScreenHost& host, const ButtonEvent& ev) {
    Fight& fight = host.liveFight();
    if (fight.introLeft > 0) {
        const PvpSession* s = host.linkPlay().session();
        if (!s || !s->caught() || kDuelIntroSteps - fight.introLeft >= kDuelIntroCaughtSteps)
            endIntro(host);
        return;
    }
    Combat& combat = fight.combat;
    if (fight.over()) {
        if (ev.button == Button::B || ev.button == Button::C) host.finishCombat();
        return;
    }
    // Two devices play a duel separately, turn for turn (link_play.h), so nothing may pause or end
    // one copy of it.
    const bool duel = host.fight().isDuel();

    if (ev.chordAC) {
        if (!duel) host.openExploitPicker();
        return;
    }
    if (combat.picker().isOpen()) {
        onExploitPicker(host, combat, ev.button);
        return;
    }
    // Closed, VS, KIT, closed. The fight runs on under it, so reading costs turns.
    if (ev.button == Button::B) {
        statsPage_ = (statsPage_ + 1) % (kCombatStatPages + 1);
        return;
    }
    // A hurries the turn along, which is safe in a duel: the fight is already decided. C runs,
    // which no fight between two pets allows (Fight::petVersusPet).
    if (ev.button == Button::A) {
        fight.takeTurn();
        playTurnSound(host);
    } else if (ev.button == Button::C && !host.fight().petVersusPet()) {
        fight.flee();
        playTurnSound(host);
    }
}

void FightScreen::endIntro(FightScreenHost& host) {
    host.liveFight().introLeft = 0;
    host.playSound(Sound::CombatStart);
}

void FightScreen::beat(FightScreenHost& host) {
    Fight& fight = host.liveFight();
    if (fight.introLeft > 0) return;
    if (!fight.over()) {
        // The open picker holds the fight for the human reading it.
        if (fight.combat.picker().isOpen() || ++fight.turnBeat < fight.beatsForTurn()) return;
        fight.takeTurn();
        playTurnSound(host);
        return;
    }
    // The verdict is written where a beaten rival dissolves, so it waits for that to finish.
    if (!host.combatOutroEligible() || host.fxBeat() >= kAbsorbTotalBeats) ++fight.resultBeat;
    if (host.verdictHandsOff() && fight.resultBeat >= kExploreRevealHoldBeats)
        host.finishCombat();
}

void FightScreen::playTurnSound(FightScreenHost& host) const {
    const Combat& c = host.fight().combat;
    switch (c.outcome()) {
        case Combat::Outcome::Ongoing: break;
        case Combat::Outcome::Fled: host.playSound(Sound::Fled); return;
        default: host.playSound(Sound::Knockout); return;
    }
    // A walk's fights play in a pocket, so only their start and end sound.
    if (host.exploreFightLive()) return;
    if (c.lastWasStunned()) host.playSound(Sound::Stunned);
    else if (c.lastBacklash().from == Backlash::From::Backdoor)   // a blow, to whoever threw it
        host.playSound(c.lastByPlayer() ? Sound::HitTaken : Sound::HitDealt);
    // Not the passive ticks and wind-ups, or every turn would beep.
    else if (!c.lastWasStrike()) return;
    else if (c.lastDamage() == 0 || c.lastRansomed() || c.lastSwarmed()) host.playSound(Sound::Blocked);
    else host.playSound(c.lastByPlayer() ? Sound::HitDealt : Sound::HitTaken);
}

void FightScreen::closed(uint32_t nowMs) {
    lastAnimMs_ = nowMs;
    camo_ = {};
}

bool FightScreen::tick(FightScreenHost& host, uint32_t nowMs) {
    if (nowMs - lastAnimMs_ < static_cast<uint32_t>(kCombatAnimMs)) return false;
    lastAnimMs_ = nowMs;
    animBeat_++;
    if (host.fight().introLeft > 0) {
        if (--host.liveFight().introLeft == 0) endIntro(host);
        return true;
    }
    host.liveFight().hitBeat++;
    // On the fighters' own clock, or it reads as a second screen laid over theirs.
    if (host.fight().combat.enemy().isSwarm) host.stepGuardianFlock();
    stepCamo(host);
    return true;
}

// FX_CAMO: whose colours the pet wears. Read fresh each tick and not at the swing, so a borrowed
// colour holds through the rival's turn, until the pet casts something else.
void FightScreen::stepCamo(const FightScreenHost& host) {
    const Combat& combat = host.fight().combat;
    const bool flip = host.linkPlay().localIsEnemySide();
    const Combatant& self = flip ? combat.enemy() : combat.player();
    const Combatant& rival = flip ? combat.player() : combat.enemy();
    const SpriteData* wear =
        camoTargetSprite(host.content(), camoTarget(self, rival), rival.spriteName, self.stage);
    // From one disguise into another, the old one stays behind the change (camo.h's `from`). By
    // the art and not the move, or two moves naming one creature would flicker.
    if (wear && wear != camo_.worn && camo_.level > 0) {
        camo_.leaving = camo_.worn;
        camo_.level = 0;
    }
    if (wear) camo_.worn = wear;
    camo_.level = camoAdvance(camo_.level, wear != nullptr);
    if (!wear) camo_.leaving = nullptr;
}

void FightScreen::drawIntro(Framebuffer& fb, const FightScreenHost& host) const {
    const PvpSession* s = host.linkPlay().session();
    if (!s) return;
    DuelIntroView v;
    host.linkPlay().sides(host, &v.local, &v.rival);
    v.level = std::max(s->local.level, s->remote.level);
    v.flag = s->staked();
    v.caught = s->caught();
    v.step = kDuelIntroSteps - host.fight().introLeft;
    v.beat = host.screenBeat();
    drawDuelIntro(fb, v);
}

void FightScreen::draw(Framebuffer& fb, const FightScreenHost& host) const {
    if (host.fight().introLeft > 0) { drawIntro(fb, host); return; }
    const Combat& combat = host.fight().combat;
    const ContentRegistry& registry = host.content();

    CombatView v;
    v.content = &registry;
    // On a duel guest's screen Combat's player seat is the host's pet (pvp_battle.h), so the
    // sprites come from the fight and the screen swaps the seats.
    v.playerSprite = host.fight().isDuel() ? registry.sprite(combat.player().spriteName)
                                             : host.petSprite();
    v.enemySprite = registry.sprite(combat.enemy().spriteName);
    v.sides.localIsEnemySide = host.linkPlay().localIsEnemySide();
    if (host.fight().petVersusPet()) v.sides.rivalLabel = "RIVAL";
    v.sides.canRun = !host.fight().petVersusPet();
    v.beat = host.screenBeat();
    v.animBeat = animBeat_;
    v.hitBeat = host.fight().hitBeat;
    v.statPage = statsPage_;
    v.scene = host.stageScene();

    // One mask marks the KIT page and picks the dissolve, so the two agree on what was won.
    v.prizes.mask = host.rivalTeachableMoveMask();
    if (host.combatOutroEligible()) {
        v.outro.kind = v.prizes.mask != 0 ? CombatOutro::Kind::Absorb : CombatOutro::Kind::Shred;
        v.outro.beat = host.fxBeat();
    }
    v.camo.level = camo_.level;
    if (camo_.worn) v.camo.ramp = camoRampFrom(*camo_.worn);
    if (camo_.leaving) v.camo.leaving = camoRampFrom(*camo_.leaving);
    // An area guardian has no sheet: it is the flock the pet spoke to.
    SwarmView flock;
    if (combat.enemy().isSwarm) {
        flock = swarmViewOf(host.shiboleetMeeting().flock);
        v.rivalSwarm = &flock;
    }
    drawCombat(fb, combat, v);
}

}  // namespace mal
