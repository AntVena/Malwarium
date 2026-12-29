// test_absorb.cpp: native gates for FX_ABSORB, the dissolve that carries a glyph into
// the pet (core/render/absorb.h), and for the Wi-Fi discovery beat it pictures.
#include "test_gates.h"
#include "core/model/boss_roster.h"
#include "core/model/combat_enemy.h"

namespace {

// A 4x4 solid block on transparent, as a flat mask: the smallest sprite that has an
// inside, an edge, and a countable pixel budget.
struct TinyGlyph {
    uint8_t bits[4] = {0xF0, 0xF0, 0xF0, 0xF0};   // 4 set bits per row, MSB-first
    SpriteData s{};
    TinyGlyph() {
        s.sheetW = 4; s.h = 4; s.frameW = 4; s.frames = 1; s.rows = 1;
        s.bits = bits;
        s.ink = 0xFFFF;
    }
};

// Pixels of `ink` on the canvas: the effect's whole footprint, wherever it put them.
int inkCount(const Framebuffer& fb, Rgb565 ink) {
    int n = 0;
    for (int y = 0; y < fb.height(); ++y)
        for (int x = 0; x < fb.width(); ++x)
            if (fb.get(x, y) == ink) ++n;
    return n;
}

}  // namespace

// --- Gate: the sweep starts whole, ends empty, and leaves nothing hanging ---
// Whatever the scatter rolls: at progress 0 every opaque pixel stands where it was drawn, at 255
// the glyph is gone, and a bite that takes part of it settles on a smaller glyph with no block left
// in mid-air.
void test_absorb_sweep_endpoints() {
    TinyGlyph g;
    const Rgb565 ink = palColor(Pal::ACCENT);
    const int srcX = 10, srcY = 10, dstX = 90, dstY = 12;

    Framebuffer whole(kActiveW, kActiveH);
    whole.clear(palColor(Pal::PAPER));
    drawAbsorb(whole, {g.s, 0, srcX, srcY, 1, 1},
               {dstX, dstY, ink, /*progress=*/0, /*bite=*/255});
    CHECK(inkCount(whole, ink) == 16);            // 4x4 opaque, at 1:1, all at rest
    for (int y = 0; y < 4; ++y)
        for (int x = 0; x < 4; ++x) CHECK(whole.get(srcX + x, srcY + y) == ink);

    Framebuffer eaten(kActiveW, kActiveH);
    eaten.clear(palColor(Pal::PAPER));
    drawAbsorb(eaten, {g.s, 0, srcX, srcY, 1, 1},
               {dstX, dstY, ink, /*progress=*/255, /*bite=*/255});
    CHECK(inkCount(eaten, palColor(Pal::PAPER)) == kActiveW * kActiveH);

    // Just short of the end, what is still in the air is a scatter of fading single pixels.
    Framebuffer landing(kActiveW, kActiveH);
    landing.clear(palColor(Pal::PAPER));
    drawAbsorb(landing, {g.s, 0, srcX, srcY, 8, 1},
               {dstX, dstY, ink, /*progress=*/245, /*bite=*/255});
    const int fading = kActiveW * kActiveH - inkCount(landing, palColor(Pal::PAPER));
    CHECK(fading > 0 && fading <= 16 && inkCount(landing, ink) == 0);

    // A half bite, run to the end of its sweep: some of the glyph is gone, some is
    // still standing, and the count is stable. Nothing is still travelling.
    Framebuffer bitten(kActiveW, kActiveH);
    bitten.clear(palColor(Pal::PAPER));
    drawAbsorb(bitten, {g.s, 0, srcX, srcY, 1, 1},
               {dstX, dstY, ink, /*progress=*/255, /*bite=*/128});
    const int left = inkCount(bitten, ink);
    CHECK(left > 0 && left < 16);
    for (int y = 0; y < 4; ++y)
        for (int x = 0; x < 4; ++x) {
            const Rgb565 c = bitten.get(srcX + x, srcY + y);
            CHECK(c == ink || c == palColor(Pal::PAPER));   // at rest, or gone
        }
    CHECK(inkCount(bitten, ink) == left);   // and it is where the glyph was, only

    // A bite of nothing never moves a pixel, at any point in the sweep: the glyph the
    // pet declines has to sit perfectly still, shiver included.
    for (uint8_t p : {uint8_t{0}, uint8_t{128}, uint8_t{255}}) {
        Framebuffer declined(kActiveW, kActiveH);
        declined.clear(palColor(Pal::PAPER));
        drawAbsorb(declined, {g.s, 0, srcX, srcY, 1, 1}, {dstX, dstY, ink, p, /*bite=*/0});
        CHECK(inkCount(declined, ink) == 16);
        for (int y = 0; y < 4; ++y)
            for (int x = 0; x < 4; ++x) CHECK(declined.get(srcX + x, srcY + y) == ink);
    }
}

// --- Gate: the phase clock brackets the window and the flash follows the bite ---
void test_absorb_phase_clock() {
    // Before it opens, nothing has moved and nothing is lit.
    for (int b = 0; b <= 2; ++b) {
        const AbsorbPhase p = absorbPhase(b, /*startBeat=*/3, kAbsorbBeats);
        CHECK(p.progress == 0);
        CHECK(p.flash == 0);
    }
    // Monotonic across the window, and finished at its close.
    int last = -1;
    for (int b = 3; b <= 3 + kAbsorbBeats; ++b) {
        const AbsorbPhase p = absorbPhase(b, 3, kAbsorbBeats);
        CHECK(static_cast<int>(p.progress) >= last);
        last = p.progress;
    }
    CHECK(absorbPhase(3 + kAbsorbBeats, 3, kAbsorbBeats).progress == 255);

    // The swallow lands on the closing beat and is an ember, then nothing, after it:
    // a screen that lingers settles rather than staying the wrong colour.
    const uint8_t landed = absorbPhase(3 + kAbsorbBeats, 3, kAbsorbBeats).flash;
    const uint8_t ember = absorbPhase(4 + kAbsorbBeats, 3, kAbsorbBeats).flash;
    CHECK(landed > 0);
    CHECK(ember < landed);
    CHECK(absorbPhase(3 + kAbsorbBeats + 8, 3, kAbsorbBeats).flash == 0);

    // A smaller mouthful flashes less, and a declined glyph never flashes at all.
    CHECK(absorbPhase(3 + kAbsorbBeats, 3, kAbsorbBeats, 96).flash < landed);
    for (int b = 0; b <= 3 + kAbsorbBeats + 4; ++b)
        CHECK(absorbPhase(b, 3, kAbsorbBeats, 0).flash == 0);
}

// --- Gate: a glyph resting right on the mouth still goes ---
void test_absorb_from_on_the_mouth() {
    const SpriteData& s = ASSET_SPR_PET_TADPOLL;
    const PlacedSprite at{s, 0, 60, 60, 1, 1};
    const auto sweep = [&](uint8_t progress) {
        return drawn([&](Framebuffer& fb) {
            drawAbsorb(fb, at, {at.x + at.w() / 2, at.y + at.h() / 2, palColor(Pal::INK),
                                progress, /*bite=*/255});
        });
    };
    CHECK(!sameFrame(sweep(0), sweep(120)));
    CHECK(sameFrame(sweep(255), drawn([](Framebuffer&) {})));
}

// --- Gate: a rival's kit picks which dissolve closes the fight ---
//
// The outro says "this one had something you haven't got", so the INNATE move, which every tier-1
// malbeast swings, counts as owned. Owned and SLOTTABLE are separate for it: the 'Pedia and the
// drop filter count it, and no equip slot can be spent on what an empty one falls back to.
void test_combat_outro_kind() {
    Game g{StartMode::Hatched};

    // The tier-1 roster fields the innate default and nothing else: already known.
    g.startDummyFight(Combat::Stakes::Safe);
    const MoveLoadout& kit = g.petRecord().moves;
    CHECK(kit.defaultMove() != nullptr);
    CHECK(kit.owns(kit.defaultMove()));       // owned: it is a move this pet has
    CHECK(kit.isInnate(kit.defaultMove()));   // ...and never a slot's occupant
    const std::vector<const MoveDef*> pickable =
        ownedMoveList(ContentRegistry::embedded(), kit,
                      {MoveDef::Kind::Attack, Stage::Daemon, nullptr, /*slot=*/0,
                       MoveListScope::AllOwned});
    for (const MoveDef* m : pickable) CHECK(!kit.isInnate(m->id));

    // The dummy standing in front of it swings that default and nothing else, so it is
    // the shape the selector must call KNOWN however the fight goes.
    CHECK(!g.rivalFieldsUnknownMove());

    // The same of a real WILD, on its own Game since the sim fight is still up. A wild always
    // fields a move outside the default and owned sets: its area hands every malbeast its own
    // Attack.
    Game w{StartMode::Hatched};
    walkToEncounter(w);
    CHECK(w.nav() == Game::Nav::Combat);      // the rest reads the fight it reached
    CHECK(w.rivalFieldsUnknownMove());
    const MoveLoadout& wild = w.petRecord().moves;
    bool sawUnknown = false, sawKnown = false;
    for (const MoveDef* m : w.combat().enemy().moves) {
        if (!m || !m->id) continue;
        if (std::strcmp(m->id, wild.defaultMove()) == 0 || wild.owns(m->id)) sawKnown = true;
        else sawUnknown = true;
    }
    CHECK(w.rivalFieldsUnknownMove() == sawUnknown);
    CHECK(sawKnown);                          // the innate jab, on the owned side of it

    // Granting every move the rival fields must flip the answer: that is the whole
    // mechanism, and it is what makes a farmed-out opponent stop advertising itself.
    for (const MoveDef* m : w.combat().enemy().moves)
        if (m && m->id) w.livePet().moves.grant(m->id);
    CHECK(!w.rivalFieldsUnknownMove());
}

// --- Gate: the KIT page's prize marks are the drop roll's own answer ---
// A "+" on a rival's move promises that beating this could teach it, so the mark and the roll must
// read one predicate (canLearn). The outro's dissolve is the same mask asked for a yes or no.
void test_rival_prize_mask_matches_the_drop_filter() {
    Game g{StartMode::Hatched};
    walkToEncounter(g);
    CHECK(g.nav() == Game::Nav::Combat);

    // Derived from the pet's own public state rather than by calling the filter the mask
    // is built from, which would only prove the loop runs: a move is a prize when this
    // pet does not already own it and is not barred from it by line.
    const MoveLoadout& kitOwned = g.petRecord().moves;
    const char* petLine = g.pet() ? g.pet()->line : nullptr;
    auto isPrize = [&](const MoveDef* m) {
        if (!m || kitOwned.owns(m->id)) return false;
        return !m->line || (petLine && std::strcmp(m->line, petLine) == 0);
    };

    const uint32_t mask = g.rivalTeachableMoveMask();
    const std::vector<const MoveDef*>& kit = g.combat().enemy().moves;
    CHECK(!kit.empty());
    int marked = 0;
    for (size_t i = 0; i < kit.size(); ++i) {
        const bool bit = RivalPrizes{mask}.marked(i);
        CHECK(bit == isPrize(kit[i]));
        if (bit) ++marked;
    }
    CHECK(marked > 0);                        // a wild always fields its area's Attack
    CHECK(g.rivalFieldsUnknownMove() == (mask != 0));
    // The pet's own block is never marked, which is what {} at the call site means: a
    // fighter owns everything it fields, so every bit of an empty mask must read false.
    for (size_t i = 0; i < kit.size(); ++i) CHECK(!RivalPrizes{}.marked(i));

    // Learning the kit empties the mask: the mark is a standing fact about THIS pet,
    // not about the rival, so a farmed-out opponent stops advertising itself.
    for (const MoveDef* m : kit)
        if (m && m->id) g.livePet().moves.grant(m->id);
    CHECK(g.rivalTeachableMoveMask() == 0);

    // A fight the world does not let a pet learn from marks nothing, however tempting the
    // rival's kit: a Sim prop rolls no drop, so a "+" there would be an offer nothing can
    // honour. The lethal dummy is the probe worth using: it swings Packet Storm, which a
    // Ransomware-line pet genuinely does not own, so an ungated mask would light up.
    Game sim{StartMode::Hatched};
    sim.startLethalFight(Combat::Stakes::Safe);
    bool simRivalHasUnowned = false;
    for (const MoveDef* m : sim.combat().enemy().moves)
        if (m && !sim.petRecord().moves.owns(m->id)) simRivalHasUnowned = true;
    CHECK(simRivalHasUnowned);                // the probe is live...
    CHECK(sim.rivalTeachableMoveMask() == 0); // ...and the gate still refuses it
}

// --- Gate: a KIT row fits the panel it is drawn in ---
//
// A row that overruns scrolls, so it still LOOKS drawn: the name stops mid-word against the number.
// So the budget is asserted over the generic pool, which is what a wild or a boss fields. A line
// move can be longer, and only reaches this page on another operator's pet.
void test_combat_kit_row_fits_the_panel() {
    // The row's own geometry, from drawCombat's stat panel: text runs from textX to
    // textR, a move row carries no indent of its own (its gutter is the indent), and
    // pairRow keeps a 4px gap before the value.
    constexpr int kTextX = 16, kTextR = kActiveW - 16, kIndent = 0, kGap = 4;
    int checked = 0;
    for (int i = 0; i < kMovesCount; ++i) {
        const MoveDef& m = kMoves[i];
        if (m.line) continue;                 // line kits reach this page only in a duel
        ++checked;
        char label[44];
        std::snprintf(label, sizeof(label), "+ %s %s", moveKindTag(m.kind),
                      m.displayName);
        char pw[8];
        std::snprintf(pw, sizeof(pw), "%d", m.power);
        const int room = (kTextR - textWidth(pw)) - (kTextX + kIndent) - kGap;
        CHECK(textWidth(label) <= room);
    }
    CHECK(checked > 20);                      // guard against a vacuous pass
}

// --- Gate: the KIT page holds the widest kit the game can put in front of a player ---
//
// A row that would overrun the panel's box DECLINES to draw, and the rows lost are the last ones,
// the boss's own signature moves. So this has to be passed by a boss growing a third `teaches`, or
// an area declaring a wild pair the rival also carries.
void test_combat_kit_page_holds_the_widest_boss() {
    int widest = 0;
    const char* worst = "";
    auto consider = [&](const BossGauntlet& g) {
        for (const CombatEnemy& e : g.rounds)
            if (static_cast<int>(e.moveIds.size()) > widest) {
                widest = static_cast<int>(e.moveIds.size());
                worst = e.name;
            }
    };
    for (int a = 0; a < kExplSectors; ++a) {
        for (int s = 0; s < kExplSubAreas; ++s) consider(subAreaBoss(a, s));
        consider(areaBoss(a));
    }
    CHECK(widest > 0 && worst[0]);           // the sweep actually found something
    // What the page spends its rows on: the rival's name-and-Health row, one row per
    // move, the Exploit an arena rival may be carrying, and the legend under a marked
    // list. Nothing on this page belongs to the local pet: its moves are on the A+C
    // command picker, which is where they are chosen from.
    const int rowsNeeded = 1 + widest + 1 + 1;
    CHECK(rowsNeeded <= kCombatPanelRows);
}

// --- Gate: the Wi-Fi event's discovery beat reports which of the four it was ---
//
// The screen turns NetDiscovery into how far the pet eats the network glyph, so
// the VALUE has to track the same four outcomes the flavour sentence does, otherwise
// a player could be told one thing in words and shown another.
void test_wifi_discovery_kind() {
    Game g{StartMode::Hatched};
    const auto announces = [&](const char* banner) {
        const WifiEvent& ev = *g.wifiEvent();
        return titled(rendered(g), kAreaList[g.exploreWalk().sector]->name) &&
               says(g, banner, Pal::ACCENT) && says(g, ev.outcomeLine(), Pal::INK_DIM);
    };
    const uint8_t bssid[6] = {0x02, 0x00, 0x00, 0x00, 0x00, 0x01};

    // A BSSID the ledger has never held is genuinely new: the one that pays, and the
    // one the pet eats whole.
    queueAndReachWifiEvent(g, bssid, "THE_PROMISED_LAN");
    CHECK(g.wifiEvent()->discovery == NetDiscovery::New);
    CHECK(announces("NEW WI-FI NETWORK"));
    CHECK(anyNonPaper(rendered(g), kMargin, 32, kActiveW - kMargin, 32 + kFontH));
    resolveWifiEventToIdle(g);

    // Seen again while it sits at the head of the favourites: home turf, no reward,
    // and a glyph the pet leaves standing.
    queueAndReachWifiEvent(g, bssid, "THE_PROMISED_LAN");
    CHECK(g.wifiEvent()->discovery == NetDiscovery::HomeTurf);
    CHECK(announces("HOME TURF"));
    resolveWifiEventToIdle(g);

    // Crowded out of the top favourites by networks it has seen far more of, the same
    // repeat visit is merely fond: a smaller reward, and a smaller bite.
    const uint64_t key = 0x02'00'00'00'00'01ull;
    for (int i = 0; i < kNetDiscoveryTopFavoritesCount + 2; ++i)
        g.airwaves().rememberNetwork(key + 0x100ull * (i + 1), "NEIGHBOUR", 20 + i);
    queueAndReachWifiEvent(g, bssid, "THE_PROMISED_LAN");
    CHECK(g.wifiEvent()->discovery == NetDiscovery::Fond);
    CHECK(announces("A KNOWN NETWORK"));
    resolveWifiEventToIdle(g);

    // With the queue drained, the next event has nothing to find and shows no glyph.
    walkToWifiEvent(g);
    CHECK(g.nav() == Game::Nav::Wifi);
    CHECK(g.wifiEvent()->discovery == NetDiscovery::None);
    CHECK(announces("QUIET AIR"));

    // It plays itself out, and a press starts that wait again.
    uint32_t t = 0;
    for (const bool pressed : {true, false}) {
        for (int i = 1; i < kExploreRevealHoldBeats; ++i) g.tick(t += kHeartbeatMs);
        CHECK(g.nav() == Game::Nav::Wifi);
        if (pressed) tapA(g);
    }
    for (int i = 0; i < 4; ++i) g.tick(t += kHeartbeatMs);
    CHECK(g.nav() != Game::Nav::Wifi);
}
