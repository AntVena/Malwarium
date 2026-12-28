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

namespace {

// Where a gesture's ink falls on an empty screen, and how much of it there is.
struct Ink {
    int x0 = kActiveW, y0 = kActiveH, x1 = 0, y1 = 0, px = 0;
};
Ink inkOf(Emote e, int beat, const PetBox& box) {
    const Framebuffer fb = drawn([&](Framebuffer& f) {
        f.clear(0);
        drawEmote(f, e, beat, box);
    });
    Ink k;
    for (int y = 0; y < kActiveH; ++y)
        for (int x = 0; x < kActiveW; ++x) {
            if (fb.get(x, y) == 0) continue;
            k.x0 = std::min(k.x0, x);
            k.y0 = std::min(k.y0, y);
            k.x1 = std::max(k.x1, x + 1);
            k.y1 = std::max(k.y1, y + 1);
            ++k.px;
        }
    return k;
}

}  // namespace

// --- Gate: a gesture sits over the head, beside it when there is no room, and is never cut ---
void test_a_gesture_finds_room_beside_the_pet() {
    const PetBox open{90, 110, 130, 180, 0};
    const Ink over = inkOf(Emote::Exclaim, 2, open);
    CHECK(over.px > 0 && over.y1 <= open.y0);
    CHECK(over.x0 >= open.x0 && over.x1 <= open.x1);

    // A ceiling a pixel too low and it gives up its gap; far too low and it goes beside.
    PetBox low = open;
    low.ceiling = over.y0 + 1;
    const Ink sat = inkOf(Emote::Exclaim, 2, low);
    CHECK(sat.px == over.px && sat.x0 == over.x0 && sat.y0 >= low.ceiling);
    low.ceiling = open.y0;
    const Ink beside = inkOf(Emote::Exclaim, 2, low);
    CHECK(beside.px == over.px && beside.x0 >= open.x1 && beside.y0 >= low.ceiling);

    // A pair at the temples, one each side, and whole against either edge of the screen.
    const Ink pair = inkOf(Emote::Excited, 0, open);
    CHECK(pair.x0 < open.x0 && pair.x1 > open.x1);
    for (const PetBox& edge : {PetBox{0, 110, 40, 180, 0},
                               PetBox{kActiveW - 40, 110, kActiveW, 180, 0}})
        CHECK(inkOf(Emote::Excited, 0, edge).px == pair.px);

    CHECK(emoteBeats(Emote::None) == 0 && inkOf(Emote::None, 0, open).px == 0);
    CHECK(inkOf(Emote::Exclaim, emoteBeats(Emote::Exclaim), open).px == 0);
}
