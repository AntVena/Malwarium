#include "core/app/game/home_habitat.h"

#include "core/render/framebuffer.h"
#include "core/render/camo.h"
#include "core/render/canvas.h"
#include "core/render/cloak.h"
#include "core/render/glitch.h"
#include "core/render/palette.h"
#include "core/render/rain.h"
#include "core/render/sprite.h"

// habitat_pet.cpp: the resting pet and what it is doing, back to front. The habitat
// screen draws the backdrop under it and its status and carousel over it
// (Game::drawHabitat).

namespace mal {

namespace {

// Keep what follows under the words at the top of the screen, until clearClip.
void clipUnderWords(Framebuffer& fb, const HabitatView& v) {
    fb.setClip(0, v.markCeiling, kActiveW, kActiveH - v.markCeiling);
}

}  // namespace

void HomeHabitat::draw(Framebuffer& fb, const HabitatView& v) const {
    // Drawn before the pet so a fork crawls out from behind its body.
    drawReplicas(fb, v.pet, kActiveW / 2 + logicalToActive(wander_.offsetX()), v.beat);
    if (v.sprite && v.pet.creature) drawPet(fb, v);
    // A scrap sinks in from above, and comes into sight from under the words.
    clipUnderWords(fb, v);
    drawFeedingMail(fb, v.beat);
    fb.clearClip();
}

void HomeHabitat::drawPet(Framebuffer& fb, const HabitatView& v) const {
    const CreatureDef& creature = *v.pet.creature;
    const SpriteData& pet = *v.sprite;
    const int beat = v.beat;
    // An authored clip plays its full row in order; otherwise fall back to the
    // breathe/blink heuristic on row 0. A creature that authored a "walk" takes it
    // for exactly the beats the wander below is actually moving the anchor, so the
    // legs and the drift are one motion rather than two that happen to overlap;
    // one that authored none simply keeps breathing while it slides, which is what
    // every single-row sheet does.
    const AnimClip* clip = nullptr;
    if (feeding_.biting() || lure_.biting()) clip = creature.clip("attack");
    if (!clip && wander_.travelling()) clip = creature.clip("walk");
    if (!clip) clip = creature.clip("idle");
    // Two motions, and the creature is the only thing on this screen that takes
    // either. The bob is the pose's own 2px lift on alternate beats, which
    // animates a single-frame creature. A swimmer skips it, because a bob on top
    // of a continuous drift reads as jitter. The WANDER moves the whole anchor
    // around the living box, in logical px (core/model/idle_wander.h): sideways
    // for every mover, and off the shelf for the ones that don't need the floor.
    const int bob = (IdleWander::bobs(creature.locomotion) && (beat & 1) == 0) ? 2 : 0;
    const int petW = pet.frameW * kScaleNum / kScaleDen;
    const int petH = pet.h * kScaleNum / kScaleDen;
    const int petX = (kActiveW - petW) / 2 + logicalToActive(wander_.offsetX());
    const int petY = kLivingBottom - petH - bob - logicalToActive(wander_.offsetY());
    // Turned to the way it is actually going. A sheet with no declared facing is
    // never mirrored, so this only turns the creatures the wander was walking
    // backwards: the ones drawn in profile instead of §2's turned-to-the-viewer
    // pose (assets/CREATURE_VISUAL_RULES.md). The habitat has no seat and no
    // opponent, so unlike the combat stage the direction comes off the trip
    // itself.
    const PlacedSprite at{pet, clip ? clip->frameAt(beat) : idleFrame(pet, beat), petX, petY,
                          kScaleNum, kScaleDen, clip ? clip->row : 0,
                          spriteMirrorToFace(pet, wander_.heading())};
    // Resting colour: a line that wears borrowed colours spends a few seconds now
    // and then in another family's palette (core/model/idle_camo.h). The level and
    // the art are the step's; this ranks that art into the ladder the creature is
    // repainted through, exactly as the combat screen does. Every other pet, and
    // this one between drifts, takes the plain blit and pays nothing.
    const CamoRamp drift = camoWorn_ ? camoRampFrom(*camoWorn_) : CamoRamp{};
    if (disguise_.showsProp())
        drawDisguiseProp(fb, petX + petW / 2, beat);
    else if (harvest_.stage() == HarvestStage::Hold)
        drawSpriteRain(fb, at, palColor(Pal::PAPER), palColor(Pal::DECRYPTION_GREEN), beat);
    else if (vanish_.active())
        drawSpriteCloak(fb, at, vanish_.amount(), palColor(Pal::INK), beat);
    else if (mimic_.active() && mimicWorn_)
        drawMimic(fb, at, beat);
    else if (disguise_.torn())
        drawSpriteGlitch(fb, at, palColor(Pal::INK), palColor(Pal::HOT),
                         static_cast<uint8_t>(beat * 32));
    else if (camo_.level() > 0 && !drift.empty())
        drawSpriteCamo(fb, at, {drift, camo_.level()});
    else
        drawSpriteUpscaled(fb, at);
    clipUnderWords(fb, v);
    drawHarvestStreams(fb, petX + petW / 2, petY + petH / 2, beat);
    fb.clearClip();
    drawLure(fb, petX + petW / 2, petY + petH / 4, v);
    PetBox box = petBox(at);
    box.ceiling = v.markCeiling;
    drawEmote(fb, emote_, emoteBeat_, box);
}

}  // namespace mal
