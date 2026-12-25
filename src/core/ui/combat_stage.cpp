#include "core/ui/combat_stage.h"

#include <algorithm>
#include <cstdio>
#include <cstring>

#include "core/render/absorb.h"
#include "core/render/camo.h"
#include "core/render/canvas.h"
#include "core/render/font.h"
#include "core/render/framebuffer.h"
#include "core/render/glitch.h"
#include "core/render/shred.h"
#include "core/ui/combat_frame.h"
#include "core/ui/theme.h"
#include "core/ui/worm_replicas.h"
#include "generated/assets.h"

namespace mal {

namespace {

// The outer inset a fighter is seated against before it is allowed to crop, and the cap on
// the clash lane. The lane is where a fight HAPPENS (the strike mark, the ground a lunge
// closes and a recoil gives up), so it takes the room the two bodies leave rather than a
// token gap, and the cap is generous because at 1/1 there is room to be. Two Process-stage
// creatures are 54px of the stage's 220; spending the other 166 on margin would huddle them
// mid-screen. What is left after the cap goes to the margins, so a pair is centred.
constexpr int kStageEdge = 2, kLaneMax = 84;

// The floor under it: the strike mark is drawn at its authored size, so a lane narrower
// than the mark has nowhere to travel and the blow stops saying which way it is going.
// UI art is cut at active resolution and shrinking it would resample the one thing on
// the stage that is a pure silhouette, so the LANE yields to the mark rather than the
// other way round. It is also exactly what the two widest creatures in the game leave
// between them (96 + 96 + 28 = 220), so the floor and the crop meet without overlapping.
inline int laneFloor() { return ASSET_UI_STRIKE_COMMON.frameW; }

// Where a sheet column lands in active px under the creature upscale, as the BLITTER
// puts it: the first destination column whose source sample has reached `x`. Seating
// works in these, not in a plain x*num/den, because two independently truncated
// endpoints can bracket a band one pixel wider than the band itself, and one stray
// column is enough to put a creature inside the lane that exists to keep it out.
constexpr int scaleUp(int x, int num, int den) {
    return (x * num + den - 1) / den;
}

// The seat a fighter with no sprite holds: one standard pet cell (the 56x48 logical
// creature cell), so the stage keeps its shape rather than collapsing around whichever
// side has art.
int seatWidth(const SpriteData* s, int num, int den) {
    // The sheetless seat is kSwarmSeatW (combat_stage.h) rather than a constant of its
    // own, because a guardian's flock is reset into exactly this box: two numbers here
    // would be a swarm drawn at a width the stage never reserved.
    if (!s) return scaleUp(kSwarmSeatW, num, den);
    return scaleUp(spriteContentX1(*s), num, den) -
           scaleUp(spriteContentX0(*s), num, den);
}

}  // namespace

// The seating rule and why it is this one are on the declaration.
CombatStage combatStage(const SpriteData* localSprite, const SpriteData* rivalSprite) {
    const int wL = seatWidth(localSprite, kCombatStageNum, kCombatStageDen);
    const int wR = seatWidth(rivalSprite, kCombatStageNum, kCombatStageDen);
    // The lane takes whatever the two fighters leave, held between its bounds.
    const int laneMin = laneFloor();
    int lane = kActiveW - 2 * kStageEdge - wL - wR;
    lane = std::max(laneMin, std::min(kLaneMax, lane));

    // How much of each fighter stays on canvas. A pair that fits keeps all of both. A
    // pair that doesn't shares the room by HALVES, not evenly: a fighter narrower than
    // its half is never cropped, and the slack it doesn't want goes to the one that
    // does. Splitting the deficit evenly instead would shave pixels off a Process-stage
    // creature for the crime of being matched against a Daemon: the loss belongs to
    // whichever fighter is over its share, and only to it.
    const int avail = kActiveW - 2 * kStageEdge - lane;
    int aL = wL, aR = wR;
    if (wL + wR > avail) {
        const int half = avail / 2;
        if (wL <= half)      { aR = avail - wL; }
        else if (wR <= half) { aL = avail - wR; }
        else                 { aL = half; aR = avail - half; }
    }
    // The VISIBLE group is what gets centred, so a lopsided pair still sits square on
    // the stage. Each fighter then keeps its whole band and runs its surplus off its own
    // outer edge, where the framebuffer drops it.
    const int x0 = (kActiveW - (aL + lane + aR)) / 2;
    CombatStage st;
    st.localW = wL;             st.localX = x0 + aL - wL;
    st.laneX = x0 + aL;         st.laneW = lane;
    st.rivalX = st.laneX + lane; st.rivalW = wR;
    st.num = kCombatStageNum;         st.den = kCombatStageDen;
    return st;
}

// What is held and what is not are on the declaration.
int heldOnStage(int motion, int bandX, int bandW, int outward) {
    if (motion * outward <= 0) return motion;             // inward: the lane holds it
    const int room =
        std::max(0, outward < 0 ? bandX : kActiveW - (bandX + bandW));
    return outward < 0 ? std::max(motion, -room) : std::min(motion, room);
}

SeatBand bandOf(const CombatStage& stage, StageSeat seat) {
    return seat == StageSeat::Local ? SeatBand{stage.localX, stage.localW, Facing::Right}
                                    : SeatBand{stage.rivalX, stage.rivalW, Facing::Left};
}

namespace {

// A sheet seated so its drawing starts at the seat's band, bottom-anchored on the shelf.
// The FRAME is placed from there, so a sprite padded inside its cell hangs its padding
// outside the band.
//
// The sheet's declared Facing (core/render/sprite.h) decides whether looking the seat's way
// costs a mirror. A sheet with no declared facing (the three-quarter pose most of the roster
// is drawn in) is never turned. Seating reads the MIRRORED content band, or a creature
// padded to one side of its cell would step that padding's width off its seat the moment
// it turns.
PlacedSprite seated(const SpriteData& s, const CombatStage& stage, StageSeat seat) {
    const SeatBand band = bandOf(stage, seat);
    const Mirror mirror = spriteMirrorToFace(s, band.looks);
    const int x = band.x - scaleUp(spriteContentX0(s, mirror), stage.num, stage.den);
    return {s, 0, x, kCombatSpriteShelf - s.h * stage.num / stage.den, stage.num, stage.den, 0,
            mirror};
}

// How one fighter stands this beat, over whatever its sheet draws.
struct FighterLook {
    int animBeat = 0;
    SpriteFlash flash;
    int xNudge = 0;
    const AnimClip* pose = nullptr;
    bool glitch = false;
};

void drawFighter(Framebuffer& fb, const PlacedSprite& seat, const FighterLook& look,
                 const CamoWear* camo = nullptr) {
    PlacedSprite at = seat;
    at.x += look.xNudge;
    // An authored pose plays its own sheet row in order; without one the breathe
    // heuristic runs on row 0, which is the whole of a single-row sheet.
    at.row = look.pose ? look.pose->row : 0;
    at.frame = look.pose ? look.pose->frameAt(look.animBeat) : idleFrame(at.s, look.animBeat);
    // The camouflage is what colour the creature IS while it wears it, so the flash goes
    // OVER it rather than instead of it: a fighter struck mid-disguise flashes in the
    // borrowed colours, and a hit stays legible on a disguised fighter without reading as
    // stripping the disguise off.
    if (camo && camo->level > 0 && !camo->ramp.empty())
        drawSpriteCamo(fb, at, *camo, look.flash);
    else if (look.flash.amt > 0)
        drawSpriteFlash(fb, at, look.flash);
    // A wild malbeast tears in short bursts (glitchBurst) and draws clean between them; the
    // hit flash wins over both so an impact still reads. Inside a burst the tear re-rolls on
    // every beat (one of the shader's eight clock states each), so it flickers rather than
    // freezing in one shape.
    else if (look.glitch && glitchBurst(look.animBeat))
        drawSpriteGlitch(fb, at, palColor(Pal::INK), palColor(Pal::HOT),
                         static_cast<uint8_t>(look.animBeat * 32));
    else
        drawSpriteUpscaled(fb, at);
}

// Does this fighter wear FX_GLITCH? The malbeasts do. The wilds (SPR_MALBEAST_) and the
// bosses drawn in their style (SPR_BOSS_): a sprite-named enemy spec with no creature row.
// The Sim dummy and an undrawn boss borrow other sheets and stay clean.
bool wearsGlitch(const Combatant& c) {
    return !c.creature && c.spriteName &&
           (std::strncmp(c.spriteName, "SPR_MALBEAST_", 13) == 0 ||
            std::strncmp(c.spriteName, "SPR_BOSS_", 9) == 0);
}

// WORKED UP: a ransomer that has just seized a move goes to silhouette, then flares white
// and green as it swells to twice its size over one turn. Drawn as a flat outline, so the
// upscale has no detail to lose. Anchored on its feet at the middle of its own band, and
// held on canvas as it grows.
constexpr int kWorkedUpPeriod = 6;

bool workedUp(int beat) { return beat >= 0 && beat < kWorkedUpPeriod; }

void drawWorkedUp(Framebuffer& fb, const SpriteData& s, const CombatStage& stage,
                  StageSeat seat, int beat) {
    const SeatBand band = bandOf(stage, seat);
    const Mirror mirror = spriteMirrorToFace(s, band.looks);
    const int grow = kWorkedUpPeriod - 1;
    const int n = stage.num * (grow + beat), d = stage.den * grow;
    const int w = seatWidth(&s, n, d);
    const int contentX = std::max(kStageEdge, std::min(kActiveW - kStageEdge - w,
                                                       band.midX() - w / 2));
    const int x = contentX - scaleUp(spriteContentX0(s, mirror), n, d);
    const int y = kCombatSpriteShelf - s.h * n / d;
    const Pal tone = beat == 0       ? Pal::INK_DIM
                     : (beat % 2 != 0) ? Pal::DECRYPTION_WHITE
                                       : Pal::DECRYPTION_GREEN;
    drawSpriteFlash(fb, {s, 0, x, y, n, d, 0, mirror}, {palColor(tone), 255});
}

// The wind-up's countable half: a segment meter over the head of the charging fighter,
// with a caret under it pointing at its owner. One cell per turn of the move's whole
// wind-up (MoveDef::channelTurns), lit down to the turns still to run, so the meter says
// how long the charge IS as well as how much is left. Both fighters get one, from the same
// code. Over the head rather than at the feet because the shelf is already spoken for (a
// Worm's replica board stands on it) and an oversized cell's outer flank can crop.
constexpr int kWindupSeg = 7, kWindupSegH = 8, kWindupCaret = 4;
void drawWindupMark(Framebuffer& fb, int midX, int headY, int turnsLeft, int turnsTotal) {
    const int n = std::max(turnsLeft, std::max(1, turnsTotal));
    const int w = n * kWindupSeg + 2;
    // Held inside the canvas and under the chrome: a cropping Daemon's midpoint can sit
    // past either screen edge, and a tall one's head can rise past the header. A marker
    // that says "this one" has to be on screen, and clear of the rows above, to say it.
    const int x = std::max(kMargin, std::min(kActiveW - kMargin - w, midX - w / 2));
    const int y = std::max(kHeaderRule + 22, headY - kWindupSegH - kWindupCaret - 2);
    fb.fillRect(x, y, w, kWindupSegH, palColor(Pal::INK_DIM));
    for (int i = 0; i < n; ++i)
        fb.fillRect(x + 1 + i * kWindupSeg, y + 1, kWindupSeg - 1, kWindupSegH - 2,
                    palColor(i < turnsLeft ? Pal::WARN : Pal::TRACK));
    for (int i = 0; i < kWindupCaret; ++i)
        fb.fillRect(x + w / 2 - kWindupCaret + i, y + kWindupSegH + i,
                    2 * (kWindupCaret - i) - 1, 1, palColor(Pal::WARN));
}

// The strike mark: WHO is hitting WHOM, WITH WHAT, drawn in the clash lane for the swing
// window. It TRAVELS in the direction of the blow, fading as it goes, and is mirrored for
// a blow going left (SpriteData::facing) so a frozen frame answers "which way" too.
//
// WHAT is the source of the cast (its line, or the common pool), and each source owns a
// PAIR, walked on the fight's swing count (strikeMark, combat_cues.h): one mark per
// source reads as wallpaper within a few turns. The art is tools/gen_fight_art.py.
//
// It cuts across torso height. Stated in LOGICAL rows off the shelf and scaled by the
// stage, so it keeps crossing the same part of the body at any scale.
constexpr int kStrikeLogicalY = 26;
constexpr int strikeY(int num, int den) {
    return kCombatSpriteShelf - kStrikeLogicalY * num / den;
}

void drawStrikeMark(Framebuffer& fb, const CombatStage& stage, int dir, int beat,
                    const StrikeMark& mark) {
    if (beat < 0 || beat >= kAttackHopPeriod) return;
    const SpriteData& s = *mark.sheet;
    const int travel = std::max(0, stage.laneW - s.frameW);
    const int from = dir > 0 ? stage.laneX : stage.laneX + travel;
    const int x = from + dir * travel * beat / (kAttackHopPeriod - 1);
    const uint8_t a =
        static_cast<uint8_t>(255 * (kAttackHopPeriod - beat) / kAttackHopPeriod);
    drawSpriteTinted(fb, {s, mark.variant % std::max(1, s.frames), x,
                          strikeY(stage.num, stage.den) - s.h / 2, 1, 1, /*row=*/0,
                          spriteMirrorToFace(s, dir > 0 ? Facing::Right : Facing::Left)},
                     palColor(Pal::INK), a);
}

// --- Worm replicas ------------------------------------------------------------------
// The replication board, drawn on the same shelf as its parent so a worm and its copies
// read as one force rather than as a pet with UI stuck to it. The glyphs, their frame
// pairs and how one is seated are in core/ui/worm_replicas.h, shared with the idle
// habitat, only the fight's own reading of them is below.

// How long a destroyed copy's dissolve plays, in anim-ticks: the impact punch's own window,
// so the pop and the recoil that caused it read as one beat.
constexpr int kReplicaDeathPeriod = kImpactPeriod;

// The rival's seat: its live sprite, its flock, or its outro dissolve, which IS the
// rival for those beats so nothing else has to know the fight ended.
void drawRivalSeat(Framebuffer& fb, const CombatFrame& f, const StageCues& c) {
    const CombatView& v = f.v;
    const CombatStage& stage = f.stage;
    const SpriteData* rivalSprite = f.rivalSprite;
    if (v.rivalSwarm && !rivalSprite) {
        // A rival with NO SHEET that is nonetheless a creature: an area guardian, drawn as
        // its flock into the seat the stage already reserved for it (FX_SWARM,
        // core/render/swarm.h). It takes the same outward nudge every struck fighter does,
        // so a blow moves the whole body: a creature that cannot be knocked back reads as
        // scenery rather than as the thing you are fighting.
        //
        // No sprite branch below can run for it, and none has to: the flock's own MOOD is
        // what a hit and a defeat look like here (Game::guardianFlockMood), which is why
        // there is nothing for the outro's dissolve to take apart.
        const SpriteFlash flash = c.rival.flash();
        drawSwarm(fb, *v.rivalSwarm,
                  {stage.rivalX + c.rival.motion, kCombatSpriteShelf - kSwarmSeatH, kSwarmSeatW,
                   kSwarmSeatH},
                  {flash.amt > 0 ? flash.color : palColor(Pal::ACCENT), palColor(Pal::INK_DIM)});
    } else if (v.outro.kind == CombatOutro::Kind::None && rivalSprite &&
               workedUp(c.rival.workedUp)) {
        drawWorkedUp(fb, *rivalSprite, stage, StageSeat::Rival, c.rival.workedUp);
    } else if (v.outro.kind == CombatOutro::Kind::None) {
        if (!rivalSprite) return;
        FighterLook look;
        look.animBeat = v.animBeat;
        look.flash = c.rival.flash();
        look.xNudge = c.rival.motion;
        look.pose = fightPose(f.en, c.rival.act, rivalSprite);
        look.glitch = wearsGlitch(f.en);
        drawFighter(fb, seated(*rivalSprite, stage, StageSeat::Rival), look);
    } else if (rivalSprite) {
        // Same turn the live draw above takes: a rival that spun round on the beat it
        // died would read as the outro doing it, not as the fight ending.
        const PlacedSprite rival = seated(*rivalSprite, stage, StageSeat::Rival);
        if (c.absorbing) {
            // Into the middle of the local pet's DRAWING, so it is eaten by the body
            // rather than by a corner of an empty cell.
            const int localH = (f.localSprite ? f.localSprite->h : 0) * stage.num / stage.den;
            drawAbsorb(fb, rival,
                       {bandOf(stage, StageSeat::Local).midX(),
                        kCombatSpriteShelf - localH + localH / 2, palColor(Pal::ACCENT),
                        c.outroPhase.progress, /*bite=*/255});
        } else {
            drawShred(fb, rival, palColor(Pal::INK), c.outroPhase.progress);
        }
    }
}

void drawLocalSeat(Framebuffer& fb, const CombatFrame& f, const StageCues& c) {
    const CombatView& v = f.v;
    const CombatStage& stage = f.stage;
    if (!f.localSprite) return;
    if (!c.absorbing && workedUp(c.local.workedUp)) {
        drawWorkedUp(fb, *f.localSprite, stage, StageSeat::Local, c.local.workedUp);
        return;
    }
    // FX_CAMO. A pet holding a move borrowed from another line wears the colours of
    // whoever that move belongs to for as long as it holds it. Both halves are the
    // caller's (CombatCamo) and read straight: the level rather than derived from any
    // beat on this screen, so nothing between the pet's own casts can move it, and the
    // palette rather than sampled here, because which sprite to sample is a question
    // about the fight (camoTarget) that only the caller can answer. The palette a swap is
    // leaving goes with it, so one borrowed set dissolves into the next instead of
    // detouring through the pet's own.
    const CamoWear camo{v.camo.ramp, v.camo.level, &v.camo.leaving};
    const SpriteFlash cue = c.local.flash();
    const bool eating = c.absorbing && c.outroPhase.flash >= cue.amt;
    FighterLook look;
    look.animBeat = v.animBeat;
    look.flash = eating ? SpriteFlash{palColor(Pal::ACCENT), c.outroPhase.flash} : cue;
    look.xNudge = c.local.motion;
    look.pose = fightPose(f.pl, c.local.act, f.localSprite);
    look.glitch = wearsGlitch(f.pl);
    drawFighter(fb, seated(*f.localSprite, stage, StageSeat::Local), look, &camo);
}

// The slot pitch is cut from the PARENT'S OWN WIDTH, so a full board occupies the ground
// its parent stands on instead of sprawling off the back of it. A fixed pitch cannot do
// this at any scale: the ratio does not move with it, so three copies at
// kReplicaSlotW step 90px back from a worm whose drawing is 56.
//
// Derived from the seat rather than the sprite, the seat being what the fighter visibly
// occupies. Floored so a very small parent still spreads its copies far enough to be
// counted; drawReplicaRow's back-to-front order covers two ranks touching at that floor.
int replicaSpan(int bandW, const CombatStage& stage) {
    const int fitted = bandW / (kWormReplicaSlots + 1);
    const int floorPx = kReplicaSlotW * stage.num / stage.den / 2;
    return fitted > floorPx ? fitted : floorPx;
}

// One side's worm replicas, on its parent's shelf, plus the dissolve of a copy this turn
// destroyed. Drawn over both fighters so they read in front of the worm that made them.
// Nothing is drawn for any other line: wormReplicaCount is 0 and the row returns.
//
// The board stands BETWEEN its parent and the enemy, which is what a copy is for: slot 0 is
// the front rank, at the parent's own drawn edge facing the other fighter, and later copies
// fall in behind it. Anchoring at the front keeps the line stable: gaining or losing a copy
// changes the BACK rather than sliding every copy sideways. The side that just acted plays
// the chomp pair, so the whole board swings with its parent.
void drawReplicaRow(Framebuffer& fb, const CombatFrame& f, const StageCues& cues,
                    StageSeat seat) {
    const bool local = seat == StageSeat::Local;
    const Combatant& c = f.at(seat);
    // WormKill names its side in Combat's player_/enemy_ terms, so it is rebound to the
    // local/rival roles the same way everything else on this screen is.
    const WormKill& kill = f.combat.lastWormKill();
    const bool killOnLocal = kill.onPlayer != f.flip;
    const bool dying = kill.happened && killOnLocal == local && f.v.hitBeat >= 0 &&
                       f.v.hitBeat < kReplicaDeathPeriod;
    const int n = c.wormReplicaCount + (dying ? 1 : 0);
    if (n <= 0) return;
    const bool swings = cues.at(seat).act == FighterAct::Swing;
    const int base = swings ? kReplicaAttackFrame : kReplicaIdleFrame;
    const SeatBand band = bandOf(f.stage, seat);
    const int span = replicaSpan(band.w, f.stage);
    const int frontX = local ? band.x + band.w : band.x;
    const int stride = local ? -span : span;
    // Back to front, so the nearer rank overlaps the one behind it if the two ever meet.
    for (int i = n - 1; i >= 0; --i) {
        const int cx = frontX + stride * i + stride / 2;
        // The dissolve takes the slot BEHIND the live board rather than the slot its
        // copy actually held, which is unknowable, since the array packs the moment one
        // dies. It reads as the board having lost its last rank, which is the true part.
        const bool ghost = dying && i == n - 1;
        const bool defender = ghost ? kill.defender : c.wormReplicas[i].defender;
        const SpriteData& s = defender ? ASSET_SPR_WORM_REPLICA_DEFEND
                                       : ASSET_SPR_WORM_REPLICA_ATTACK;
        const int frame = (ghost ? kReplicaDeathFrame : base) + (f.v.animBeat & 1);
        drawReplica(fb, {s, frame, cx, kCombatSpriteShelf, f.stage.num, f.stage.den});
    }
}

// Which frame of a status glyph is up. A sheet with one cell holds still and one with
// more walks them, so giving a condition an animation is an art change and not a code
// change: the same bargain idleFrame makes for creatures (core/render/sprite.h). Halved
// off the anim beat because the strip sits under a fighter's feet: at the full rate a
// rocking skull competes with the fight it is describing.
int glyphFrame(const SpriteData& s, int animBeat) {
    return s.frames > 1 ? (animBeat / 2) % s.frames : 0;
}

// A fighter's STATUS STRIP, on the shelf under its feet: every condition it is under, as
// the same glyph the panel's VS grid names that row with, so the two say one thing in one
// vocabulary. This is what lets the panel leave out a drive, a trap pile or the worm
// copies: none of them is hidden, and a row spelling out what the screen is already
// showing is a row spent twice.
//
// Seated at the fighter's own band and clipped to it: a strip that ran past its owner's
// width would read as belonging to whoever it reached.
void drawStatusStrip(Framebuffer& fb, const CombatStatusStrip& st, const SeatBand& band,
                     int animBeat) {
    const int cell = kFontAdvance;
    int x = band.x < 0 ? 0 : band.x;                   // an oversized cell may crop
    const int right = band.x + band.w;
    for (int i = 0; i < st.n && x + cell <= right && x + cell <= kActiveW; ++i) {
        if (const SpriteData* g = combatVsGlyph(st.k[i]))
            drawSpriteTinted(fb, *g, glyphFrame(*g, animBeat), x, kCombatStatusY,
                             combatVsColor(st.k[i]));
        x += cell;
    }
}

// Seated off each sprite's own height, so a mark rides the head it belongs to rather than
// floating on a shared row a short creature never reaches.
int fighterHeadY(const SpriteData* s, const CombatStage& stage) {
    return s ? kCombatSpriteShelf - s->h * stage.num / stage.den : kCombatSpriteShelf;
}

// The move being charged is what says how LONG the wind-up is; a combatant mid-channel
// always has one, and a meter with no total falls back to the turns still to run.
int channelTurns(const Combatant& c) {
    const int i = c.channelMoveIdx;
    return (i >= 0 && i < static_cast<int>(c.moves.size()) && c.moves[i])
               ? c.moves[i]->channelTurns : 0;
}

void drawStageMarks(Framebuffer& fb, const CombatFrame& f, const StageCues& c) {
    const CombatStage& stage = f.stage;
    // The strike mark, in the lane the seating reserved for it: who is hitting whom, in
    // the direction the blow travels. Drawn over the replicas, since a copy taking the
    // hit is still that hit landing.
    if (c.at(f.actor()).act == FighterAct::Swing) {
        // The ACTOR decides WHICH mark (what was swung); the fight's swing count decides
        // which half of its pair, so this blow never repeats the one before it.
        const StrikeMark mark = strikeMark(*f.v.content, f.at(f.actor()),
                                           f.combat.strikeCount());
        drawStrikeMark(fb, stage, strikeDir(f.actor()), f.v.hitBeat, mark);
    }
    // The wind-up countdown, over whichever fighter is charging: the same marker on both
    // sides, so "a hit is being wound up, by that one, N turns out" reads without colour.
    for (const StageSeat seat : {StageSeat::Rival, StageSeat::Local}) {
        const Combatant& fighter = f.at(seat);
        if (fighter.channelMoveIdx >= 0)
            drawWindupMark(fb, bandOf(stage, seat).midX(), fighterHeadY(f.spriteAt(seat), stage),
                           fighter.channelLeft, channelTurns(fighter));
    }
}

// The damage popup, over whoever just took it. Floated off the TARGET's own head, on the
// same hit beat as the flash and the knock-back, so the three cues are one event and a
// glance answers which side is losing. A number right-aligned on the last-move line would
// sit in the same corner whoever was hit, and carry no answer to that.
//
// A ransomed hit landed in full but moved no Health (combat.h ransomPool), so it gets
// the word HELD and the pool's green rather than damage red: the tag, not the colour,
// is what makes the two readable apart in grayscale.
void drawDamagePopup(Framebuffer& fb, const CombatFrame& f, const StageCues& c) {
    const int popRise = damagePopRise(c.at(f.target()).hitBeat);
    if (popRise < 0) return;
    const SeatBand band = bandOf(f.stage, f.target());
    const bool held = f.combat.lastRansomed();
    char dmg[16];
    std::snprintf(dmg, sizeof(dmg), held ? "HELD %d" : "-%d", f.combat.lastDamage());
    const int w = textWidth(dmg);
    // Held inside the canvas, and clear of the chrome above: a cropping fighter's
    // midpoint can sit past a screen edge, and a tall one's head reaches the header.
    const int x = std::max(kMargin,
                           std::min(kActiveW - kMargin - w, band.midX() - w / 2));
    const int headY = fighterHeadY(f.spriteAt(f.target()), f.stage);
    const int y = std::max(kCombatPanelTop + 2, headY - 6 - popRise);
    drawText(fb, x, y, dmg, palColor(held ? Pal::CALM : Pal::HOT));
}

}  // namespace

// Both combatants (reused SPR_PET_* idle frames) and everything seated around them. The
// LOCAL pet holds the LEFT seat and its rival the RIGHT, so a fight reads left-to-right as
// "mine, then theirs". A seat also states which way its occupant LOOKS, and a sheet drawn
// the other way is mirrored into it (drawFighter). Bottom-anchored on the shelf; a taller
// sprite extends upward rather than clipping.
void drawStage(Framebuffer& fb, const CombatFrame& f) {
    const StageCues cues = stageCues(f);
    // Rival first: where two Daemon cells run right to their band edges, the local pet
    // reads on top of its opponent, and an absorbed rival must pass BEHIND the pet
    // eating it, which is the same ordering.
    drawRivalSeat(fb, f, cues);
    drawLocalSeat(fb, f, cues);
    drawReplicaRow(fb, f, cues, StageSeat::Rival);
    drawReplicaRow(fb, f, cues, StageSeat::Local);
    drawStatusStrip(fb, combatStatusStrip(f.pl, StripBrace::Shown),
                    bandOf(f.stage, StageSeat::Local), f.v.animBeat);
    drawStatusStrip(fb, combatStatusStrip(f.en, StripBrace::Hidden),
                    bandOf(f.stage, StageSeat::Rival), f.v.animBeat);
    drawStageMarks(fb, f, cues);
    drawDamagePopup(fb, f, cues);
}

} // namespace mal
