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

// A segment meter over the head of a charging fighter, with a caret pointing at its owner: a cell
// per turn of the whole wind-up (MoveDef::channelTurns), lit for the turns still to run. Over the
// head, since a Worm's replicas stand on the shelf.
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

// The strike mark: WHO is hitting WHOM, WITH WHAT, in the clash lane at torso height. It TRAVELS
// the way of the blow, fading, and is mirrored for one going left, so a frozen frame answers "which
// way" too.
//
// WHAT is the cast's source, its line or the common pool. Each owns a PAIR, walked on the fight's
// swing count (strikeMark, combat_cues.h), since one mark reads as wallpaper within a few turns.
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

// Which frame of a status glyph is up. A sheet with one cell holds still, so animating a condition
// is an art change. Halved off the anim beat: at the full rate a rocking skull competes with the
// fight.
int glyphFrame(const SpriteData& s, int animBeat) {
    return s.frames > 1 ? (animBeat / 2) % s.frames : 0;
}

}  // namespace

// A fighter's STATUS STRIP, on the shelf under its feet: every condition it is under, as the glyph
// the panel's VS grid names that row with. So the panel can leave out what the screen already
// shows.
//
// Clipped to the fighter's own band: one that ran past would read as belonging to whoever it
// reached.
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

// The damage popup, floated off the head of whoever TOOK it on the same beat as the flash and the
// knock-back, so a glance answers which side is losing. A turn that cost both floats one off each.
//
// A ransomed hit landed in full but moved no Health (Combatant::ransomPool), so it says HELD, in
// the pool's green. One the swarm took says SWARM. The words are what tell them apart in grayscale.
static void drawSeatPopup(Framebuffer& fb, const CombatFrame& f, StageSeat seat, int hitBeat) {
    const int popRise = damagePopRise(hitBeat);
    if (popRise < 0) return;
    const SeatBand band = bandOf(f.stage, seat);
    const bool held = seat == f.target() && f.combat.lastRansomed();
    const bool swarmed = seat == f.target() && f.combat.lastSwarmed();
    char dmg[16];
    std::snprintf(dmg, sizeof(dmg), held ? "HELD %d" : swarmed ? "SWARM %d" : "-%d", f.damageTo(seat));
    const int w = textWidth(dmg);
    // Held inside the margins: a thin fighter beside the widest stands close to the edge.
    const int x = std::max(kMargin,
                           std::min(kActiveW - kMargin - w, band.midX() - w / 2));
    const int y = fighterHeadY(f.spriteAt(seat)) - 6 - popRise;
    drawText(fb, x, y, dmg, palColor(held ? Pal::CALM : swarmed ? Pal::ACCENT : Pal::HOT));
}

// A word over one of the heads, a line above any damage, which may belong to the same turn.
static void drawCallout(Framebuffer& fb, const CombatFrame& f, bool onPlayer, const char* word) {
    const int rise = damagePopRise(f.v.hitBeat);
    if (rise < 0) return;
    const StageSeat seat = onPlayer != f.flip ? StageSeat::Local : StageSeat::Rival;
    const int w = textWidth(word);
    const int x = std::max(kMargin, std::min(kActiveW - kMargin - w,
                                             bandOf(f.stage, seat).midX() - w / 2));
    drawText(fb, x, fighterHeadY(f.spriteAt(seat)) - 16 - rise, word, palColor(Pal::WARN));
}

// The moves a new ransom holds, over the pet that owned them, in the ransom's green.
static void drawHeldMove(Framebuffer& fb, const CombatFrame& f) {
    const Provoked& ransom = f.combat.lastProvoked();
    const int rise = damagePopRise(f.v.hitBeat);
    if (!ransom.held[0] || rise < 0) return;
    const StageSeat seat = ransom.onPlayer != f.flip ? StageSeat::Rival : StageSeat::Local;
    // Clear of both heads: the hit's own HELD floats off the other one on the same beat.
    const int head = std::min(fighterHeadY(f.spriteAt(StageSeat::Local)),
                              fighterHeadY(f.spriteAt(StageSeat::Rival)));
    for (int i = 0; i < kLockedTricksMax && ransom.held[i]; ++i) {
        char line[32];
        std::snprintf(line, sizeof(line), "LOCKED %s", ransom.held[i]->displayName);
        const int w = textWidth(line);
        const int x = std::max(kMargin, std::min(kActiveW - kMargin - w,
                                                 bandOf(f.stage, seat).midX() - w / 2));
        drawText(fb, x, head - 18 - i * kLineH - rise, line, palColor(Pal::CALM));
    }
}

void drawDamagePopup(Framebuffer& fb, const CombatFrame& f, const StageCues& c) {
    // A con whose bubble broke, and a sleeper that got tired of waiting.
    const FoundOut& found = f.combat.lastFoundOut();
    if (found.happened) drawCallout(fb, f, found.onPlayer, found.covered ? "NOT ME" : "FOUND OUT");
    const SleeperWoke& woke = f.combat.lastSleeperWoke();
    if (woke.happened) drawCallout(fb, f, woke.onPlayer, "SLEEPER");
    drawHeldMove(fb, f);
    for (const StageSeat seat : {StageSeat::Local, StageSeat::Rival})
        drawSeatPopup(fb, f, seat, c.at(seat).hitBeat);
}

}  // namespace mal
