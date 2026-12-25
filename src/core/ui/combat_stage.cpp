#include "core/ui/combat_stage.h"

#include <algorithm>

#include "core/render/canvas.h"
#include "core/render/sprite.h"
#include "core/ui/combat_frame.h"

namespace mal {

namespace {

// The cap on the clash lane. The lane is where a fight HAPPENS (the strike mark, the ground a
// lunge closes and a recoil gives up), so it takes the room the two bodies leave rather than
// a token gap. Two Process-stage creatures are 54px of the stage's 220; spending the other
// 166 on margin would huddle them mid-screen. What is left after the cap goes to the margins,
// so a pair is centred.
constexpr int kLaneMax = 84;

// A fighter with no sprite holds a standard cell, so the stage keeps its shape rather than
// collapsing around whichever side has art.
int seatWidth(const SpriteData* s) {
    return s ? spriteContentX1(*s) - spriteContentX0(*s) : kSwarmSeatW;
}

}  // namespace

// The seating rule and why it is this one are on the declaration.
CombatStage combatStage(const SpriteData* localSprite, const SpriteData* rivalSprite) {
    CombatStage st;
    st.localW = seatWidth(localSprite);
    st.rivalW = seatWidth(rivalSprite);
    const int bodies = st.localW + st.rivalW;
    st.laneW = std::min(kLaneMax, kActiveW - 2 * kStageEdge - bodies);
    st.localX = (kActiveW - bodies - st.laneW) / 2;
    st.laneX = st.localX + st.localW;
    st.rivalX = st.laneX + st.laneW;
    return st;
}

// What is held and what is not are on the declaration.
int heldOnStage(int motion, int bandX, int bandW, int outward) {
    if (motion * outward <= 0) return motion;             // inward: the lane holds it
    return outward < 0 ? std::max(motion, -bandX)
                       : std::min(motion, kActiveW - (bandX + bandW));
}

SeatBand bandOf(const CombatStage& stage, StageSeat seat) {
    return seat == StageSeat::Local ? SeatBand{stage.localX, stage.localW, Facing::Right}
                                    : SeatBand{stage.rivalX, stage.rivalW, Facing::Left};
}

// Both combatants (reused SPR_PET_* idle frames) and everything seated around them. The
// LOCAL pet holds the LEFT seat and its rival the RIGHT, so a fight reads left-to-right as
// "mine, then theirs". A seat also states which way its occupant LOOKS, and a sheet drawn
// the other way is mirrored into it (drawFighter). Bottom-anchored on the shelf; a taller
// sprite extends upward rather than clipping.
void drawStage(Framebuffer& fb, const CombatFrame& f) {
    const StageCues cues = stageCues(f);
    drawFighters(fb, f, cues);
    drawReplicaRow(fb, f, cues, StageSeat::Rival);
    drawReplicaRow(fb, f, cues, StageSeat::Local);
    drawStatusStrip(fb, combatStatusStrip(f.pl, StripBrace::Shown),
                    bandOf(f.stage, StageSeat::Local), f.v.animBeat);
    drawStatusStrip(fb, combatStatusStrip(f.en, StripBrace::Hidden),
                    bandOf(f.stage, StageSeat::Rival), f.v.animBeat);
    drawStageMarks(fb, f, cues);
    drawDamagePopup(fb, f, cues);
}

}  // namespace mal
