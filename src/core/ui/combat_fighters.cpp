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
// bosses drawn in their style (SPR_BOSS_). The Sim dummy and an undrawn boss borrow other
// sheets and stay clean.
bool wearsGlitch(const Combatant& c) {
    return c.spriteName &&
           (std::strncmp(c.spriteName, "SPR_MALBEAST_", 13) == 0 ||
            std::strncmp(c.spriteName, "SPR_BOSS_", 9) == 0);
}

// Where a sheet column lands in active px at `num`/`den`, as the BLITTER puts it: the first
// destination column whose source sample has reached `x`. A plain x*num/den truncates its two
// ends independently, which can bracket a band one pixel wider than the band itself.
constexpr int scaleUp(int x, int num, int den) {
    return (x * num + den - 1) / den;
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
            const int localH = f.localSprite ? f.localSprite->h : 0;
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

}  // namespace

void drawFighters(Framebuffer& fb, const CombatFrame& f, const StageCues& cues) {
    // Rival first: where two Daemon cells run right to their band edges, the local pet
    // reads on top of its opponent, and an absorbed rival must pass BEHIND the pet
    // eating it, which is the same ordering.
    drawRivalSeat(fb, f, cues);
    drawLocalSeat(fb, f, cues);
}

}  // namespace mal
