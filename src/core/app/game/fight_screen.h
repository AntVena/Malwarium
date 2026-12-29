// fight_screen.h: the Combat screen (Nav::Combat) over a Fight run (core/model/fight.h). Holds the
// stats panel's page and the stage's own motion, the sprite clock and the FX_CAMO disguise, which
// spans every round of a gauntlet and clears when the screen closes.
#pragma once

#include <cstdint>

#include "core/app/game/screen_host.h"
#include "core/audio/sound.h"
#include "core/device/platform.h"
#include "core/model/fight.h"
#include "core/render/camo.h"   // CamoTarget
#include "core/render/scene_id.h"

namespace mal {

class Framebuffer;
class LinkPlay;
struct ShiboleetMeeting;

// What the Combat screen needs from the game. Game implements it; a test can too.
class FightScreenHost : public virtual ScreenHost {
public:
    virtual const Fight& fight() const = 0;
    // The run the screen drives: its Exploit picker, its flee, its hit clock.
    virtual Fight& liveFight() = 0;
    virtual const LinkPlay& linkPlay() const = 0;   // the duel being fought, if it is one
    // Whether the beaten rival dissolves, and which of its moves it could teach.
    virtual bool combatOutroEligible() const = 0;
    virtual uint32_t rivalTeachableMoveMask() const = 0;
    virtual SceneId stageScene() const = 0;
    // An area guardian's body is the meeting's flock, drawn in the rival's seat and
    // stepped on the stage clock.
    virtual const ShiboleetMeeting& shiboleetMeeting() const = 0;
    virtual void stepGuardianFlock() = 0;

    virtual void openExploitPicker() = 0;            // A+C: the moves, items and crew row
    virtual void consumeCombatItem(const char* id) = 0;
    // A walk's fight, which nobody is watching swing by swing.
    virtual bool exploreFightLive() const = 0;
    virtual bool verdictHandsOff() const = 0;        // its verdict closes by itself
    virtual void finishCombat() = 0;                 // the verdict has been read

protected:
    ~FightScreenHost() = default;
};

class FightScreen {
public:
    void onButton(FightScreenHost& host, const ButtonEvent& ev);
    void draw(Framebuffer& fb, const FightScreenHost& host) const;
    // One heartbeat: the fight plays itself a turn at a time, then holds its verdict.
    void beat(FightScreenHost& host);
    // One stage tick at `nowMs`: steps the sprite motion, the hit clock, the guardian's
    // swarm and the camo every kCombatAnimMs. True when it stepped.
    bool tick(FightScreenHost& host, uint32_t nowMs);
    // The screen is not up: prime the clock to `nowMs`, so arriving never bursts to
    // catch up, and drop the disguise, so every fight opens bare.
    void closed(uint32_t nowMs);
    // Every fight opens with the stats panel shut.
    void shutPanel() { statsPage_ = 0; }

    int statsPage() const { return statsPage_; }

private:
    void playTurnSound(FightScreenHost& host) const;
    void endIntro(FightScreenHost& host);
    void drawIntro(Framebuffer& fb, const FightScreenHost& host) const;
    void stepCamo(const FightScreenHost& host);

    // Which page of the mid-combat panel is showing: 0 closed, else 1..kCombatStatPages
    // (core/ui/combat_screen.h). B CYCLES it: the panel grew a second page when opponents
    // started arriving with real loadouts, and a second key to reach it would have had
    // to come out of the three combat already spends.
    int statsPage_ = 0;
    // Sprite motion runs on its own faster clock (kCombatAnimMs) instead of the shared
    // heartbeat, so a feeding-frenzy streak's accelerated turns still show real motion.
    int animBeat_ = 0;
    uint32_t lastAnimMs_ = 0;
    // Whose colours the pet is wearing (FX_CAMO), by the art they are sampled from.
    struct Disguise {
        const SpriteData* worn = nullptr;
        const SpriteData* leaving = nullptr;   // what a swap from one to another came off
        uint8_t level = 0;
    } camo_;
};

}  // namespace mal
