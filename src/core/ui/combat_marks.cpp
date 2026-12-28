// combat_marks.cpp: what the fight's stage draws round its two bodies (combat_frame.h): the
// strike mark in the lane, the wind-up meter and damage over their heads, and the conditions
// under their feet.
#include <algorithm>
#include <cstdio>

#include "core/is_index.h"
#include "core/render/canvas.h"
#include "core/render/font.h"
#include "core/render/framebuffer.h"
#include "core/ui/combat_frame.h"
#include "core/ui/layout.h"
#include "core/ui/theme.h"

namespace mal {

namespace {

// The wind-up's countable half: a segment meter over the head of the charging fighter,
// with a caret under it pointing at its owner. One cell per turn of the move's whole
// wind-up (MoveDef::channelTurns), lit down to the turns still to run, so the meter says
// how long the charge IS as well as how much is left. Both fighters get one, from the same
// code. Over the head rather than at the feet because the shelf is already spoken for: a
// Worm's replica board stands on it.
constexpr int kWindupSeg = 7, kWindupSegH = 8, kWindupCaret = 4;
void drawWindupMark(Framebuffer& fb, int midX, int headY, int turnsLeft, int turnsTotal) {
    const int n = std::max(turnsLeft, std::max(1, turnsTotal));
    const int w = n * kWindupSeg + 2;
    const int x = midX - w / 2, y = headY - kWindupSegH - kWindupCaret - 2;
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
// It cuts across torso height.
constexpr int kStrikeY = kCombatSpriteShelf - 26;

void drawStrikeMark(Framebuffer& fb, const CombatStage& stage, int dir, int beat,
                    const StrikeMark& mark) {
    const SpriteData& s = *mark.sheet;
    const int travel = stage.laneW - s.frameW;
    const int from = dir > 0 ? stage.laneX : stage.laneX + travel;
    const int x = from + dir * travel * beat / (kAttackHopPeriod - 1);
    const uint8_t a =
        static_cast<uint8_t>(255 * (kAttackHopPeriod - beat) / kAttackHopPeriod);
    drawSpriteTinted(fb, {s, mark.variant % std::max(1, s.frames), x,
                          kStrikeY - s.h / 2, 1, 1, /*row=*/0,
                          spriteMirrorToFace(s, dir > 0 ? Facing::Right : Facing::Left)},
                     palColor(Pal::INK), a);
}

// Seated off each sprite's own height, so a mark rides the head it belongs to rather than
// floating on a shared row a short creature never reaches.
int fighterHeadY(const SpriteData* s) {
    return s ? kCombatSpriteShelf - s->h : kCombatSpriteShelf;
}

// The move being charged is what says how LONG the wind-up is; a combatant mid-channel
// always has one, and a meter with no total falls back to the turns still to run.
int channelTurns(const Combatant& c) {
    const int i = c.channelMoveIdx;
    return (isIndex(i, static_cast<int>(c.moves.size())) && c.moves[i])
               ? c.moves[i]->channelTurns : 0;
}

// Which frame of a status glyph is up. A sheet with one cell holds still and one with
// more walks them, so giving a condition an animation is an art change and not a code
// change: the same bargain idleFrame makes for creatures (core/render/sprite.h). Halved
// off the anim beat because the strip sits under a fighter's feet: at the full rate a
// rocking skull competes with the fight it is describing.
int glyphFrame(const SpriteData& s, int animBeat) {
    return s.frames > 1 ? (animBeat / 2) % s.frames : 0;
}

}  // namespace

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
    int x = band.x;
    for (int i = 0; i < st.n && x + cell <= band.x + band.w; ++i) {
        if (const SpriteData* g = combatVsGlyph(st.k[i]))
            drawSpriteTinted(fb, *g, glyphFrame(*g, animBeat), x, kCombatStatusY,
                             combatVsColor(st.k[i]));
        x += cell;
    }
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
            drawWindupMark(fb, bandOf(stage, seat).midX(), fighterHeadY(f.spriteAt(seat)),
                           fighter.channelLeft, channelTurns(fighter));
    }
}

// The damage popup, over whoever just took it. Floated off the TARGET's own head, on the
// same hit beat as the flash and the knock-back, so the three cues are one event and a
// glance answers which side is losing. A number right-aligned on the last-move line would
// sit in the same corner whoever was hit, and carry no answer to that.
//
// A ransomed hit landed in full but moved no Health (combatant.h ransomPool), so it gets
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
    // Held inside the margins: a thin fighter beside the widest stands close to the edge.
    const int x = std::max(kMargin,
                           std::min(kActiveW - kMargin - w, band.midX() - w / 2));
    const int y = fighterHeadY(f.spriteAt(f.target())) - 6 - popRise;
    drawText(fb, x, y, dmg, palColor(held ? Pal::CALM : Pal::HOT));
}

}  // namespace mal
