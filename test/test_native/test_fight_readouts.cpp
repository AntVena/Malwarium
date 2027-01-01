// test_fight_readouts.cpp: native gates for the fight screen's readouts, the words and
// numbers around the stage: the gauges, the header, the last-move line, the verdict, and the
// two boxes B and A+C open (core/ui/combat_screen.h). Each is looked for in the drawn frame.
#include "fight_bout.h"
#include "test_gates.h"

#include "core/model/flock.h"
#include "core/ui/swarm_view.h"

namespace {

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
    c.openPicker({}, {}, {});
    c.commitPick();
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

// --- Gate: a run that fails says so, until the next turn ---
void test_fight_failed_run_says_so() {
    Bout b;
    b.player.maxHealth = b.enemy.maxHealth = 400;
    bool sawOne = false;
    for (uint32_t seed = 1; seed < 40 && !sawOne; ++seed) {
        Combat c;
        c.begin(b.player, b.enemy, {Combat::Stakes::Live, seed});
        c.flee();
        if (c.outcome() != Combat::Outcome::Ongoing) continue;
        sawOne = true;
        CHECK(finds(b.draw(c), "NO ESCAPE", palColor(Pal::WARN)));
        CHECK(finds(b.draw(c), fmt(": %s", c.lastMoveName()).c_str(), palColor(Pal::INK_DIM)));
        c.step();
        CHECK(!finds(b.draw(c), "NO ESCAPE", palColor(Pal::WARN)));
    }
    CHECK(sawOne);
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

// --- Gate: a collected ransom floats what it cost over both pets ---
void test_fight_collected_ransom_costs_both_on_screen() {
    Bout b;
    b.player.maxHealth = b.enemy.maxHealth = 400;
    b.player.stackDefenseBonus = 100;
    b.player.ransomPool = 80;
    b.player.ransomTurnsLeft = 1;
    Combat c = b.fight();
    CHECK(stepUntil(c, [](const Combat& f) { return f.lastBacklash().from == Backlash::From::Ransom; }));
    const Framebuffer fb = b.draw(c);
    CHECK(c.lastDamage() == 120 && c.lastBacklash().cost == 40);
    CHECK(finds(fb, "-120", palColor(Pal::HOT)) && finds(fb, "-40", palColor(Pal::HOT)));
}

// --- Gate: a blow turned on its maker says so, over the pet that took it ---
void test_fight_backdoor_blow_lands_on_its_maker_on_screen() {
    Bout b;
    b.player.maxHealth = b.enemy.maxHealth = 400;
    b.player.linePassives = linePassives(LinePassive::Backdoor);
    b.player.mods.arm(ModEffect::BackdoorFoothold, kBackdoorMarks);
    b.enemy.speed = 90;
    Combat c = b.fight();
    CHECK(stepUntil(c, [](const Combat& f) {
        return f.lastBacklash().from == Backlash::From::Backdoor;
    }));
    const Framebuffer fb = b.draw(c);
    const std::string cost = fmt("-%d", c.lastBacklash().cost);
    CHECK(finds(fb, "BACKDOORED", palColor(Pal::INK_DIM)));
    CHECK(finds(fb, cost.c_str(), palColor(Pal::HOT)));
}

// --- Gate: a con shows how far it has run, and says when it ends ---
void test_fight_shield_shows_the_con() {
    const auto pips = [](LinePassives line, int trust, int thickPct = 900) {
        Bout b;
        b.player.shieldHp = 40;
        b.player.bubbleThickPct = thickPct;
        b.player.linePassives = line;
        b.player.trust = trust;
        const Framebuffer fb = b.draw();
        int lit = 0, unlit = 0;
        const int y = kCombatLocalPassiveY + kCombatLocalPassiveH / 2;
        for (int x = kCombatGaugeX + kCombatGaugeW; x < kActiveW; ++x) {
            lit += fb.get(x, y) == palColor(Pal::ACCENT);
            unlit += fb.get(x, y) == palColor(Pal::INK_DIM);
        }
        return std::make_pair(lit, unlit);
    };
    const LinePassives lure = linePassives(LinePassive::Lure);
    const int one = pips(lure, 1).first;
    CHECK(one > 0 && pips(lure, 0) == std::make_pair(0, 3 * one));
    CHECK(pips(lure, 3) == std::make_pair(3 * one, 0));
    CHECK(pips(0, 0) == std::make_pair(0, 0));
    CHECK(pips(lure, 2, 0) == std::make_pair(0, one));    // overfull: kept, and not being paid

    Bout hot;
    hot.player.linePassives = lure;
    hot.player.shieldHp = 40;
    hot.player.bubbleThickPct = 900;
    hot.player.trust = 2;
    hot.player.conDoubled = true;
    const Framebuffer doubled = hot.draw();
    int hotPips = 0;
    for (int x = kCombatGaugeX + kCombatGaugeW; x < kActiveW; ++x)
        hotPips += doubled.get(x, kCombatLocalPassiveY + kCombatLocalPassiveH / 2) ==
                   palColor(Pal::HOT);
    CHECK(hotPips == 2 * one);

    // With the bubble down the same three count the turns to the next, in the bubble's own colour.
    const auto wait = [&](int backIn) {
        Bout b;
        b.player.linePassives = lure;
        b.player.bubbleBackIn = backIn + 1;           // the bell counts one
        const Framebuffer fb = b.draw();
        int lit = 0;
        const int y = kCombatLocalPassiveY + kCombatLocalPassiveH / 2;
        for (int x = kCombatGaugeX + kCombatGaugeW; x < kActiveW; ++x)
            lit += fb.get(x, y) == palColor(Pal::TEAM_BLUE);
        return lit;
    };
    CHECK(wait(3) == 0 && wait(2) == one && wait(1) == 2 * one);

    // Said on the con man's own side, though the hit was soaked whole.
    for (const bool mine : {true, false}) for (const bool covered : {true, false}) {
        const char* const word = covered ? "NOT ME" : "FOUND OUT";
        Bout b;
        Combatant& con = mine ? b.player : b.enemy;
        Combatant& mark = mine ? b.enemy : b.player;
        con = mkCombatant(content(), "CON", 400, 1, {"checksum_guard"});
        con.linePassives = lure;
        con.shieldHp = 6;                             // a jab's worth
        con.trust = 2;
        con.conCovered = covered;
        mark = mkCombatant(content(), "MARK", 400, 20, {"quick_jab"});
        Combat c = b.fight();
        CHECK(stepUntil(c, [](const Combat& f) { return f.lastFoundOut().happened; }));
        CHECK(c.lastFoundOut().onPlayer == mine && c.lastDamage() == 0);
        b.v.hitBeat = 1;
        CHECK(finds(b.draw(c), word, palColor(Pal::WARN)));
        b.v.hitBeat = 30;
        CHECK(!finds(b.draw(c), word, palColor(Pal::WARN)));
    }
}

// --- Gate: a sleeper waking is said over the pet that sat still ---
void test_fight_a_sleeper_says_it_woke() {
    for (const bool mine : {true, false}) {
        Bout b;
        Combatant& trojan = mine ? b.player : b.enemy;
        Combatant& quiet = mine ? b.enemy : b.player;
        trojan = mkCombatant(content(), "TROJAN", 400, 20, {"sleeper_dropper"});
        quiet = mkCombatant(content(), "QUIET", 400, 20, {"checksum_guard"});
        Combat c = b.fight();
        CHECK(stepUntil(c, [](const Combat& f) { return f.lastSleeperWoke().happened; }));
        CHECK(c.lastSleeperWoke().onPlayer != mine);
        b.v.hitBeat = 1;
        int x = 0;
        CHECK(finds(b.draw(c), "SLEEPER", palColor(Pal::WARN), &x));
        CHECK((x > kActiveW / 2) == mine);
    }
}

// --- Gate: a move a ransom holds is named as it goes, and marked where moves are listed ---
void test_fight_a_held_move_says_so() {
    for (const bool mine : {true, false}) {
        Bout b;
        Combatant& holder = mine ? b.player : b.enemy;
        Combatant& owner = mine ? b.enemy : b.player;
        holder = mkCombatant(content(), "HOLDER", 400, 1, {"checksum_guard"});
        holder.linePassives = linePassives(LinePassive::RansomNote);
        holder.ransomArmed = true;
        owner = mkCombatant(content(), "OWNER", 400, 20, {"quick_jab", "data_rot"});
        Combat c = b.fight();
        CHECK(stepUntil(c, [](const Combat& f) { return f.lastProvoked().held[0] != nullptr; }));
        b.v.hitBeat = 1;
        CHECK(finds(b.draw(c), "LOCKED Data Rot", palColor(Pal::CALM)));
        if (mine) {
            b.v.statPage = 2;
            CHECK(finds(b.draw(c), "LOCKED", palColor(Pal::CALM)));
        } else {
            c.openPicker();
            c.picker().enterBand();
            CHECK(finds(b.draw(c), "LOCKED", palColor(Pal::INK_DIM)));
        }
    }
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

// --- Gate: an armed Exploit has a row under the grid, whoever holds it ---
void test_fight_vs_page_rows_whoever_is_armed() {
    for (const bool rivals : {false, true}) {
        Bout b;
        b.v.statPage = 1;
        (rivals ? b.enemy : b.player).crewExploit = {CrewExploitKind::NegateNextHits, 2};
        char armed[16];
        crewExploitLabel(armed, sizeof(armed), CrewExploitKind::NegateNextHits, 2);
        const Framebuffer fb = b.draw();
        int y = 0, last = 0;
        CHECK(finds(fb, fmt("%s  %s", rivals ? "ENEMY" : "YOU", armed).c_str(),
                    palColor(Pal::ACCENT), nullptr, &y));
        CHECK(!finds(fb, rivals ? "YOU  " : "ENEMY  ", palColor(Pal::ACCENT)));
        // The rule between them has a line to itself.
        CHECK(finds(fb, "SPD", palColor(Pal::INK_DIM), nullptr, &last));
        int rules = 0;
        for (int row = last + kFontH; row < y; ++row) {
            int run = 0;
            for (int x = 16; x < kActiveW - 16; ++x)
                run += fb.get(x, row) == palColor(Pal::PAPER);
            rules += run == kActiveW - 32;
        }
        CHECK(rules == 1);
    }
}

// --- Gate: a kit deeper than the box says how many moves are missing ---
void test_fight_kit_page_counts_the_moves_it_cannot_fit() {
    Bout b;
    b.enemy.moves.assign(16, content().move("quick_jab"));
    b.enemy.chainFollow.assign(16, nullptr);
    b.v.statPage = 2;
    const Framebuffer fb = b.draw();
    const std::string row = fmt("  %s Quick Jab", moveKindTag(MoveDef::Kind::Attack));
    int drawnRows = 0, last = 0;
    for (int y = 0; y + kFontH <= kActiveH; ++y)
        if (onRow(fb, row, Pal::INK_DIM, y)) { ++drawnRows; last = y; }
    int more = 0;
    CHECK(drawnRows > 0 && drawnRows < 16);
    CHECK(finds(fb, fmt("+%d MORE", 16 - drawnRows).c_str(), palColor(Pal::WARN), nullptr, &more));
    CHECK(more >= last + kFontH);
}

// --- Gate: the rival's own strip shows what it is holding ---
void test_fight_rival_gauge_carries_its_strip() {
    Bout b;
    const Framebuffer bare = b.draw();
    b.enemy.shieldHp = 60;
    const int y = kCombatRivalGaugeY + kCombatGaugeH + 2;
    CHECK(regionDiffers(bare, b.draw(), kCombatGaugeX, y, kCombatGaugeX + kCombatGaugeW, y + 3));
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

    CHECK(stepUntil(c, [](const Combat& f) { return lockRows(f) == 1; }));
    c.openPicker({}, {}, {});
    // An open picker is what the box shows, whichever page was up.
    CHECK(finds(b.draw(c), "EXPLOIT", palColor(Pal::INK)));
    CHECK(!finds(b.draw(c), "KIT 2/2", palColor(Pal::INK)));
    c.picker().enterBand();
    CHECK(beside(b.draw(c), wild->displayName, Pal::ACCENT,
                 fmt("%s -", moveKindTag(wild->kind)), Pal::INK_DIM));
    CHECK(finds(b.draw(c), exploitBandName(ExploitBand::Move), palColor(Pal::INK)));
    c.picker().close();
    c.openPicker({}, {}, {});
    while (c.picker().bandAt(c.picker().bandPick()) != ExploitBand::Lock) c.picker().next();
    c.picker().enterBand();
    CHECK(finds(b.draw(c), "LOCK", palColor(Pal::INK_DIM)));
}

// --- Gate: a lost copy comes apart beside the worm that lost it ---
void test_fight_lost_copy_dies_on_its_own_side() {
    Bout b;
    b.player = mkCombatant(content(), "PET", 400, 10, {"checksum_guard"});
    b.player.setLine(content(), "worm");
    b.player.stage = Stage::Daemon;
    b.player.wormReplicas[b.player.wormReplicaCount++] = {true, 1, 1, 0};
    b.enemy = mkCombatant(content(), "RIVAL", 400, 13, {"buffer_overflow"});
    b.enemy.defense = 1000;   // the copy's bite on it stays out of the picture
    // Seats with nobody drawn in them, so the copies are all that moves on the shelf.
    b.v.playerSprite = b.v.enemySprite = nullptr;
    const CombatStage st = combatStage(nullptr, nullptr);
    Combat c = b.fight();
    CHECK(stepUntil(c, [](const Combat& f) { return f.lastWormKill().happened(); }));
    CHECK(c.lastWormKill().onPlayer);
    b.v.hitBeat = 1;
    CHECK(finds(b.draw(c), "SWARM 1", palColor(Pal::ACCENT)));   // and the worm reads as untouched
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
