// test_emote.cpp: native gates for the pet's gestures (core/ui/emote.h) and the queue the
// habitat holds them in until it is on screen (HomeHabitat::cue).
#include "test_gates.h"

#include "core/app/game/home_habitat.h"
#include "core/content/creatures/creature_lines.h"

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

// --- Gate: the happier the pet, the more it gestures of its own accord, and a miserable one never
// does. A cued gesture is not held up by either ---
void test_a_happier_pet_gestures_more_often() {
    NoCamo host;
    constexpr int kFiveMinutes = 5 * 60 * 1000 / kHeartbeatMs;
    int last = -1;
    for (const int happiness : {0, 40, 70, 100}) {
        HomeHabitat h;
        HabitatBeat home;
        home.inView = true;
        home.mood = happiness;
        int made = 0;
        for (int i = 0; i < kFiveMinutes; ++i) {
            const bool still = h.playingEmote() == Emote::None;
            h.step(home, host);
            made += still && h.playingEmote() != Emote::None;
        }
        CHECK(made > last);
        CHECK(happiness > 0 || made == 0);
        last = made;
    }

    // A pet in danger has no heart for it, however happy it was.
    for (const bool danger : {false, true}) {
        Game g{StartMode::Hatched, "paypup"};
        bool hummed = false;
        for (uint32_t t = 0; t < 3 * 60 * 1000; t += kHeartbeatMs) {
            g.model().setHappiness(100);
            g.model().setFragmentation(danger ? 100 : 0);
            g.tick(t);
            hummed = hummed || g.home().playingEmote() == Emote::Tune;
        }
        CHECK(hummed == !danger);
    }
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

// --- Gate: a hand on the pet is answered with how it is, the worst first, and pays nothing ---
void test_a_hand_on_the_pet_is_answered_with_how_it_is() {
    const auto answer = [](auto&& set) {
        Game g{StartMode::Hatched, "paypup"};
        g.tick(kHeartbeatMs);
        g.model().setHappiness(80);
        set(g);
        const int happy = g.model().happiness();
        const int bits = g.operatorRecord().bits;
        g.onButton(press(Button::B));
        CHECK(g.nav() == Game::Nav::Idle);
        CHECK(g.model().happiness() == happy && g.operatorRecord().bits == bits);
        CHECK(bondTotalBp(g.petRecord().upgrades) == 0);
        return g.home().playingEmote();
    };
    CHECK(answer([](Game&) {}) == Emote::Love);
    CHECK(answer([](Game& g) { g.model().setHappiness(kHappyCriticalMax); }) == Emote::Cross);
    CHECK(answer([](Game& g) { g.model().setHunger(1); }) == Emote::Question);
    CHECK(answer([](Game& g) {
              g.model().setHunger(1);
              g.model().setFragmentation(100);
          }) == Emote::Sweat);
}

// --- Gate: with the Bond for it, every line does its own trick when asked, and a stranger's does
// not ---
void test_a_bonded_pet_does_its_trick_when_asked() {
    const auto performs = [](const Game& g) {
        const HomeHabitat& h = g.home();
        return h.fork().stage() != ForkStage::Rest ||
               h.disguise().stage() != DisguiseStage::Rest ||
               h.harvest().stage() != HarvestStage::Rest || h.feeding().active() ||
               h.mimic().active();
    };
    for (int i = 0; i < kCreatureLineCount; ++i) {
        for (const bool bonded : {false, true}) {
            Game g{StartMode::Hatched, kCreatureLines[i].rows[0].id};
            if (g.petRecord().inEggPhase()) g.wearCreature(kCreatureLines[i].rows[1].id);
            addBond(g.livePet().upgrades, BondSource::Food, bonded ? kBondTrickBp : 0);
            uint32_t t = kHeartbeatMs;
            g.tick(t);
            CHECK(!performs(g));
            g.onButton(press(Button::B));
            g.tick(t += kHeartbeatMs);
            CHECK(performs(g) == bonded);
            CHECK((g.home().playingEmote() == Emote::Love) == !bonded);
        }
    }
}
