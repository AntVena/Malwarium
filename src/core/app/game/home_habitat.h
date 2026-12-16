// home_habitat.h: what the home habitat (the Idle and Cursor screens) animates around the
// resting pet: where it and its ambient copies are standing, and the line's resting
// tricks (a disguise, a harvest, a skim and its lure, a shapeshifter's drift, vanish and
// mimic, a worm's fork and relay). Purely presentational, so none of it is saved.
//
// Stepped once per heartbeat (Game::tickHeartbeat), which hands it what this beat's pet
// is and does, and drawn by the habitat screen (Game::drawHabitat) between the backdrop
// and the status overlay. Each trick's draw is in its own habitat_<trick>.cpp.
#pragma once

#include <cstdint>

#include "core/content/content_passives.h"   // kWormReplicaSlots
#include "core/content/defs.h"
#include "core/model/idle_camo.h"
#include "core/model/idle_disguise.h"
#include "core/model/idle_feeding.h"
#include "core/model/idle_fork.h"
#include "core/model/idle_harvest.h"
#include "core/model/idle_lure.h"
#include "core/model/idle_mimic.h"
#include "core/model/idle_relay.h"
#include "core/model/idle_vanish.h"
#include "core/model/idle_wander.h"
#include "core/ui/emote.h"

namespace mal {

class Framebuffer;
struct SpriteData;

// The art a borrowed-colour drift or a mimic wears, resolved by family slot. A registry
// walk, so the habitat asks once per drift rather than once per beat.
class HomeHost {
public:
    virtual const SpriteData* idleCamoSprite(int slot) const = 0;

protected:
    ~HomeHost() = default;
};

// What this beat's pet is and does.
struct HabitatBeat {
    const CreatureDef* creature = nullptr;   // null: an empty save, so everything parks
    RestingTrick trick = RestingTrick::None;
    int companions = 0;                      // ambient copies live beside the pet
    bool replicates = false;                 // whether it forks at all
    bool wearsBorrowedColours = false;       // a hatched pet whose line drifts colour
    bool inView = false;                     // the habitat is what the screen shows
};

// What one habitat frame draws: this beat's pet, its sheet (null draws only the copies
// and the mail) and the highest row a gesture may use, under whatever text the screen
// has up.
struct HabitatView {
    HabitatBeat pet;
    const SpriteData* sprite = nullptr;
    int beat = 0;
    int markCeiling = 0;
};

class HomeHabitat {
public:
    HomeHabitat();

    void step(const HabitatBeat& beat, const HomeHost& host);
    // Start a gesture over the pet, `beat` heartbeats in; None stops the one playing.
    void emote(Emote e, int beat = 0) { emote_ = e; emoteBeat_ = beat; }
    Emote playingEmote() const { return emote_; }
    int emoteBeat() const { return emoteBeat_; }
    // Queue a gesture for when the habitat is next on screen, after any ahead of it. One
    // already waiting is not queued twice, and a full queue drops the newcomer.
    void cue(Emote e);
    // The copies, the pet in whatever trick it is in and any gesture it is making, and the
    // mail it chases.
    void draw(Framebuffer& fb, const HabitatView& v) const;
    // A skimming line's typosquat of its own name, and the login it types it into. It
    // writes on the caption row, so the screen calls it only while that row is free.
    void drawSquatLogin(Framebuffer& fb, const CreatureDef* creature, int beat) const;

    // Where the pet is standing, in logical px off the shelf anchor.
    const IdleWander& wander() const { return wander_; }
    // Where ambient copy `i` is standing, same units. Each keeps its own stream so the
    // group never marches in step.
    const IdleWander& companion(int i) const { return companions_[i]; }
    // The burst of copies past the cap that crawls out and dies now and then, and the
    // byte the copies pass along between forks.
    const IdleFork& fork() const { return fork_; }
    const IdleRelay& relay() const { return relay_; }
    // The prop a disguising line turns into, and the data a harvesting line holds.
    const IdleDisguise& disguise() const { return disguise_; }
    const IdleHarvest& harvest() const { return harvest_; }
    // The mail a skimming line chases down and eats, and the bait it sets between skims.
    const IdleFeeding& feeding() const { return feeding_; }
    const IdleLure& lure() const { return lure_; }
    // A shapeshifting line's colour drift, its fade into the habitat and its wipe into
    // another family's creature. The worn sprites are null whenever nothing is worn.
    const IdleCamo& camo() const { return camo_; }
    const SpriteData* camoWorn() const { return camoWorn_; }
    const IdleVanish& vanish() const { return vanish_; }
    const IdleMimic& mimic() const { return mimic_; }
    const SpriteData* mimicWorn() const { return mimicWorn_; }

private:
    void stepMotion(const HabitatBeat& beat);
    void stepTricks(const HabitatBeat& beat, const HomeHost& host);

    // Where and how the pet is drawn this beat, which the mimic's wipe redraws.
    struct PetPose {
        const SpriteData* sprite = nullptr;
        int frame = 0, row = 0, x = 0, y = 0;
        bool mirror = false;
    };
    void drawPet(Framebuffer& fb, const HabitatView& v) const;
    void drawReplicas(Framebuffer& fb, const HabitatBeat& pet, int petCx, int beat) const;
    void drawDisguiseProp(Framebuffer& fb, int petCx, int beat) const;
    void drawHarvestStreams(Framebuffer& fb, int petCx, int petCy, int beat) const;
    void drawFeedingMail(Framebuffer& fb, int beat) const;
    void drawLure(Framebuffer& fb, int originX, int originY, int beat) const;
    void drawMimic(Framebuffer& fb, const PetPose& pose, int beat) const;

    IdleWander wander_;
    IdleWander companions_[kWormReplicaSlots];
    IdleFork fork_;
    IdleRelay relay_;
    IdleDisguise disguise_;
    IdleHarvest harvest_;
    IdleFeeding feeding_;
    IdleLure lure_;
    IdleCamo camo_;
    const SpriteData* camoWorn_ = nullptr;
    IdleVanish vanish_;
    IdleMimic mimic_;
    const SpriteData* mimicWorn_ = nullptr;
    Emote emote_ = Emote::None;
    int emoteBeat_ = 0;
    static constexpr int kCueSlots = 6;
    Emote cued_[kCueSlots] = {};
    int cuedCount_ = 0;
};

}  // namespace mal
