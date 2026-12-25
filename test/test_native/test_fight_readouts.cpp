// test_fight_readouts.cpp: native gates for the fight screen's readouts, the words and
// numbers around the stage: the gauges, the header, the last-move line, the verdict, and the
// two boxes B and A+C open (core/ui/combat_screen.h). Each is looked for in the drawn frame.
//
// One slice of the native suite; see test_gates.h for the shared fixtures and
// test_main.cpp for the roster that runs these.
#include "fight_bout.h"
#include "test_gates.h"

#include "core/model/flock.h"
#include "core/ui/swarm_view.h"

namespace {

// Whether `words` stand on the row at `y`.
bool onRow(const Framebuffer& fb, const std::string& words, Pal ink, int y) {
    int at = -1;
    return finds(fb, words.c_str(), palColor(ink), nullptr, &at) && at == y;
}

// Whether two pieces of text share a row.
bool beside(const Framebuffer& fb, const std::string& a, Pal inkA, const std::string& b,
            Pal inkB) {
    int y = -1;
    return finds(fb, a.c_str(), palColor(inkA), nullptr, &y) && onRow(fb, b, inkB, y);
}

// A bout the local pet comes to already hurt.
Combat limping(const Bout& b, int health) {
    Combat c;
    Combat::Terms t{Combat::Stakes::Safe, 7};
    t.carryHealth = health;
    c.begin(b.player, b.enemy, t);
    return c;
}

template <typename Until>
bool stepUntil(Combat& c, Until until) {
    for (int i = 0; i < 80; ++i) {
        c.step();
        if (until(c)) return true;
    }
    return false;
}

}  // namespace

// --- Gate: the pet's Health changes colour as it runs out ---
void test_fight_gauge_warns_as_health_falls() {
    Bout b;
    const auto ink = [&](int health) {
        return b.draw(limping(b, health)).get(kCombatGaugeX + 4, kCombatLocalGaugeY + 4);
    };
    CHECK(ink(100) == ink(51) && ink(50) == ink(21) && ink(20) == ink(8));
    // A sliver of a deep pool is still something left.
    b.player.maxHealth = 400;
    CHECK(ink(1) == ink(80));
    b.player.maxHealth = 100;
    CHECK(ink(51) != ink(50) && ink(21) != ink(20) && ink(51) != ink(20));
}

// --- Gate: each Health row carries its own fighter's number ---
void test_fight_gauges_read_their_own_fighter() {
    Bout b;
    b.enemy.maxHealth = 90;
    Combat c = limping(b, 63);
    CHECK(stepUntil(c, [](const Combat& f) { return f.enemy().health < 90; }));
    const Framebuffer fb = b.draw(c);
    CHECK(onRow(fb, fmt("%d", c.enemy().health), Pal::INK, kCombatRivalGaugeY + 1));
    CHECK(onRow(fb, fmt("%d", c.player().health), Pal::INK, kCombatLocalGaugeY));
}

// --- Gate: more than one Exploit is counted, down to the ones left ---
void test_fight_header_counts_the_exploits_left() {
    const Rgb565 ink = palColor(Pal::INK);
    Bout b;
    CHECK(!finds(b.draw(), "x1", ink));          // a single one is the pip alone
    b.exploits = 3;
    Combat c = b.fight();
    CHECK(finds(b.draw(c), "x3", ink));
    c.openOverride({}, {}, {});
    c.commitOverride();
    CHECK(finds(b.draw(c), "x2", ink) && !finds(b.draw(c), "x3", ink));
}

// --- Gate: a blow being wound up is named, with the turns it has left ---
//
// Both on the rival's own line over the stage and on the last-move line, where the dots say
// the move has not landed yet.
void test_fight_windup_is_named() {
    Bout b;
    b.enemy = mkCombatant(content(), "RIVAL", 400, 30, {"runaway_fork"});
    b.player.maxHealth = 400;
    Combat c = b.fight();
    CHECK(stepUntil(c, [](const Combat& f) {
        return f.enemy().channelMoveIdx >= 0 && f.lastWasCharge();
    }));
    const Framebuffer fb = b.draw(c);
    const char* move = b.enemy.moves[0]->displayName;
    CHECK(finds(fb, fmt("WINDUP %s %d", move, c.enemy().channelLeft).c_str(),
                palColor(Pal::WARN)));
    CHECK(finds(fb, fmt(": %s...", c.lastMoveName()).c_str(), palColor(Pal::INK_DIM)));
}

// --- Gate: the last-move line says whose move it was ---
void test_fight_last_move_names_who_made_it() {
    Bout b;
    b.player.maxHealth = b.enemy.maxHealth = 400;
    for (const bool byPlayer : {true, false}) {
        Combat c = b.fight();
        CHECK(stepUntil(c, [&](const Combat& f) { return f.lastByPlayer() == byPlayer; }));
        const std::string said = fmt("%s: %s", byPlayer ? "YOU" : "RIVAL", c.lastMoveName());
        CHECK(finds(b.draw(c), said.c_str(), palColor(Pal::INK_DIM)));
    }
}

// --- Gate: a fight walked away from is neither won nor lost ---
void test_fight_fled_says_so() {
    Bout b;
    Combat c = b.fight();
    c.flee();
    CHECK(c.outcome() == Combat::Outcome::Fled);
    CHECK(finds(b.draw(c), "DISENGAGED", palColor(Pal::INK)));
}

// --- Gate: a hit the ransom holds is not told as damage taken ---
void test_fight_held_hit_reads_as_held() {
    Bout b;
    b.player.setLine(content(), "ransomware");
    b.player.stage = Stage::BootSector;
    b.player.maxHealth = 400;
    b.player.ransomArmed = true;
    b.enemy.speed = 20;
    Combat c = b.fight();
    CHECK(stepUntil(c, [](const Combat& f) { return f.lastRansomed(); }));
    const Framebuffer fb = b.draw(c);
    CHECK(finds(fb, fmt("HELD %d", c.lastDamage()).c_str(), palColor(Pal::CALM)));
    CHECK(!finds(fb, fmt("-%d", c.lastDamage()).c_str(), palColor(Pal::HOT)));
}

// --- Gate: a wall being spent shows how far the pet leans into it ---
void test_fight_shield_shows_the_frenzy() {
    const auto ribs = [](int pool, int peak) {
        Bout b;
        b.player.shieldHp = pool;
        b.player.phishShieldPeak = peak;
        const Framebuffer leaning = b.draw();
        b.player.phishShieldPeak = 0;
        const Framebuffer calm = b.draw();
        const int y = kCombatLocalPassiveY + kCombatLocalPassiveH / 2;
        int n = 0;
        for (int x = kCombatGaugeX; x < kCombatGaugeX + kCombatGaugeW; ++x)
            n += leaning.get(x, y) != calm.get(x, y);
        return n;
    };
    const int fullLean = 100 * kPhishFrenzyLeanFullMult;
    CHECK(ribs(90, 100) == 0);
    CHECK(ribs(90, 105) == 1 && ribs(90, 150) == 2);
    // The lean holds until the wall is gone, so every rib of it does too.
    for (const int pool : {90, 40, 1}) CHECK(ribs(pool, fullLean) == 4);
}

// --- Gate: the VS page holds each fighter to its own column ---
void test_fight_vs_page_cells_say_what_they_mean() {
    Bout b;
    b.player.guard = 5;
    b.enemy.guard = 7;                  // spent before it could be read, so never shown
    b.enemy.dotPerTurn = 3;
    b.enemy.dotTurnsLeft = 4;
    b.enemy.ransomPool = 12;
    b.enemy.ransomTurnsLeft = 2;
    const CombatVsGrid g = combatVsGrid(b.player, b.enemy);
    const auto row = [&](CombatVsKind kind, const char* local, const char* rival) {
        for (int i = 0; i < g.n; ++i)
            if (g.r[i].kind == kind)
                return !std::strcmp(g.r[i].local, local) && !std::strcmp(g.r[i].rival, rival);
        return false;
    };
    CHECK(row(CombatVsKind::Guard, "5", ""));
    CHECK(row(CombatVsKind::Dot, "", "3x4"));
    CHECK(row(CombatVsKind::Ransom, "", "12/2"));

    b.v.statPage = 1;
    const Framebuffer fb = b.draw();
    CHECK(finds(fb, "VS 1/2", palColor(Pal::INK)));
    CHECK(beside(fb, "DOT", Pal::INK_DIM, "-", Pal::INK_DIM));    // a dash, never a gap
}

// --- Gate: a rival in trouble reads as one on both pages ---
void test_fight_panel_marks_a_failing_rival() {
    Bout b;
    b.v.sides.localIsEnemySide = true;   // the limping fighter is the one opposite
    const Combat c = limping(b, 10);
    b.v.statPage = 1;
    CHECK(finds(b.draw(c), "10/100", palColor(Pal::HOT)));
    b.v.statPage = 2;
    CHECK(finds(b.draw(c), "HP 10/100", palColor(Pal::HOT)));
    CHECK(finds(b.draw(c), "KIT 2/2", palColor(Pal::INK)));
}

// --- Gate: a move that becomes whatever it rolls never claims a power ---
//
// On the rival's KIT page and on the operator's own list, which also offers the last roll to
// keep.
void test_fight_wildcard_has_no_power_to_print() {
    const MoveDef* wild = content().move("register_rename");
    CHECK(wild && moveIsWildcard(*wild));
    Bout b;
    for (Combatant* f : {&b.player, &b.enemy}) {
        f->maxHealth = 400;
        f->moves = {wild};
        f->chainFollow.assign(1, nullptr);
        f->polymorphic = true;
        f->wildPools.assign(1, WildPool{});
        f->wildPools[0].rows = {content().move("quick_jab"), content().move("checksum_guard")};
        f->wildPools[0].genericEnd = f->wildPools[0].lineAEnd = 2;
    }
    b.v.statPage = 2;
    Combat c = b.fight();
    CHECK(beside(b.draw(c), fmt("  %s %s", moveKindTag(wild->kind), wild->displayName),
                 Pal::INK_DIM, "-", Pal::INK_DIM));

    CHECK(stepUntil(c, [](const Combat& f) { return f.overrideLockCount() == 1; }));
    c.openOverride({}, {}, {});
    // An open picker is what the box shows, whichever page was up.
    CHECK(finds(b.draw(c), "EXPLOIT", palColor(Pal::INK)));
    CHECK(!finds(b.draw(c), "KIT 2/2", palColor(Pal::INK)));
    c.enterOverrideBand();
    CHECK(beside(b.draw(c), wild->displayName, Pal::ACCENT,
                 fmt("%s -", moveKindTag(wild->kind)), Pal::INK_DIM));
    CHECK(finds(b.draw(c), overrideBandName(OverrideBand::Move), palColor(Pal::INK)));
    c.cancelOverride();
    c.openOverride({}, {}, {});
    while (c.overrideBandAt(c.overrideBandPick()) != OverrideBand::Lock) c.cycleOverride();
    c.enterOverrideBand();
    CHECK(finds(b.draw(c), "LOCK", palColor(Pal::INK_DIM)));
}

// --- Gate: a lost copy comes apart beside the worm that lost it ---
void test_fight_lost_copy_dies_on_its_own_side() {
    Bout b;
    b.player = mkCombatant(content(), "PET", 400, 10, {"checksum_guard"});
    b.player.setLine(content(), "worm");
    b.player.stage = Stage::Daemon;
    b.player.wormReplicas[b.player.wormReplicaCount++] = {false, 1, 1, 4};
    b.enemy = mkCombatant(content(), "RIVAL", 400, 13, {"buffer_overflow"});
    // Seats with nobody drawn in them, so the copies are all that moves on the shelf.
    b.v.playerSprite = b.v.enemySprite = nullptr;
    const CombatStage st = combatStage(nullptr, nullptr);
    Combat c = b.fight();
    CHECK(stepUntil(c, [](const Combat& f) { return f.lastWormKill().happened; }));
    CHECK(c.lastWormKill().onPlayer);
    const auto at = [&](int beat) {
        b.v.hitBeat = beat;
        return b.draw(c);
    };
    const int y0 = kCombatSpriteShelf - 8, y1 = kCombatSpriteShelf;
    CHECK(regionDiffers(at(1), at(30), 0, y0, st.laneX, y1));
    CHECK(!regionDiffers(at(1), at(30), st.rivalX, y0, kActiveW, y1));
}

// --- Gate: a flock is knocked back like any other fighter ---
void test_fight_struck_flock_is_knocked_back() {
    Bout b;
    b.v.enemySprite = nullptr;
    Flock flock;
    flock.reset(kFlockMax, kSwarmSeatW, kSwarmSeatH);
    const SwarmView body = swarmViewOf(flock);
    b.enemy.maxHealth = 400;
    Combat c = b.fight();
    CHECK(stepUntil(c, [](const Combat& f) {
        return f.lastWasStrike() && f.lastByPlayer() && f.lastDamage() > 0;
    }));
    // Everything the flock puts on the stage, found against the same beat without it.
    const auto rightEdge = [&](int beat) {
        b.v.hitBeat = beat;
        b.v.rivalSwarm = &body;
        const Framebuffer there = b.draw(c);
        b.v.rivalSwarm = nullptr;
        const Framebuffer gone = b.draw(c);
        int x = kActiveW - 1;
        while (x > 0 && !regionDiffers(there, gone, x, 0, x + 1, kCombatSpriteShelf)) --x;
        return x;
    };
    CHECK(rightEdge(30) > 0 && rightEdge(0) > rightEdge(30));
}
