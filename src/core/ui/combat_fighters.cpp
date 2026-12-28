// combat_fighters.cpp: the two bodies on the fight's stage (combat_frame.h).
#include <algorithm>
#include <cstring>

#include "core/render/absorb.h"
#include "core/render/camo.h"
#include "core/render/framebuffer.h"
#include "core/render/glitch.h"
#include "core/render/shred.h"
#include "core/ui/combat_frame.h"

namespace mal {

namespace {

// A sheet seated so its DRAWING, not its cell, starts at the seat's band, feet on the shelf.
// The band is read mirrored, or a creature padded to one side would step off its seat as it
// turned.
PlacedSprite seated(const SpriteData& s, const CombatStage& stage, StageSeat seat) {
    const SeatBand band = bandOf(stage, seat);
    const Mirror mirror = spriteMirrorToFace(s, band.looks);
    const int x = band.x - spriteContentX0(s, mirror);
    return {s, 0, x, kCombatSpriteShelf - s.h, 1, 1, 0, mirror};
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
    // Without an authored pose it breathes, on row 0.
    at.row = look.pose ? look.pose->row : 0;
    at.frame = look.pose ? look.pose->frameAt(look.animBeat) : idleFrame(at.s, look.animBeat);
    // The flash goes over the disguise and the tear gives way to it, so a hit always reads.
    if (camo && camo->level > 0 && !camo->ramp.empty())
        drawSpriteCamo(fb, at, *camo, look.flash);
    else if (look.flash.amt > 0)
        drawSpriteFlash(fb, at, look.flash);
    else if (look.glitch && glitchBurst(look.animBeat))
        drawSpriteGlitch(fb, at, palColor(Pal::INK), palColor(Pal::HOT),
                         static_cast<uint8_t>(look.animBeat * 32));
    else
        drawSpriteUpscaled(fb, at);
}

// The malbeasts and the bosses drawn in their style tear (FX_GLITCH). A Sim dummy or an undrawn
// boss, on a borrowed sheet, does not.
bool wearsGlitch(const Combatant& c) {
    return c.spriteName &&
           (std::strncmp(c.spriteName, "SPR_MALBEAST_", 13) == 0 ||
            std::strncmp(c.spriteName, "SPR_BOSS_", 9) == 0);
}

// Where the BLITTER puts a sheet column at `num`/`den`: x*num/den truncates, and could bracket a
// band one pixel wider than it is.
constexpr int scaleUp(int x, int num, int den) {
    return (x * num + den - 1) / den;
}

// WORKED UP: a ransomer that has just seized a move goes to silhouette, then flares white and
// green as it swells to twice its size, held on canvas as it grows.
constexpr int kWorkedUpPeriod = 6;

bool workedUp(int beat) { return beat >= 0 && beat < kWorkedUpPeriod; }

void drawWorkedUp(Framebuffer& fb, const SpriteData& s, const CombatStage& stage,
                  StageSeat seat, int beat) {
    const SeatBand band = bandOf(stage, seat);
    const Mirror mirror = spriteMirrorToFace(s, band.looks);
    const int grow = kWorkedUpPeriod - 1;
    const int n = grow + beat, d = grow;
    const int w = scaleUp(spriteContentX1(s), n, d) - scaleUp(spriteContentX0(s), n, d);
    const int contentX = std::max(kStageEdge, std::min(kActiveW - kStageEdge - w,
                                                       band.midX() - w / 2));
    const int x = contentX - scaleUp(spriteContentX0(s, mirror), n, d);
    const int y = kCombatSpriteShelf - s.h * n / d;
    const Pal tone = beat == 0       ? Pal::INK_DIM
                     : (beat % 2 != 0) ? Pal::DECRYPTION_WHITE
                                       : Pal::DECRYPTION_GREEN;
    drawSpriteFlash(fb, {s, 0, x, y, n, d, 0, mirror}, {palColor(tone), 255});
}

// An area guardian has no sheet: its flock is its body (FX_SWARM), and the flock's own mood is
// how it takes a hit or a defeat (Game::guardianFlockMood), so it has no outro.
void drawFlockSeat(Framebuffer& fb, const CombatFrame& f, const StageCues& c) {
    const SpriteFlash flash = c.rival.flash();
    drawSwarm(fb, *f.v.rivalSwarm,
              {f.stage.rivalX + c.rival.motion, kCombatSpriteShelf - kSwarmSeatH, kSwarmSeatW,
               kSwarmSeatH},
              {flash.amt > 0 ? flash.color : palColor(Pal::ACCENT), palColor(Pal::INK_DIM)});
}

// The beaten rival coming apart, or streaming into the middle of the pet's own drawing.
void drawRivalOutro(Framebuffer& fb, const CombatFrame& f, const StageCues& c) {
    const PlacedSprite rival = seated(*f.rivalSprite, f.stage, StageSeat::Rival);
    if (!c.absorbing) {
        drawShred(fb, rival, palColor(Pal::INK), c.outroPhase.progress);
        return;
    }
    const int localH = f.localSprite ? f.localSprite->h : 0;
    drawAbsorb(fb, rival,
               {bandOf(f.stage, StageSeat::Local).midX(), kCombatSpriteShelf - localH + localH / 2,
                palColor(Pal::ACCENT), c.outroPhase.progress, /*bite=*/255});
}

void drawRivalSeat(Framebuffer& fb, const CombatFrame& f, const StageCues& c) {
    if (!f.rivalSprite) {
        if (f.v.rivalSwarm) drawFlockSeat(fb, f, c);
        return;
    }
    if (f.v.outro.kind != CombatOutro::Kind::None) {
        drawRivalOutro(fb, f, c);
        return;
    }
    if (workedUp(c.rival.workedUp)) {
        drawWorkedUp(fb, *f.rivalSprite, f.stage, StageSeat::Rival, c.rival.workedUp);
        return;
    }
    FighterLook look;
    look.animBeat = f.v.animBeat;
    look.flash = c.rival.flash();
    look.xNudge = c.rival.motion;
    look.pose = fightPose(f.en, c.rival.act, f.rivalSprite);
    look.glitch = wearsGlitch(f.en);
    drawFighter(fb, seated(*f.rivalSprite, f.stage, StageSeat::Rival), look);
}

void drawLocalSeat(Framebuffer& fb, const CombatFrame& f, const StageCues& c) {
    const CombatView& v = f.v;
    const CombatStage& stage = f.stage;
    if (!f.localSprite) return;
    if (!c.absorbing && workedUp(c.local.workedUp)) {
        drawWorkedUp(fb, *f.localSprite, stage, StageSeat::Local, c.local.workedUp);
        return;
    }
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

}  // namespace

void drawFighters(Framebuffer& fb, const CombatFrame& f, const StageCues& cues) {
    // Rival first, so an absorbed one passes behind the pet eating it.
    drawRivalSeat(fb, f, cues);
    drawLocalSeat(fb, f, cues);
}

}  // namespace mal
