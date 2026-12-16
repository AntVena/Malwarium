// test_emote.cpp: native gates for the pet's gestures (core/ui/emote.h) and the queue the
// habitat holds them in until it is on screen (HomeHabitat::cue).
//
// One slice of the native suite; see test_gates.h for the shared fixtures and
// test_main.cpp for the roster that runs these.
#include "test_gates.h"

#include "core/app/game/home_habitat.h"

namespace {

struct NoCamo : HomeHost {
    const SpriteData* idleCamoSprite(int) const override { return nullptr; }
};

void playOut(HomeHabitat& h, const HabitatBeat& beat, const NoCamo& host) {
    for (int i = 0; i < 64 && h.playingEmote() != Emote::None; ++i) h.step(beat, host);
    CHECK(h.playingEmote() == Emote::None);
}

}  // namespace

// --- Gate: a cued gesture waits for the habitat, then plays each in turn, once ---
void test_cued_gestures_wait_for_the_habitat() {
    HomeHabitat h;
    NoCamo host;
    h.cue(Emote::Love);
    h.cue(Emote::Sparkle);
    h.cue(Emote::Love);

    HabitatBeat away;
    for (int i = 0; i < 8; ++i) h.step(away, host);
    CHECK(h.playingEmote() == Emote::None);

    HabitatBeat home;
    home.inView = true;
    h.step(home, host);
    CHECK(h.playingEmote() == Emote::Love);
    CHECK(h.emoteBeat() == 0);
    playOut(h, home, host);
    h.step(home, host);
    CHECK(h.playingEmote() == Emote::Sparkle);
    playOut(h, home, host);
    h.step(home, host);
    CHECK(h.playingEmote() == Emote::None);
}
