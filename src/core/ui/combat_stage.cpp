#include "core/ui/combat_stage.h"

#include <algorithm>

#include "core/render/canvas.h"
#include "core/render/sprite.h"
#include "core/ui/combat_frame.h"

namespace mal {

namespace {

// The cap on the clash lane, where a fight HAPPENS. It takes the room the two bodies leave, up to
// this, and the rest goes to the margins, so a pair is centred.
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

// Both combatants and everything seated around them. The LOCAL pet holds the LEFT seat, so a fight
// reads "mine, then theirs", and a sheet drawn facing the other way is mirrored (drawFighter).
// Bottom-anchored, so a taller sprite extends upward.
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
