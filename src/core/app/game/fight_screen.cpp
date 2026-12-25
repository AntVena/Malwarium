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

// --- Input -------------------------------------------------------------------

namespace {

// Standard A/B/C inside the Exploit picker.
void onExploitPicker(FightScreenHost& host, Combat& combat, Button button) {
    if (button == Button::A) combat.picker().next();
    else if (button == Button::B) {
        // B descends at the band level and commits inside a band, so each level
        // gives B one meaning. A picker holding a single band never has a level
        // to descend, so B commits there.
        if (combat.picker().enterBand()) return;
        if (!combat.commitPick()) return;
        host.playSound(Sound::ExploitFire);
        // If a USE-ITEM was committed, Combat has already patched Health; the
        // Game now consumes the stack + applies the item's out-of-combat effect.
        if (const char* id = combat.takeCommittedItem()) host.consumeCombatItem(id);
    } else if (button == Button::C) {
        // C is Cancel at both levels; what it cancels is the band you opened,
        // and then the picker.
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
    // Once resolved, the result beat waits for B/C to return to the caller.
    if (fight.over()) {
        if (ev.button == Button::B || ev.button == Button::C) host.finishCombat();
        return;
    }
    // A linked duel is running the SAME fight on two devices with no turn-by-turn
    // traffic (link_play.h), so anything that pauses or ends this copy of it would
    // desync the pair: the Exploit picker stops the clock for a human, and fleeing ends
    // a fight the opponent is still playing. Both are inert for the duration.
    // beginPvpBattle grants zero Exploit uses, and this blocks the input side.
    const bool duel = host.fight().isDuel();

    // A+C opens the Exploit picker: the chord arrives here because
    // onButton bypasses its early-out in the combat state. The picker lists the
    // pet's moves, any combat-usable items from the live inventory, and (while the
    // player belongs to one) their crew's signature Exploit (game_crew.cpp).
    if (ev.chordAC) {
        if (!duel) host.openExploitPicker();
        return;
    }
    if (combat.picker().isOpen()) {
        onExploitPicker(host, combat, ev.button);
        return;
    }
    // B CYCLES the stat panel: closed -> VS -> KIT -> closed (combat_screen.h). A
    // live readout that does NOT pause the fight, so paging through it costs turns and
    // is a real decision rather than a free look.
    if (ev.button == Button::B) {
        statsPage_ = (statsPage_ + 1) % (kCombatStatPages + 1);
        return;
    }
    // Auto-play: A fast-forwards the current beat, C flees / quits. A fast-forward is
    // safe in a duel (it only advances THIS screen's playback of an already-decided
    // fight), but fleeing is not, nor is it from an arena bout, whose way out is the
    // bracket screen before a match starts (Fight::petVersusPet).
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

// --- The fight's own pace --------------------------------------------------------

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
    // The verdict banner waits for the beaten rival's dissolve, which has its space, so its
    // hold does too.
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
    // A cue every turn would only be noise from a device sitting in a pocket. The start and
    // the KO still sound.
    if (host.exploreFightLive()) return;
    if (c.lastWasStunned()) host.playSound(Sound::Stunned);
    // Only a swing gets a hit cue: the passive ticks and wind-ups would make every turn
    // beep, and a shielded or ransomed swing that moved no Health reads as a block.
    else if (!c.lastWasStrike()) return;
    else if (c.lastDamage() == 0 || c.lastRansomed()) host.playSound(Sound::Blocked);
    else host.playSound(c.lastByPlayer() ? Sound::HitDealt : Sound::HitTaken);
}

// --- The stage clock -----------------------------------------------------------

void FightScreen::closed(uint32_t nowMs) {
    lastAnimMs_ = nowMs;
    // Off the fight, off the disguise: every fight opens bare.
    camoLevel_ = 0;
    camoWorn_ = nullptr;
    camoLeaving_ = nullptr;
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
    // A guardian's SWARM is a fighter, so it moves on the clock the fighters move on
    // rather than on the dissolve's: the stage is an ~8fps screen, and a body stepping
    // four times faster than the creature beside it would read as two screens composited
    // together. The mood is a health band (Game::guardianFlockMood), so the flock visibly
    // comes apart as it loses.
    if (host.fight().combat.enemy().isSwarm) host.stepGuardianFlock();
    stepCamo(host);
    return true;
}

// FX_CAMO. Whose colours the pet is in is read fresh every tick rather than latched at
// the swing: a borrowed move is still the pet's last cast while the rival takes its turn,
// so the colours hold until the pet itself casts something else. A beat driving this
// instead would hand the change to whichever fighter swung last, and a counter-attack
// would strip it.
//
// Both seats are passed, because the question is about the PAIR: which source a cast
// names depends on what the fighter opposite is carrying (camoTarget). Only the target is
// resolved here. Turning it into tones ranks a sprite's colours, which the draw does once
// per repaint.
void FightScreen::stepCamo(const FightScreenHost& host) {
    const Combat& combat = host.fight().combat;
    const bool flip = host.linkPlay().localIsEnemySide();
    const Combatant& self = flip ? combat.enemy() : combat.player();
    const Combatant& rival = flip ? combat.player() : combat.enemy();
    const SpriteData* wear =
        camoTargetSprite(host.content(), camoTarget(self, rival), rival.spriteName, self.stage);
    // Trading one borrowed palette for ANOTHER restarts the scatter with the old one held
    // behind it (draw passes it as camo.h's `from`), so the change reads as one disguise
    // dissolving into the next. Gated on the art: consecutive casts that name the same
    // creature (the fighter opposite, or its line) keep one disguise, and re-running the
    // dissolve into the same colour would flicker the pet. Only while it is actually
    // wearing something, too: from bare there is nothing to dissolve out of and the level
    // simply rises.
    if (wear && wear != camoWorn_ && camoLevel_ > 0) {
        camoLeaving_ = camoWorn_;
        camoLevel_ = 0;
    }
    if (wear) camoWorn_ = wear;
    camoLevel_ = camoAdvance(camoLevel_, wear != nullptr);
    // The palette being left is only true mid-dissolve. Once the front is past every
    // pixel, or the pet is returning to its own colours, what the unflipped pixels wear
    // is the creature itself.
    if (!wear || camoLevel_ == 255) camoLeaving_ = nullptr;
}

// --- Draw ----------------------------------------------------------------------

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
    // In a duel BOTH combatants are remote-describable pets, so the player-side sprite
    // comes from the fight: on a guest's screen the player_ slot holds the HOST's
    // creature (core/model/pvp_battle.h).
    const bool duel = host.fight().isDuel();
    const SpriteData* ps = duel ? registry.sprite(combat.player().spriteName)
                                : host.petSprite();
    const SpriteData* es = registry.sprite(combat.enemy().spriteName);

    // Both duellists read their own pet in the left seat on the zoned gauge, like every
    // other fight: `localIsEnemySide` tells the screen to swap the roles for the guest,
    // whose pet occupies Combat's enemy_ slot. Display only: mirroring the fight itself
    // would desync the two devices.
    CombatSides sides;
    if (duel) {
        sides.localLabel = "YOU";
        sides.localIsEnemySide = host.linkPlay().localIsEnemySide();
    }
    if (host.fight().petVersusPet()) sides.rivalLabel = "RIVAL";
    sides.canRun = !host.fight().petVersusPet();

    // The beaten rival's outro, over the beats finishCombat() holds the result for.
    // WHICH fights get one is combatOutroEligible(): shared with the tick, which has
    // to hold the auto-dismiss back for the same fights. This side only picks which of
    // the two dissolves plays.
    const uint32_t teachable = host.rivalTeachableMoveMask();
    CombatOutro outro;
    if (host.combatOutroEligible()) {
        outro.kind = teachable != 0 ? CombatOutro::Kind::Absorb : CombatOutro::Kind::Shred;
        outro.beat = host.fxBeat();
    }
    // What the KIT page marks as worth winning: the same mask the outro's dissolve
    // decides from, so the panel and the fight's last beat agree.
    RivalPrizes prizes;
    prizes.mask = teachable;
    // What the pet is currently wearing (FX_CAMO). The level and both sprites are standing
    // state the tick maintains; this draw only ranks each one's colours into a ladder.
    CombatCamo camo;
    camo.level = camoLevel_;
    camo.ramp = camoWorn_ ? camoRampFrom(*camoWorn_) : CamoRamp{};
    camo.leaving = camoLeaving_ ? camoRampFrom(*camoLeaving_) : CamoRamp{};
    // A rival with no sheet that is nonetheless a creature: the area guardian, drawn as
    // its flock into the seat the stage reserved (FX_SWARM). The same body the pet
    // spoke to on the hail, moved into the fighter's cell when the fight opened.
    SwarmView rivalSwarm;
    const bool swarmRival = combat.enemy().isSwarm && !sides.localIsEnemySide;
    if (swarmRival) rivalSwarm = swarmViewOf(host.shiboleetMeeting().flock);
    CombatView v;
    v.content = &host.content();
    v.playerSprite = ps;
    v.enemySprite = es;
    v.beat = host.screenBeat();
    v.animBeat = animBeat_;
    v.hitBeat = host.fight().hitBeat;
    v.statPage = statsPage_;
    v.sides = sides;
    v.outro = outro;
    v.prizes = prizes;
    v.camo = camo;
    v.scene = host.stageScene();
    v.rivalSwarm = swarmRival ? &rivalSwarm : nullptr;
    drawCombat(fb, combat, v);
}

}  // namespace mal
