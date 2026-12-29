// test_modals.cpp: what the full-screen modals say (core/ui/modals.cpp).
#include "test_gates.h"

namespace {

Framebuffer blank() { return Framebuffer(kActiveW, kActiveH); }

int inkCount(const Framebuffer& fb, Pal ink) {
    int n = 0;
    for (int y = 0; y < kActiveH; ++y)
        for (int x = 0; x < kActiveW; ++x) n += fb.get(x, y) == palColor(ink) ? 1 : 0;
    return n;
}

// The one row a meal about `kind` alone reads back, for a pet at 50 of everything that stood at
// `before` when it ate.
Framebuffer meal(ItemEffect::Kind kind, int before, int magnitude = 10) {
    static const ContentRegistry reg = ContentRegistry::embedded();
    ItemDef food = *reg.item("tortilla_chip");
    for (ItemEffect& e : food.effects) e = ItemEffect{};
    food.effects[0] = {kind, magnitude};
    PetModel m;
    m.setHunger(50);
    m.setHappiness(50);
    m.setFragmentation(50);
    FeedingView v;
    v.food = &food;
    v.before = {before, before, before};
    Framebuffer fb = blank();
    drawFeedingModal(fb, m, v);
    return fb;
}

}  // namespace

// The reveal names the form the pet took, and nothing before it does. The flash hides the pet.
void test_an_evolution_keeps_its_secret_until_the_reveal() {
    EvolveView v;
    v.from = &ASSET_SPR_PET_PAYPUP;
    v.to = &ASSET_SPR_PET_KALICO;
    v.toName = "KALICO";
    const Rgb565 ink = palColor(Pal::INK);
    Framebuffer hold = blank(), flash = blank(), reveal = blank(), empty = blank();
    drawEvolveModal(hold, v);
    v.phase = EvolvePhase::Flash;
    drawEvolveModal(flash, v);
    v.phase = EvolvePhase::Reveal;
    drawEvolveModal(reveal, v);
    CHECK(finds(hold, "EVOLVING", ink) && !finds(hold, "KALICO", ink));
    CHECK(finds(flash, "EVOLVING", ink) && !finds(flash, "KALICO", ink));
    CHECK(finds(reveal, "KALICO", ink));
    CHECK(flash.get(kActiveW / 2, 96) == palColor(Pal::ACCENT));

    v.phase = EvolvePhase::Hold;
    v.from = nullptr;
    drawEvolveModal(empty, v);
    CHECK(regionDiffers(hold, empty, 0, 60, kActiveW, 130));     // the old form stood there
}

// A lost pet is told in words, over the pet itself, and B is offered only once the crash holds.
void test_a_lost_pet_is_told_before_it_can_be_dismissed() {
    Framebuffer crashing = blank(), held = blank(), nobody = blank();
    drawCSFModal(crashing, &ASSET_SPR_PET_PAYPUP, CsfPhase::Crashing, 0);
    drawCSFModal(held, &ASSET_SPR_PET_PAYPUP, CsfPhase::Held, 0);
    drawCSFModal(nobody, nullptr, CsfPhase::Held, 0);
    for (const Framebuffer* fb : {&crashing, &held}) {
        CHECK(finds(*fb, "CRITICAL SYSTEM FAILURE", palColor(Pal::INK)));
        CHECK(finds(*fb, "SPECIMEN LOST.", palColor(Pal::INK)));
        CHECK(finds(*fb, "ARCHIVED AS CORRUPTED.", palColor(Pal::INK_DIM)));
    }
    CHECK(finds(crashing, "SYSTEM HALTING", palColor(Pal::INK_DIM)));
    CHECK(!finds(held, "SYSTEM HALTING", palColor(Pal::INK_DIM)));
    CHECK(regionDiffers(held, nobody, 0, 50, kActiveW, 145));
    CHECK(inkCount(nobody, Pal::HOT) > kActiveW);    // the bands, over anybody
}

// A modal covers whatever screen it interrupted, all of it.
void test_a_modal_leaves_nothing_of_the_screen_under_it() {
    const auto covers = [](auto draw) {
        Framebuffer clean = blank(), dirty = blank();
        clean.clear(palColor(Pal::PAPER));
        dirty.clear(palColor(Pal::CALM));
        draw(clean);
        draw(dirty);
        return sameFrame(clean, dirty);
    };
    const PetModel m;
    CHECK(covers([](Framebuffer& f) { drawEvolveModal(f, {}); }));
    CHECK(covers([](Framebuffer& f) { drawCSFModal(f, nullptr, CsfPhase::Held, 0); }));
    CHECK(covers([&](Framebuffer& f) { drawFeedingModal(f, m, {}); }));
    CHECK(covers([](Framebuffer& f) { drawLockoutModal(f, {}); }));
}

// The stat a meal is about says which way it moved and whether that was good: Fragmentation is the
// one to bring down. One that did not move, or that the meal is not about, says nothing.
void test_a_meal_says_which_way_each_stat_moved() {
    using Kind = ItemEffect::Kind;
    const struct { Kind kind; const char* label; bool upIsGood; } kStats[] = {
        {Kind::Hunger, "FED", true},
        {Kind::Frag, "FRAG", false},
        {Kind::Happy, "HAPPY", true},
        {Kind::HappyToward50, "HAPPY", true}};
    for (const auto& s : kStats) {
        const Rgb565 up = palColor(s.upIsGood ? Pal::CALM : Pal::WARN);
        const Rgb565 down = palColor(s.upIsGood ? Pal::WARN : Pal::CALM);
        CHECK(finds(meal(s.kind, 40), s.label, palColor(Pal::INK)));
        CHECK(finds(meal(s.kind, 40), "+", up));
        CHECK(finds(meal(s.kind, 60), "-", down));
        const Framebuffer still = meal(s.kind, 50);
        CHECK(finds(still, s.label, palColor(Pal::INK)));
        for (const Pal ink : {Pal::CALM, Pal::WARN})
            CHECK(!finds(still, "+", palColor(ink)) && !finds(still, "-", palColor(ink)));
        CHECK(!finds(meal(s.kind, 40, 0), s.label, palColor(Pal::INK)));
    }
    CHECK(!finds(meal(Kind::Hunger, 40), "FRAG", palColor(Pal::INK)));
}

// A failing pet's clock is on the Lockout down to its last second.
void test_a_failing_pet_shows_its_clock_to_the_end() {
    LockoutView v;
    v.failingLeftMs = 0;
    Framebuffer fb = blank();
    drawLockoutModal(fb, v);
    CHECK(finds(fb, "FAILING - 0:00 LEFT", palColor(Pal::HOT)));
    v.failingLeftMs = 61000;
    drawLockoutModal(fb, v);
    CHECK(finds(fb, "FAILING - 1:01 LEFT", palColor(Pal::HOT)));
    v.failingLeftMs = -1;
    drawLockoutModal(fb, v);
    CHECK(finds(fb, "STARVING! FEED IT NOW:", palColor(Pal::INK)));
}
