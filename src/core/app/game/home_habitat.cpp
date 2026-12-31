#include "core/app/game/home_habitat.h"

#include <algorithm>
#include <iterator>

namespace mal {

HomeHabitat::HomeHabitat() {
    // Identical wanders walk identical paths, so the seed is what tells the copies apart.
    for (int i = 0; i < kWormReplicaSlots; ++i)
        companions_[i].seed(0x2545f491u + 0x9e3779b9u * static_cast<uint32_t>(i + 1));
}

void HomeHabitat::step(const HabitatBeat& beat, const HomeHost& host) {
    stepSkim(beat);
    stepPet(beat);
    stepCopies(beat);
    stepTricks(beat, host);
    stepGesture(beat);
}

// The gesture playing, or once nothing is and the pet can be seen, the next one waiting, or one of
// its own accord.
void HomeHabitat::stepGesture(const HabitatBeat& beat) {
    static constexpr Emote kMoods[] = {Emote::Tune, Emote::Love, Emote::Sparkle, Emote::Excited};
    if (emote_ != Emote::None) {
        if (++emoteBeat_ >= emoteBeats(emote_)) emote_ = Emote::None;
        return;
    }
    if (!beat.inView) return;
    if (cuedCount_ == 0) {
        if (mood_.step(beat.mood)) emote(kMoods[mood_.pick(std::size(kMoods))]);
        return;
    }
    emote(cued_[0]);
    std::copy(cued_ + 1, cued_ + cuedCount_, cued_);
    --cuedCount_;
}

void HomeHabitat::cue(Emote e) {
    if (e == Emote::None || cuedCount_ == kCueSlots) return;
    if (std::find(cued_, cued_ + cuedCount_, e) != cued_ + cuedCount_) return;
    cued_[cuedCount_++] = e;
}

bool HomeHabitat::perform(const HabitatBeat& beat) {
    if (fork_.stage() != ForkStage::Rest || disguise_.stage() != DisguiseStage::Rest ||
        harvest_.stage() != HarvestStage::Rest || feeding_.active() || lure_.active() ||
        vanish_.active() || mimic_.active() || camo_.level() > 0)
        return false;
    switch (beat.trick) {
        case RestingTrick::Disguise:   disguise_.start(); return true;
        case RestingTrick::Harvest:    harvest_.start(); return true;
        case RestingTrick::Skim:       feeding_.start(); return true;
        case RestingTrick::Shapeshift: mimic_.start(); return true;
        case RestingTrick::None:       break;
    }
    if (beat.replicates) fork_.start();
    return beat.replicates;
}

// The mail a skimming line chases and the bait it sets take turns: each runs only while the other
// rests.
void HomeHabitat::stepSkim(const HabitatBeat& beat) {
    const bool skims = beat.trick == RestingTrick::Skim;
    if (!lure_.active()) feeding_.step(skims, wander_.offsetX(), wander_.offsetY());
    if (!feeding_.active()) lure_.step(skims);
}

// The pet drifts around the shelf anchor as its species moves (idle_wander.h), and so does an egg,
// which for nearly all is not at all. A disguised pet and an angler with its bait out hold still,
// and a skimming one goes where its scrap is.
void HomeHabitat::stepPet(const HabitatBeat& beat) {
    if (!beat.creature) {
        wander_.park();
    } else if (const Mail* m = feeding_.target()) {
        wander_.chase(beat.creature->locomotion, IdleFeeding::standX(*m),
                      IdleFeeding::standY(*m), IdleFeeding::facing(*m));
    } else if (disguise_.stage() == DisguiseStage::Rest && !lure_.active()) {
        wander_.step(beat.creature->locomotion);
    }
}

// A worm's copies walk the pet's shelf, each off its own stream. The ones past the live count park,
// so a shrinking family leaves nothing mid-stride.
void HomeHabitat::stepCopies(const HabitatBeat& beat) {
    for (int i = 0; i < kWormReplicaSlots; ++i) {
        if (i < beat.companions) companions_[i].step(beat.creature->locomotion);
        else companions_[i].park();
    }
    fork_.step(beat.replicates);
    relay_.step(fork_.stage() == ForkStage::Rest ? beat.companions : 0);
}

namespace {

// Another creature's art, picked as `wearing` begins and kept until it ends.
void wear(const SpriteData*& worn, bool wearing, const HomeHost& host, int slot) {
    if (!wearing) worn = nullptr;
    else if (!worn) worn = host.idleCamoSprite(slot);
}

}  // namespace

// The line's other resting tricks. A shapeshifter's colour drift (idle_camo.h), vanish and mimic
// take turns: each runs only while the others rest.
void HomeHabitat::stepTricks(const HabitatBeat& beat, const HomeHost& host) {
    disguise_.step(beat.trick == RestingTrick::Disguise);
    harvest_.step(beat.trick == RestingTrick::Harvest);
    const bool shifts = beat.trick == RestingTrick::Shapeshift;
    const bool drifting = camo_.level() > 0;
    if (!drifting && !mimic_.active()) vanish_.step(shifts);
    if (!drifting && !vanish_.active()) mimic_.step(shifts);
    if (!vanish_.active() && !mimic_.active()) camo_.step(beat.wearsBorrowedColours);
    wear(mimicWorn_, mimic_.active(), host, mimic_.slot());
    wear(camoWorn_, camo_.level() > 0, host, camo_.slot());
}

}  // namespace mal
