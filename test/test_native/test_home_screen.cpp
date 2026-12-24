// test_home_screen.cpp: native gates for the home screen (core/app/game/game_render.cpp) and
// its shelf (core/ui/carousel.h): the readouts that share the habitat's corners each keep
// their own room, and the shelf says which slot is focused, shut or needed.
//
// One slice of the native suite; see test_gates.h for the shared fixtures and
// test_main.cpp for the roster that runs these.
#include "test_gates.h"

#include "core/ui/carousel.h"
#include "core/ui/expl_screen.h"

namespace {

Rgb565 ink() { return palColor(Pal::INK); }
Rgb565 dim() { return palColor(Pal::INK_DIM); }

Framebuffer rendered(const Game& g) {
    Framebuffer fb(kActiveW, kActiveH);
    g.render(fb);
    return fb;
}

void captureHot(Game& g) {
    const uint8_t bssid[6] = {0xde, 0xad, 0xbe, 0xef, 0x00, 0x01};
    g.setAuditCaptureEnabled(true);
    g.registerHandshake(bssid);
}

// Every device and draught that leaves a mark on the habitat, armed at once.
void armEverything(Game& g) {
    Pet& p = g.livePet();
    p.grants.shieldActive = true;
    p.armed.trojanDivert = true;
    p.usb.branch = BranchOverride::Bad;
    p.usb.soakFactor = 2;
    p.usb.hold = true;
    p.armed.deepWebStartDepth = 50;
    p.armed.nextDive.depthMultiplier = 2;
}

// The living area right of `x`: the right-hand status column.
bool rightColumnDiffers(const Framebuffer& a, const Framebuffer& b, int x) {
    return regionDiffers(a, b, x, kLivingTop, kActiveW, kLivingTop + 60);
}

int lit(const Framebuffer& fb, int x0, int y0, int w, int h, Rgb565 c) {
    int n = 0;
    for (int y = y0; y < y0 + h; ++y)
        for (int x = x0; x < x0 + w; ++x) n += fb.get(x, y) == c;
    return n;
}

int slotX(int i) { return (i % kSlotCols) * kSlotW; }
int slotY(int i) { return i < kSlotCols ? 0 : kLivingBottom; }
bool slotDiffers(const Framebuffer& a, const Framebuffer& b, int i) {
    return regionDiffers(a, b, slotX(i), slotY(i), slotX(i) + kSlotW, slotY(i) + kTrackH);
}

}  // namespace

// --- Gate: a walk's readout stays whole with everything else on screen ---
//
// The readout spans the width, so the hunger alert and the capture badge that stand in the
// right-hand corner at rest have to give it up. The words are looked for in the drawn frame.
void test_home_walk_readout_is_never_drawn_over() {
    const char* const found = "COMMENDATION CACHE - OPEN";
    for (const bool hungry : {false, true})
        for (const bool hot : {false, true})
            for (const bool buffs : {false, true}) {
                Game g{StartMode::Hatched, "paypup"};
                if (hungry) g.model().setHunger(10);
                if (hot) captureHot(g);
                if (buffs) armEverything(g);
                enterWalk(g);
                g.setWalkFlavor("COMMENDATION CACHE - OPEN IN VAULT (A+C)");
                const Framebuffer fb = rendered(g);
                CHECK(finds(fb, "WINS 0/10", dim()));
                CHECK(finds(fb, found, dim()) && finds(fb, "IN VAULT (A+C)", dim()));
                char bw[20];
                std::snprintf(bw, sizeof(bw), "BW %d/%d", g.bandwidth(), g.bandwidthMax());
                CHECK(finds(fb, bw, palColor(Pal::CALM)));
                char badge[16];
                CHECK(g.captureBadge(badge, sizeof(badge)) == hot);
                if (hot) CHECK(finds(fb, badge, ink()));
            }
    // The pool spent: the line says so in a word as well as its colour.
    Game g{StartMode::Hatched, "paypup"};
    enterWalk(g);
    g.setBandwidth(0);
    char dry[20];
    std::snprintf(dry, sizeof(dry), "BW 0/%d LOW", g.bandwidthMax());
    CHECK(finds(rendered(g), dry, palColor(Pal::WARN)));
}

// --- Gate: at rest the buff row wraps short of the right-hand column ---
void test_home_buff_row_keeps_out_of_the_right_column() {
    Game plain{StartMode::Hatched, "paypup"}, armed{StartMode::Hatched, "paypup"};
    for (Game* g : {&plain, &armed}) {
        g->model().setHunger(10);
        g->setSdStatus({true, 8000});
        captureHot(*g);
    }
    armEverything(armed);
    const Framebuffer a = rendered(plain), b = rendered(armed);
    const int badgeX = kActiveW - textWidth("COOL 120s") - 4 - 16;
    CHECK(!rightColumnDiffers(a, b, badgeX));
    CHECK(regionDiffers(a, b, 0, kLivingTop, badgeX, kLivingBottom));

    // Every one of them leaves its own mark, whatever else is armed beside it.
    using Arm = void (*)(Pet&);
    const Arm arms[] = {[](Pet& p) { p.grants.shieldActive = false; },
                        [](Pet& p) { p.armed.trojanDivert = false; },
                        [](Pet& p) { p.usb.branch = BranchOverride::None; },
                        [](Pet& p) { p.usb.branch = BranchOverride::Good; },
                        [](Pet& p) { p.usb.soakFactor = 1; },
                        [](Pet& p) { p.usb.hold = false; },
                        [](Pet& p) { p.armed.deepWebStartDepth = -1; },
                        [](Pet& p) { p.armed.nextDive.depthMultiplier = 1; }};
    for (const Arm off : arms) {
        const Pet kept = armed.livePet();
        off(armed.livePet());
        CHECK(regionDiffers(b, rendered(armed), 0, kLivingTop, badgeX, kLivingBottom));
        armed.livePet() = kept;
    }
}

// --- Gate: an egg says how long it has, then which button opens it ---
void test_home_egg_says_when_and_how_it_hatches() {
    Game g;
    if (g.inLineSelect()) g.onButton(press(Button::B));
    settleDecryption(g);
    CHECK(g.petRecord().inEggPhase() && !g.eggCrackable());
    char left[24];
    const unsigned secs = g.petRecord().bootHatchRemainMs / 1000u;
    std::snprintf(left, sizeof(left), "HATCHES IN %u:%02u", secs / 60u, secs % 60u);
    CHECK(finds(rendered(g), left, ink()) && !finds(rendered(g), "B HATCH", ink()));
    g.livePet().bootHatchRemainMs = 1000;
    CHECK(g.eggCrackable());
    CHECK(finds(rendered(g), "B HATCH", ink()));

    // Nothing to feed or fight with yet: those slots take the cursor and stay dim under it.
    int shut = 0, open = 0;
    Game e;
    if (e.inLineSelect()) e.onButton(press(Button::B));
    settleDecryption(e);
    for (int i = 0; i < kCarouselSlots; ++i) {
        tapA(e);
        const char* word = carouselSlots()[e.cursor()].label;
        const Framebuffer fb = rendered(e);
        CHECK(finds(fb, word, dim()) != finds(fb, word, palColor(Pal::ACCENT)));
        (finds(fb, word, dim()) ? shut : open)++;
    }
    CHECK(shut > 0 && open > 0);
}

// --- Gate: a failing pet's plate names the rescue that is actually there ---
void test_home_failing_plate_names_the_rescue() {
    const auto dying = [](Game& g) {
        g.model().addCareMistake(kCareDying);
        g.tick(kHeartbeatMs);
        CHECK(g.failingLeftMs() >= 0);
    };
    {
        Game g{StartMode::Hatched, "paypup"};
        dying(g);
        CHECK(finds(rendered(g), "ONLY A YUBI-COOKIE SAVES IT", ink()));
        char head[24];
        const unsigned s = static_cast<unsigned>(g.failingLeftMs()) / 1000u;
        std::snprintf(head, sizeof(head), "FAILING - %u:%02u LEFT", s / 60u, s % 60u);
        CHECK(finds(rendered(g), head, palColor(Pal::HOT)));
        g.inventory().add("yubi_cookie", 1);
        CHECK(finds(rendered(g), "B: FEED THE YUBI-COOKIE", ink()));
    }
    {
        Game g{StartMode::Hatched, "paypup"};
        g.livePet().grants.yubiSpent = true;
        dying(g);
        CHECK(finds(rendered(g), "NOTHING CAN SAVE IT NOW", ink()));
    }
}

// --- Gate: the walk's badge says what the count beside it counts ---
void test_home_explore_badge_names_its_count() {
    struct Case { ExploreBadgeMode mode; int count; const char* says; Pal ink; };
    const Case cases[] = {{ExploreBadgeMode::Wins, 3, "WINS 3/10", Pal::INK_DIM},
                          {ExploreBadgeMode::BossReady, 10, "BOSS READY", Pal::ACCENT},
                          {ExploreBadgeMode::Farming, 4, "FARM 4/10", Pal::CALM},
                          {ExploreBadgeMode::Farming, 0, "FARM LOW", Pal::WARN},
                          {ExploreBadgeMode::AutoNext, 7, "NEXT IN 3", Pal::ACCENT},
                          {ExploreBadgeMode::AutoNext, 10, "NEXT NOW", Pal::ACCENT},
                          {ExploreBadgeMode::Depth, 12, "DEPTH 12", Pal::ACCENT}};
    for (const Case& c : cases) {
        Framebuffer fb(kActiveW, kActiveH);
        fb.clear(palColor(Pal::PAPER));
        drawExploreBadge(fb, "CITRUS 3", c.count, 10, c.mode);
        CHECK(finds(fb, "EXPL CITRUS 3", ink()) && finds(fb, c.says, palColor(c.ink)));
    }
}

// --- Gate: the shelf tells focused, shut and needed slots apart ---
void test_home_shelf_marks_each_slot_for_itself() {
    const auto draw = [](int cursor, UiMode mode, int beat, const CarouselMarks& m) {
        Framebuffer fb(kActiveW, kActiveH);
        fb.clear(palColor(Pal::PAPER));
        drawCarousel(fb, cursor, mode, beat, m);
        return fb;
    };
    const Rgb565 accent = palColor(Pal::ACCENT), warn = palColor(Pal::WARN),
                 hot = palColor(Pal::HOT);
    for (int i = 0; i < kCarouselSlots; ++i) {
        const Framebuffer rest = draw(-1, UiMode::IconsLabel, 0, {});
        CarouselMarks shut, needs, urgent;
        shut.locked = needs.attention = 1u << i;
        urgent.attention = urgent.urgent = 1u << i;
        // Each state is that slot's alone.
        for (const Framebuffer& fb :
             {draw(i, UiMode::IconsLabel, 0, {}), draw(-1, UiMode::IconsLabel, 0, shut),
              draw(-1, UiMode::IconsLabel, 0, needs)})
            for (int j = 0; j < kCarouselSlots; ++j) CHECK(slotDiffers(rest, fb, j) == (j == i));

        const char* word = carouselSlots()[i].label;
        CHECK(finds(draw(i, UiMode::IconsLabel, 0, {}), word, accent));
        CHECK(!finds(draw(i, UiMode::IconsOnly, 0, {}), word, accent));
        CHECK(finds(draw(-1, UiMode::TextOnly, 0, {}), word, dim()));
        CHECK(finds(draw(-1, UiMode::TextOnly, 0, needs), word, ink()));
        // A shut slot takes the cursor without reading as one B opens.
        CHECK(finds(draw(i, UiMode::IconsLabel, 0, shut), word, dim()));
        CHECK(lit(draw(i, UiMode::IconsOnly, 0, shut), slotX(i), slotY(i), kSlotW, kTrackH,
                  accent) == 0);
        CHECK(lit(draw(i, UiMode::IconsOnly, 0, {}), slotX(i), slotY(i), kSlotW, kTrackH,
                  accent) > 0);
        // The "!" is steady for a need and blinks for an urgent one; a shut slot has none.
        const auto mark = [&](const CarouselMarks& m, int beat, Rgb565 c) {
            return lit(draw(-1, UiMode::IconsOnly, beat, m), slotX(i) + 45, slotY(i), 11,
                       kTrackH, c);
        };
        CHECK(mark(needs, 0, warn) == 30 && mark(needs, 1, warn) == 30);
        CHECK(mark(urgent, 0, hot) == 30 && mark(urgent, 1, hot) == 0);
        needs.locked = needs.attention;
        CHECK(mark(needs, 0, warn) == 0);

        // Only the slot told to turn turns, and only if it has frames to turn through.
        CarouselMarks spin;
        spin.spin = 1u << i;
        const Framebuffer turned = draw(-1, UiMode::IconsOnly, 1, spin);
        const Framebuffer still = draw(-1, UiMode::IconsOnly, 1, {});
        for (int j = 0; j < kCarouselSlots; ++j)
            CHECK(slotDiffers(turned, still, j) ==
                  (j == i && carouselSlots()[i].icon->frames > 1));
    }
}

// --- Gate: the Hacker shelf marks what is shut with more than a dimmer icon ---
void test_home_hacker_shelf_marks_shut_slots() {
    const auto draw = [](int cursor, unsigned open) {
        Framebuffer fb(kActiveW, kActiveH);
        fb.clear(palColor(Pal::PAPER));
        drawHackerCarousel(fb, cursor, UiMode::IconsLabel, open);
        return fb;
    };
    const Framebuffer open = draw(-1, 0xFF);
    for (int i = 0; i < kCarouselSlots; ++i) {
        const Framebuffer shut = draw(-1, 0xFFu & ~(1u << i));
        for (int j = 0; j < kCarouselSlots; ++j) CHECK(slotDiffers(open, shut, j) == (j == i));
        // Something on a shut slot is brighter than the icon it covers: a glyph, not a wash.
        bool glyph = false;
        for (int y = slotY(i); y < slotY(i) + kTrackH; ++y)
            for (int x = slotX(i); x < slotX(i) + kSlotW; ++x)
                glyph = glyph || luminance(shut.get(x, y)) > luminance(open.get(x, y)) + 0.2f;
        CHECK(glyph);
        const char* word = hackerCarouselSlots()[i].label;
        CHECK(finds(draw(i, 0xFF), word, palColor(Pal::ACCENT)));
        CHECK(finds(draw(i, 0xFFu & ~(1u << i)), word, dim()));
    }
}

// --- Gate: the home shelf shows the walk turning, and care marks only while asked for ---
void test_home_shelf_follows_the_walk_and_the_switch() {
    Game g{StartMode::Hatched, "paypup"};
    g.model().setHunger(10);
    int items = -1, expl = -1;
    for (int i = 0; i < kCarouselSlots; ++i) {
        if (carouselSlots()[i].id == SubmenuId::Items) items = i;
        if (carouselSlots()[i].id == SubmenuId::Expl) expl = i;
    }
    const Framebuffer asked = rendered(g);
    g.setCareAlerts(false);
    CHECK(slotDiffers(asked, rendered(g), items) || slotDiffers(asked, rendered(g), expl));

    // AUTO-PROGRESS turns the globe only while a walk is under way.
    const auto turns = [&](Game& w) {
        const Framebuffer a = rendered(w);
        bool moved = false;
        for (uint32_t i = 1; i <= 4; ++i) {
            w.tick(i * kHeartbeatMs);
            CHECK(w.nav() == Game::Nav::Idle);
            moved = moved || slotDiffers(a, rendered(w), expl);
        }
        return moved;
    };
    Game home{StartMode::Hatched, "paypup"}, walk{StartMode::Hatched, "paypup"};
    home.setCareAlerts(false);
    walk.setCareAlerts(false);
    enterWalk(walk);
    home.liveOperator().autoProgress = walk.liveOperator().autoProgress = true;
    CHECK(!turns(home) && turns(walk));
}
