// test_home_screen.cpp: native gates for the home screen (core/app/game/game_render.cpp) and
// its shelf (core/ui/carousel.h): the readouts that share the habitat's corners each keep
// their own room, and the shelf says which slot is focused, shut or needed.
#include "test_gates.h"

#include "core/ui/carousel.h"
#include "core/ui/walk_screens.h"

namespace {

Rgb565 ink() { return palColor(Pal::INK); }
Rgb565 dim() { return palColor(Pal::INK_DIM); }

void captureHot(Game& g) {
    const uint8_t bssid[6] = {0xde, 0xad, 0xbe, 0xef, 0x00, 0x01};
    g.setAuditMode(AuditMode::ScanCapture);
    g.registerHandshake(bssid);
}

// Every device and draught that leaves a mark on the habitat, armed at once.
void armEverything(Game& g) {
    Pet& p = g.livePet();
    p.grants.restorePoint = RestorePoint::Armed;
    p.usb = {UsbDevice::Halt};
    p.armed.backupShield = Deadline::loaded(5000);
    p.armed.gear[kDeepWebZone].startDepth = 50;
    p.armed.gear[kDeepWebZone].next.depthMultiplier = 2;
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
// It spans the width, so the hunger alert and the capture badge give up the right-hand corner. Its
// rows are held to the bare walk's own pixels: the words alone would still be found with an icon
// behind them.
void test_home_walk_readout_is_never_drawn_over() {
    const char* const found = "COMMENDATION CACHE - OPEN";
    const auto onWalk = [](Game& g) {
        enterWalk(g);
        g.setWalkFlavor("COMMENDATION CACHE - OPEN IN VAULT (A+C)");
        return rendered(g);
    };
    Game plain{StartMode::Hatched, "paypup"};
    const Framebuffer bare = onWalk(plain);
    // The badge, the Bandwidth and the two lines of what was found.
    const int pitch = kFontH + 2, top = kLivingTop + 4, below = top + 4 * pitch;
    for (const bool hungry : {false, true})
        for (const bool hot : {false, true})
            for (const bool buffs : {false, true}) {
                Game g{StartMode::Hatched, "paypup"};
                if (hungry) g.model().setHunger(10);
                if (hot) captureHot(g);
                if (buffs) armEverything(g);
                const Framebuffer fb = onWalk(g);
                CHECK(finds(fb, "WINS 0/10", dim()));
                CHECK(finds(fb, found, dim()) && finds(fb, "IN VAULT (A+C)", dim()));
                char bw[20];
                std::snprintf(bw, sizeof(bw), "BW %d/%d", g.bandwidth(), g.rig().bandwidthMax());
                CHECK(finds(fb, bw, palColor(Pal::CALM)));
                char badge[16];
                CHECK(g.captureBadge(badge, sizeof(badge)) == hot);
                int badgeX = kActiveW;
                if (hot) {
                    CHECK(finds(fb, badge, ink()));
                    badgeX -= textWidth(badge) + 4;
                }
                CHECK(!regionDiffers(bare, fb, 0, kLivingTop, kActiveW, top + pitch));
                CHECK(!regionDiffers(bare, fb, 0, top + pitch, badgeX, top + 2 * pitch));
                CHECK(!regionDiffers(bare, fb, 0, top + 2 * pitch, kActiveW, below));
                // Each still shows, under it.
                CHECK(regionDiffers(bare, fb, kActiveW - 24, below, kActiveW, below + 24) ==
                      hungry);
                CHECK(regionDiffers(bare, fb, 0, below, 60, below + 48) == buffs);
            }
    // The pool spent: the line says so in a word as well as its colour.
    Game g{StartMode::Hatched, "paypup"};
    enterWalk(g);
    g.setBandwidth(0);
    char dry[20];
    std::snprintf(dry, sizeof(dry), "BW 0/%d LOW", g.rig().bandwidthMax());
    CHECK(finds(rendered(g), dry, palColor(Pal::WARN)));
}

// --- Gate: at rest the buff row stops short of the right-hand column ---
void test_home_buff_row_keeps_out_of_the_right_column() {
    Game plain{StartMode::Hatched, "paypup"}, armed{StartMode::Hatched, "paypup"};
    for (Game* g : {&plain, &armed}) {
        g->model().setHunger(10);
        g->setSdStatus({true, 8000});
        captureHot(*g);
    }
    const Framebuffer idle = rendered(Game{StartMode::Hatched, "paypup"});
    armEverything(armed);
    armed.livePet().armed.backupShield = Deadline::loaded(armed.lifetimeUptimeMs() + 5000);
    armed.livePet().armed.patchBuff = Deadline::loaded(armed.lifetimeUptimeMs() + 5000);
    const Framebuffer a = rendered(plain), b = rendered(armed);
    const int badgeX = kActiveW - textWidth("COOL 120s") - 4 - 16;
    CHECK(!rightColumnDiffers(a, b, badgeX));
    // ...nor on the SD icon, which stands over it on the left.
    CHECK(regionDiffers(idle, a, 0, kLivingTop, 24, kLivingTop + 22));
    CHECK(!regionDiffers(a, b, 0, kLivingTop, badgeX, kLivingTop + 22));
    // A hot capture is a glyph as well as a word, where there is height for one.
    char badge[16];
    CHECK(plain.captureBadge(badge, sizeof(badge)));
    int wx = 0, wy = 0;
    CHECK(finds(a, badge, ink(), &wx, &wy));
    CHECK(regionDiffers(idle, a, badgeX, kLivingTop + 24, wx - 1, kLivingTop + 44));
    CHECK(regionDiffers(a, b, 0, kLivingTop, badgeX, kLivingBottom));
}

// --- Gate: each thing armed has a mark of its own, and a crowd of them is counted ---
void test_home_buff_row_counts_what_it_cannot_hold() {
    using Arm = void (*)(Pet&);
    const Arm arms[] = {[](Pet& p) { p.grants.restorePoint = RestorePoint::Armed; },
                        [](Pet& p) { p.usb = {UsbDevice::Ambig}; },
                        [](Pet& p) { p.usb = {UsbDevice::Bad}; },
                        [](Pet& p) { p.usb = {UsbDevice::Signed}; },
                        [](Pet& p) { p.usb = UsbPatch::soak(2); },
                        [](Pet& p) { p.usb = {UsbDevice::Halt}; },
                        [](Pet& p) { p.armed.backupShield = Deadline::loaded(5000); },
                        [](Pet& p) { p.armed.patchBuff = Deadline::loaded(5000); },
                        [](Pet& p) { p.armed.gear[kDeepWebZone].startDepth = 50; },
                        [](Pet& p) { p.armed.gear[kDeepWebZone].next.depthMultiplier = 2; }};
    const auto row = [](const Framebuffer& p, const Framebuffer& q, int x0, int x1) {
        return regionDiffers(p, q, x0, kLivingTop, x1, kLivingTop + 24);
    };
    const Framebuffer bare = rendered(Game{StartMode::Hatched, "paypup"});
    std::vector<Framebuffer> seen{bare};
    for (const Arm arm : arms) {
        Game g{StartMode::Hatched, "paypup"};
        arm(g.livePet());
        const Framebuffer fb = rendered(g);
        for (const Framebuffer& other : seen) CHECK(row(fb, other, 0, 100));
        seen.push_back(fb);
    }
    char gain[8];
    std::snprintf(gain, sizeof(gain), "+%d%%", kPatchBuffPowerPct);
    int gainX = 0, gainY = 0;
    CHECK(finds(seen[8], gain, palColor(Pal::CALM), &gainX, &gainY));
    CHECK(lit(seen[8], 0, gainY - 4, gainX, kFontH + 8, palColor(Pal::CALM)) > 0);   // its icon

    // Four stand in full. A fifth folds the last of them into a count of two.
    Game g{StartMode::Hatched, "paypup"};
    Pet& p = g.livePet();
    p.grants.restorePoint = RestorePoint::Armed;
    p.armed.backupShield = Deadline::loaded(5000);
    p.armed.gear[kDeepWebZone].next.depthMultiplier = 2;
    p.armed.gear[kDarkWebZone].next.depthMultiplier = 2;
    const Framebuffer four = rendered(g);
    for (const char* n : {"+1", "+2"}) CHECK(!finds(four, n, ink()));
    CHECK(row(four, bare, 78, 98) && !row(four, bare, 102, 130));
    p.armed.gear[kDeepWebZone].startDepth = 50;
    CHECK(finds(rendered(g), "+2", ink()));
    // The hold is never among the ones counted: it explains a pet that will not evolve.
    const Framebuffer five = rendered(g);
    p.usb = {UsbDevice::Halt};
    CHECK(finds(rendered(g), "+3", ink()) && row(five, rendered(g), 0, 24));
}

// --- Gate: an egg says how long it has, then which button opens it ---
void test_home_egg_says_when_and_how_it_hatches() {
    Game g;
    if (g.inLineSelect()) g.onButton(press(Button::B));
    settleDecryption(g);
    CHECK(g.petRecord().inEggPhase() && !g.hatchRevealReady());
    char left[24];
    g.livePet().bootHatchRemainMs = kBootHatchMs - 1000;   // seconds that are not zero
    const unsigned secs = g.petRecord().bootHatchRemainMs / 1000u;
    std::snprintf(left, sizeof(left), "HATCHES IN %u:%02u", secs / 60u, secs % 60u);
    CHECK(finds(rendered(g), left, ink()) && !hints(rendered(g), "B HATCH", Pal::INK));
    g.livePet().bootHatchRemainMs = 1000;
    CHECK(g.hatchRevealReady());
    CHECK(hints(rendered(g), "B HATCH", Pal::INK));
    g.tick(kHeartbeatMs);
    g.livePet().bootHatchRemainMs = 1000;
    g.tick(2 * kHeartbeatMs);                        // the prompt blinks
    CHECK(g.hatchRevealReady() && !hints(rendered(g), "B HATCH", Pal::INK));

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

// --- Gate: an egg's prompt never rides up into a summoned menu's name ---
void test_home_egg_prompt_clears_the_menu_name() {
    int eggs = 0;
    for (const CreatureDef* c : ContentRegistry::embedded().allCreatures()) {
        if (c->stage != Stage::BootSector) continue;
        ++eggs;
        Game g{StartMode::Hatched, c->id};
        CHECK(g.petRecord().inEggPhase());
        g.livePet().bootHatchRemainMs = 1000;
        const Framebuffer ready = rendered(g);
        CHECK(hints(ready, "B HATCH", Pal::INK));
        g.livePet().bootHatchRemainMs = kBootHatchMs;
        const Framebuffer waiting = rendered(g);
        // The name's row, and the pixels between it and what the egg says.
        const int below = kLivingTop + 4 + kFontH + 3;
        CHECK(!regionDiffers(ready, waiting, 0, kLivingTop, kActiveW, below));
        int y = -1;
        CHECK(finds(waiting, "HATCHES IN", ink(), nullptr, &y) && y >= below);
    }
    CHECK(eggs > 1);
}

// --- Gate: a hungry pet's alert blinks ---
void test_home_hunger_alert_blinks() {
    Game fed{StartMode::Hatched, "paypup"}, hungry{StartMode::Hatched, "paypup"};
    hungry.model().setHunger(10);
    const auto alert = [&] {
        return rightColumnDiffers(rendered(fed), rendered(hungry), kActiveW - 24);
    };
    int shown = 0;
    for (uint32_t beat = 1; beat <= 8; ++beat) {
        fed.tick(beat * kHeartbeatMs);
        hungry.tick(beat * kHeartbeatMs);
        shown += alert();
    }
    CHECK(shown == 4);
}

// --- Gate: a walk's commentary takes the room it needs, and never a third line ---
void test_home_walk_commentary_takes_two_lines_at_most() {
    Game g{StartMode::Hatched, "paypup"};
    enterWalk(g);
    struct Case { const char* says; int lines; };
    for (const Case c : {Case{"", 2}, Case{"GOT AWAY", 3},
                         Case{"COMMENDATION CACHE - OPEN IN VAULT (A+C)", 4},
                         Case{"AAAAAAAAAAAAAAAAAA BBBBBBBBBBBBBB CCCCCCCCCCCC", 4}}) {
        g.setWalkFlavor(c.says);
        CHECK(g.exploreStatusLines() == c.lines);
    }
}

// --- Gate: the capture badge counts down the seconds it is waiting on ---
void test_home_capture_badge_counts_down() {
    Game g{StartMode::Hatched, "paypup"};
    captureHot(g);
    const auto says = [&](const char* phase, uint32_t ms) {
        char want[16];
        std::snprintf(want, sizeof(want), "%s %us", phase, static_cast<unsigned>(ms / 1000u));
        CHECK(ms >= 1000u && finds(rendered(g), want, ink()));
    };
    const AuditCapture& air = g.airwaves().capture();
    CHECK(air.phase() == AuditPhase::Hot);
    says("HOT", air.hotRemainingMs(g.nowMs()));
    uint32_t t = 0;
    while (air.phase() == AuditPhase::Hot && t < 600000u) g.tick(t += 1000);
    CHECK(air.phase() == AuditPhase::Cooldown);
    says("COOL", air.cooldownRemainingMs(g.nowMs()));
}

// --- Gate: a failing pet's plate names the rescue that is actually there ---
void test_home_failing_plate_names_the_rescue() {
    const auto dying = [](Game& g) {
        g.model().addCareMistake(kCareDying);
        g.tick(kHeartbeatMs);
        CHECK(g.petRecord().failingLeftMs() >= 0);
    };
    {
        Game g{StartMode::Hatched, "paypup"};
        dying(g);
        CHECK(finds(rendered(g), "ONLY A YUBI-COOKIE SAVES IT", ink()));
        char head[24];
        const unsigned s = static_cast<unsigned>(g.petRecord().failingLeftMs()) / 1000u;
        std::snprintf(head, sizeof(head), "FAILING - %u:%02u LEFT", s / 60u, s % 60u);
        const Framebuffer fb = rendered(g);
        int y = -1;
        CHECK(finds(fb, head, palColor(Pal::HOT), nullptr, &y));
        // Its own ground, so no backdrop shows through between the words.
        for (int py = y - 3; py < y + 2 * (kFontH + 3); ++py)
            for (const int x : {0, kActiveW - 1}) CHECK(fb.get(x, py) == palColor(Pal::PAPER));
        g.stockRack("cryptoshell");                  // nothing ARCH would buy
        CHECK(finds(rendered(g), "ONLY A YUBI-COOKIE SAVES IT", ink()));
        g.stockRack("goliauth");                     // a Daemon sells for a rescue
        CHECK(finds(rendered(g), "ARCH: SELL FOR A HOTFIX", ink()));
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
    struct Case { ExploreBadge badge; const char* says; Pal ink; };
    const Case cases[] = {{{ExploreBadgeMode::Wins, 3, 10}, "WINS 3/10", Pal::INK_DIM},
                          {{ExploreBadgeMode::BossReady}, "BOSS READY", Pal::ACCENT},
                          {{ExploreBadgeMode::Farming, 4, 10}, "FARM 4/10", Pal::CALM},
                          {{ExploreBadgeMode::Farming, 0, 10}, "FARM LOW", Pal::WARN},
                          {{ExploreBadgeMode::AutoNext, 3}, "NEXT IN 3", Pal::ACCENT},
                          {{ExploreBadgeMode::AutoNext, 0}, "NEXT NOW", Pal::ACCENT},
                          {{ExploreBadgeMode::Depth, 12}, "DEPTH 12", Pal::ACCENT}};
    for (const Case& c : cases) {
        Framebuffer fb(kActiveW, kActiveH);
        fb.clear(palColor(Pal::PAPER));
        drawExploreBadge(fb, "CITRUS 3", c.badge);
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
    Game manual{StartMode::Hatched, "paypup"};
    manual.setCareAlerts(false);
    enterWalk(manual);
    manual.liveOperator().autoProgress = false;
    CHECK(!turns(manual));
}

// --- Gate: a sub-area whose boss is waiting says so on the walk ---
void test_home_walk_badge_calls_the_boss() {
    Game g{StartMode::Hatched, "paypup"};
    enterWalk(g);
    CHECK(!finds(rendered(g), "BOSS READY", palColor(Pal::ACCENT)));
    const ExploreWalk& walk = g.exploreWalk();
    g.liveOperator().world.subBossUnlocked[walk.sector][walk.sub] = true;
    CHECK(finds(rendered(g), "BOSS READY", palColor(Pal::ACCENT)));
}

// The home screen knows its line: a worm's copies pass their byte round, and a shapeshifter
// drifts into borrowed colours.
void test_the_home_screen_runs_the_lines_own_tricks() {
    for (const char* id : {"threadbore", "cuttlefork", "paypup"}) {
        Game g{StartMode::Hatched, id};
        bool passed = false, drifted = false;
        uint32_t t = 0;
        for (int i = 0; i < 1200; ++i) {
            g.model().setHunger(100);
            g.tick(t += kHeartbeatMs);
            passed = passed || g.home().relay().hop() >= 0;
            drifted = drifted || g.home().camo().level() > 0;
        }
        CHECK(passed == (std::strcmp(id, "threadbore") == 0));
        CHECK(drifted == (std::strcmp(id, "cuttlefork") == 0));
    }
}
