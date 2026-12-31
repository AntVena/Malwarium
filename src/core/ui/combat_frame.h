// combat_frame.h: one frame of the fight as the fight screen's own parts pass it between
// them. Only core/ui/combat_*.cpp includes this; everyone else draws a fight through
// core/ui/combat_screen.h.
#pragma once

#include <algorithm>
#include <cstdint>

#include "core/model/combat.h"
#include "core/render/absorb.h"
#include "core/render/palette.h"
#include "core/render/sprite.h"
#include "core/ui/combat_readout.h"
#include "core/ui/combat_screen.h"

namespace mal {

// Which end of the stage a fighter holds. The local pet stands left and looks right; its
// rival stands right and looks back at it.
enum class StageSeat : uint8_t { Local, Rival };

struct SeatBand {
    int x, w;
    Facing looks;
    int midX() const { return x + w / 2; }
};
SeatBand bandOf(const CombatStage& stage, StageSeat seat);

// Which way a blow by the fighter in `seat` travels: at the other one.
inline int strikeDir(StageSeat seat) { return seat == StageSeat::Local ? +1 : -1; }

// One frame of the fight, from the LOCAL operator's seat. LOCAL and RIVAL are ROLES and not
// Combat's player/enemy slots: the local pet has the bottom gauge and the left-hand seat in every
// fight. In a duel the guest holds Combat's enemy_ slot (core/model/pvp_battle.h), so the two are
// swapped for DISPLAY only: mirroring the fight itself would desync the devices.
struct CombatFrame {
    const Combat& combat;
    const CombatView& v;
    bool flip;
    const Combatant& en;   // the rival
    const Combatant& pl;   // the local pet
    const SpriteData* rivalSprite;
    const SpriteData* localSprite;
    // "did the LOCAL combatant land the last hit": the local frame of reference for the
    // damage popup and the impact nudge, both of which follow the target.
    bool lastByLocal;
    // Who acts next, rebound the same way. Only meaningful while the fight is running: a
    // settled fight has no next turn, and a tick still pointing at somebody would read as
    // one more exchange coming.
    bool ongoing;
    bool localTurnNext;
    // Bands and lane come from combatStage(); combat_stage.h has why the lane is reserved
    // first.
    CombatStage stage;

    const Combatant& at(StageSeat seat) const { return seat == StageSeat::Local ? pl : en; }
    const SpriteData* spriteAt(StageSeat seat) const {
        return seat == StageSeat::Local ? localSprite : rivalSprite;
    }
    // Whose exchange the last one was, and who took it.
    StageSeat actor() const { return lastByLocal ? StageSeat::Local : StageSeat::Rival; }
    StageSeat target() const { return lastByLocal ? StageSeat::Rival : StageSeat::Local; }
    // What the last exchange dealt this seat: a side can pay for its own turn too (Backlash).
    int damageTo(StageSeat seat) const {
        return seat == target() ? combat.lastDamage() : combat.lastBacklash().cost;
    }
};

CombatFrame combatFrame(const Combat& combat, const CombatView& v);

// How many anim-ticks a swing lasts, for the mark and for the bodies' lunge under it.
constexpr int kAttackHopPeriod = 4;

// How many a landed hit's flash and recoil last, and a lost copy's dissolve with them.
constexpr int kImpactPeriod = 4;

// What the last exchange does to one body on the stage this beat.
struct SeatCues {
    int hitBeat = -1;    // beats since the hit that just landed on it, -1 for none
    FighterAct act = FighterAct::Idle;
    uint8_t windup = 0, impact = 0;
    int motion = 0;      // its whole offset from its seat
    int workedUp = -1;   // beats since its ransom or its first Chimera, -1 for none

    // Wind-up charges toward WARN and impact snaps toward INK: the two cues differ in
    // ramp direction AND in hue, and the pair that is live wins on magnitude alone.
    SpriteFlash flash() const {
        return {palColor(impact >= windup ? Pal::INK : Pal::WARN), std::max(windup, impact)};
    }
};

struct StageCues {
    SeatCues local, rival;
    // The beaten rival's outro takes its seat when one is running. See CombatOutro
    // (combat_screen.h) for why the two dissolves mean different things.
    AbsorbPhase outroPhase;
    bool absorbing;

    const SeatCues& at(StageSeat seat) const {
        return seat == StageSeat::Local ? local : rival;
    }
};

StageCues stageCues(const CombatFrame& f);

// How far the damage popup has floated `hitBeat` ticks after the hit, or -1 once it is spent.
int damagePopRise(int hitBeat);

// The band between the rival's gauge and the pet's: both fighters and everything on them.
void drawStage(Framebuffer& fb, const CombatFrame& f);
// Its parts, in the order it lays them down.
void drawFighters(Framebuffer& fb, const CombatFrame& f, const StageCues& cues);
void drawReplicaRow(Framebuffer& fb, const CombatFrame& f, const StageCues& cues,
                    StageSeat seat);
void drawStatusStrip(Framebuffer& fb, const CombatStatusStrip& st, const SeatBand& band,
                     int animBeat);
void drawStageMarks(Framebuffer& fb, const CombatFrame& f, const StageCues& cues);
void drawDamagePopup(Framebuffer& fb, const CombatFrame& f, const StageCues& cues);

// The two boxes laid over it, of which at most one is up.
void drawExploitPicker(Framebuffer& fb, const Combat& combat, int beat);
void drawStatPanel(Framebuffer& fb, const CombatFrame& f);

} // namespace mal
