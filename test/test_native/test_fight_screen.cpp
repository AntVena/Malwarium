// test_fight_screen.cpp: native gates for what the fight screen (core/ui/combat_screen.h)
// says and points at: the words are looked for in the drawn frame, since a readout that is
// built right and drawn cut is the failure these are here for.
//
// One slice of the native suite; see test_gates.h for the shared fixtures and
// test_main.cpp for the roster that runs these.
#include "test_gates.h"

namespace {

const ContentRegistry& content() {
    static const ContentRegistry reg = ContentRegistry::embedded();
    return reg;
}

// Where `s` is drawn in colour `c`, whole and in the regular face, or false.
bool finds(const Framebuffer& fb, const char* s, Rgb565 c, int* atX = nullptr, int* atY = nullptr) {
    const int w = textWidth(s);
    Framebuffer word(kActiveW, kFontH);
    word.clear(0);
    drawText(word, 0, 0, s, 0xFFFF);
    for (int y = 0; y + kFontH <= kActiveH; ++y)
        for (int x = 0; x + w <= kActiveW; ++x) {
            bool here = true;
            for (int i = 0; i < w && here; ++i)
                for (int j = 0; j < kFontH && here; ++j)
                    here = (word.get(i, j) != 0) == (fb.get(x + i, y + j) == c);
            if (!here) continue;
            if (atX) *atX = x;
            if (atY) *atY = y;
            return true;
        }
    return false;
}

struct Bout {
    Combatant player = mkCombatant(content(), "PET", 100, 20, {"quick_jab"});
    Combatant enemy = mkCombatant(content(), "RIVAL", 100, 1, {"quick_jab"});
    int exploits = 1;
    CombatView v = fightView(content().sprite("SPR_PET_PAYPUP"),
                             content().sprite("SPR_PET_PINGCUB"));

    Combat fight() const {
        Combat c;
        Combat::Terms t{Combat::Stakes::Safe, 7};
        t.exploitUses = exploits;
        c.begin(player, enemy, t);
        return c;
    }
    Framebuffer draw(const Combat& c) const {
        Framebuffer fb(kActiveW, kActiveH);
        drawCombat(fb, c, v);
        return fb;
    }
    Framebuffer draw() const { return draw(fight()); }
};

bool same(const Framebuffer& a, const Framebuffer& b) {
    return !regionDiffers(a, b, 0, 0, kActiveW, kActiveH);
}

}  // namespace

// --- Gate: the last-move line always names the whole move ---
void test_fight_last_move_is_whole_beside_a_long_name() {
    Bout b;
    b.enemy = mkCombatant(content(), "CULT OF THE DEAD CODE", 400, 20, {"full_disk_encryption"});
    b.player = mkCombatant(content(), "PET", 400, 1, {"quick_jab"});
    CHECK(b.enemy.moves.size() == 1);
    Combat c = b.fight();
    for (int i = 0; i < 20 && (c.lastByPlayer() || !c.lastMoveName()[0]); ++i) c.step();
    CHECK(!c.lastByPlayer() && c.lastMoveName()[0]);
    char said[40];
    std::snprintf(said, sizeof(said), ": %s", c.lastMoveName());
    int x = 0;
    CHECK(finds(b.draw(c), said, palColor(Pal::INK_DIM), &x));
    CHECK(x + textWidth(said) <= kActiveW - kMargin);
}

// --- Gate: the hint band offers the keys that do something ---
void test_fight_hints_name_only_live_keys() {
    const Rgb565 ink = palColor(Pal::INK);
    Bout b;
    CHECK(finds(b.draw(), "A+C CMD B STAT C RUN A SKIP", ink));
    b.v.sides.canRun = false;
    CHECK(finds(b.draw(), "A+C CMD  B STAT  A SKIP", ink));
    CHECK(finds(b.draw(), "A+C", palColor(Pal::INK_DIM)));        // the header's chord

    // A fight that granted none (a linked duel) names the chord nowhere.
    b.exploits = 0;
    CHECK(finds(b.draw(), "B STAT  A SKIP", ink));
    CHECK(!finds(b.draw(), "A+C", ink) && !finds(b.draw(), "A+C", palColor(Pal::INK_DIM)));
    b.v.sides.canRun = true;
    CHECK(finds(b.draw(), "B STAT  C RUN  A SKIP", ink));

    // Spent, the header still shows the allowance that is gone, and the band stops asking.
    b.exploits = 1;
    Combat c = b.fight();
    c.openOverride({}, {}, {});
    c.commitOverride();
    c.step();
    CHECK(!c.overrideReady() && c.outcome() == Combat::Outcome::Ongoing);
    CHECK(finds(b.draw(c), "B STAT  C RUN  A SKIP", ink));
    CHECK(finds(b.draw(c), "A+C", palColor(Pal::INK_DIM)));
}

// --- Gate: a panel too deep for its box says how many rows are missing ---
//
// On a line of its own: every row that is drawn stays whole beside the count.
void test_fight_panel_counts_the_rows_it_cannot_fit() {
    Bout b;
    b.v.statPage = 1;
    for (Combatant* c : {&b.player, &b.enemy}) {
        c->lockedTurnsLeft = 2;
        c->dotPerTurn = 3; c->dotTurnsLeft = 4;
        c->shieldHp = 30;
        c->ransomPool = 12; c->ransomTurnsLeft = 2;
    }
    const Rgb565 dim = palColor(Pal::INK_DIM), warn = palColor(Pal::WARN);
    const auto counted = [&](int guard, int charges) {
        b.player.guard = guard;
        for (Combatant* c : {&b.player, &b.enemy})
            c->crewExploit = {CrewExploitKind::NegateNextHits, charges};
        const Combat c = b.fight();
        const CombatVsGrid g = combatVsGrid(c.player(), c.enemy());
        const Framebuffer fb = b.draw(c);
        const int all = g.n + (charges > 0 ? 2 : 0);
        int drawn = 0, lastY = 0;
        for (const char* who : {"YOU", "ENEMY"}) {
            char armed[16], line[40];
            crewExploitLabel(armed, sizeof(armed), CrewExploitKind::NegateNextHits, charges);
            std::snprintf(line, sizeof(line), "%s  %s", who, armed);
            int y = 0;
            if (finds(fb, line, palColor(Pal::ACCENT), nullptr, &y)) {
                ++drawn;
                lastY = std::max(lastY, y);
            }
        }
        for (int i = 0; i < g.n; ++i) {
            int y = 0;
            if (finds(fb, g.r[i].tag, dim, nullptr, &y)) { ++drawn; lastY = std::max(lastY, y); }
        }
        char more[24];
        std::snprintf(more, sizeof(more), "+%d MORE", all - drawn);
        int moreY = 0;
        const bool says = finds(fb, more, warn, nullptr, &moreY);
        CHECK(says == (drawn < all));
        if (says) CHECK(moreY >= lastY + kFontH);
        return all - drawn;
    };
    CHECK(counted(9, 0) == 0);
    CHECK(counted(9, 1) == 3);  // two rows too many, and the line the count stands on
    for (Combatant* c : {&b.player, &b.enemy}) c->shieldHp = c->ransomPool = 0;
    CHECK(counted(0, 1) == 0);
}

// --- Gate: a fighter in trouble pulses at the pace every other screen's gauge does ---
void test_fight_critical_pulse_keeps_the_shared_pace() {
    Bout b;
    Combat c;
    Combat::Terms t{Combat::Stakes::Safe, 7};
    t.carryHealth = 15;
    c.begin(b.player, b.enemy, t);
    const auto gauge = [&](int beat) {
        b.v.beat = beat;
        Framebuffer fb = b.draw(c);
        return fb.get(kCombatGaugeX + 4, kCombatLocalGaugeY + 4);
    };
    CHECK(gauge(0) == gauge(1) && gauge(1) != gauge(2) && gauge(2) == gauge(3));
    CHECK(gauge(0) == palColor(Pal::HOT) && gauge(4) == gauge(0));
}

// --- Gate: the verdict is the local operator's ---
void test_fight_verdict_is_told_from_this_side() {
    Bout b;
    b.player.speed = 50;
    b.enemy.maxHealth = 1;
    Combat c = b.fight();
    for (int i = 0; i < 20 && c.outcome() == Combat::Outcome::Ongoing; ++i) c.step();
    CHECK(c.outcome() == Combat::Outcome::Win);
    const Rgb565 ink = palColor(Pal::INK);
    CHECK(finds(b.draw(c), "TARGET CLEARED", ink) && finds(b.draw(c), "B CONTINUE", ink));
    b.v.sides.localIsEnemySide = true;
    CHECK(finds(b.draw(c), "PET OVERWHELMED", ink));
    // While the beaten rival comes apart the words wait for it.
    b.v.sides.localIsEnemySide = false;
    b.v.outro = {CombatOutro::Kind::Shred, 0};
    CHECK(!finds(b.draw(c), "TARGET CLEARED", ink));
    b.v.outro.beat = kAbsorbTotalBeats;
    CHECK(finds(b.draw(c), "TARGET CLEARED", ink));
}

// --- Gate: a hit names its size over the fighter it landed on ---
void test_fight_damage_floats_over_who_took_it() {
    Bout b;
    b.player.maxHealth = b.enemy.maxHealth = 400;
    const SpriteData* ps = b.v.playerSprite;
    const SpriteData* es = b.v.enemySprite;
    const CombatStage st = combatStage(ps, es);
    for (const bool byPlayer : {true, false}) {
        Combat c = b.fight();
        for (int i = 0; i < 60; ++i) {
            c.step();
            if (c.lastWasStrike() && c.lastDamage() > 0 && c.lastByPlayer() == byPlayer) break;
        }
        CHECK(c.lastDamage() > 0 && c.lastByPlayer() == byPlayer);
        char dmg[16];
        std::snprintf(dmg, sizeof(dmg), "-%d", c.lastDamage());
        int x = 0, first = 0, later = 0;
        b.v.hitBeat = 0;
        CHECK(finds(b.draw(c), dmg, palColor(Pal::HOT), &x, &first));
        CHECK((x > st.laneX + st.laneW / 2) == byPlayer);
        b.v.hitBeat = 3;
        CHECK(finds(b.draw(c), dmg, palColor(Pal::HOT), nullptr, &later));
        CHECK(later < first);                                       // it rises
        b.v.hitBeat = 30;
        CHECK(!finds(b.draw(c), dmg, palColor(Pal::HOT)));          // and goes
    }
}

// --- Gate: whose turn is next is marked, and only while there is one ---
void test_fight_marks_who_acts_next() {
    const auto tick = [](const Framebuffer& fb, int gaugeY) {
        for (int x = kCombatGaugeX - 12; x < kCombatGaugeX - 1; ++x)
            if (fb.get(x, gaugeY + 2) == palColor(Pal::ACCENT)) return true;
        return false;
    };
    Bout b;
    b.enemy.speed = 15;
    Combat c = b.fight();
    bool sawLocal = false, sawRival = false;
    for (int i = 0; i < 40 && c.outcome() == Combat::Outcome::Ongoing; ++i) {
        const Framebuffer fb = b.draw(c);
        CHECK(tick(fb, kCombatLocalGaugeY) == c.playerTurnNext());
        CHECK(tick(fb, kCombatRivalGaugeY) == !c.playerTurnNext());
        (c.playerTurnNext() ? sawLocal : sawRival) = true;
        c.step();
    }
    CHECK(sawLocal && sawRival);
    while (c.outcome() == Combat::Outcome::Ongoing) c.step();
    CHECK(!tick(b.draw(c), kCombatLocalGaugeY) && !tick(b.draw(c), kCombatRivalGaugeY));
}

// --- Gate: the KIT page marks what is worth winning, and what is already on its way ---
void test_fight_kit_page_marks_prizes_and_windups() {
    Bout b;
    b.enemy = mkCombatant(content(), "RIVAL", 400, 30, {"quick_jab", "runaway_fork"});
    b.v.statPage = 2;
    Combat c = b.fight();
    const Framebuffer plain = b.draw(c);
    CHECK(!finds(plain, "+ WIN TO LEARN", palColor(Pal::CALM)));
    b.v.prizes.mask = 1u << 1;
    const Framebuffer marked = b.draw(c);
    CHECK(finds(marked, "+ WIN TO LEARN", palColor(Pal::CALM)));
    char row[44];
    std::snprintf(row, sizeof(row), "+ %s %s", moveKindTag(b.enemy.moves[1]->kind),
                  b.enemy.moves[1]->displayName);
    CHECK(finds(marked, row, palColor(Pal::CALM)));
    for (int i = 0; i < 60 && c.enemy().channelMoveIdx != 1; ++i) c.step();
    CHECK(c.enemy().channelMoveIdx == 1);
    CHECK(finds(b.draw(c), row, palColor(Pal::WARN)));

    // An Exploit the rival carries is on the page until it has been fired.
    b.enemy.autoExploit = {"LAST WORD", CrewExploitKind::NegateNextHits, 1};
    CHECK(finds(b.draw(), "LAST WORD", palColor(Pal::ACCENT)));
    b.enemy.autoExploitFired = true;
    CHECK(!finds(b.draw(), "LAST WORD", palColor(Pal::ACCENT)));
}

// --- Gate: each line's own resource is drawn as what it is ---
//
// The strip over the pet's gauge: a trap or a copy is a count, one pip each, and a copy that
// attacks is told from one that defends by its shape. A pool past the pet's whole Health
// moves, because the bar has nowhere further to go.
void test_fight_passive_strips_count_and_churn() {
    const int top = kCombatLocalGaugeY - 7;
    const auto inkIn = [&](const Bout& b, Rgb565 ink) {
        const Framebuffer fb = b.draw();
        int n = 0;
        for (int y = top; y < top + 5; ++y)
            for (int x = kCombatGaugeX; x < kActiveW; ++x) n += fb.get(x, y) == ink;
        return n;
    };
    int perTrap = 0;
    for (int traps = 1; traps <= kTrojanTrapCap; ++traps) {
        Bout b;
        b.player.trojanTrapCount = traps;
        const int warn = inkIn(b, palColor(Pal::WARN));
        if (traps == 1) perTrap = warn;
        CHECK(perTrap > 0 && warn == traps * perTrap);
    }
    Bout worm;
    worm.player.wormReplicaCount = 1;
    worm.player.wormReplicas[0].defender = true;
    const int solid = inkIn(worm, palColor(Pal::ACCENT));
    worm.player.wormReplicas[0].defender = false;
    const int hollow = inkIn(worm, palColor(Pal::ACCENT));
    CHECK(hollow > 0 && hollow < solid);

    const auto moves = [&](int pool) {
        Bout b;
        b.player.shieldHp = pool;
        const Combat c = b.fight();
        b.v.beat = 0;
        const Framebuffer first = b.draw(c);
        b.v.beat = 1;
        return regionDiffers(first, b.draw(c), kCombatGaugeX, top, kActiveW, top + 5);
    };
    CHECK(!moves(100) && moves(250));
}

// --- Gate: a condition stands under the fighter it is on, and only the pet's brace shows ---
void test_fight_status_glyphs_stand_under_their_owner() {
    Bout calm;
    const CombatStage st = combatStage(calm.v.playerSprite, calm.v.enemySprite);
    const int y0 = kCombatSpriteShelf + 1, y1 = kCombatLocalGaugeY - 1;
    const Framebuffer bare = calm.draw();
    for (const bool onPet : {true, false}) {
        Bout b;
        (onPet ? b.player : b.enemy).dotTurnsLeft = 3;
        (onPet ? b.player : b.enemy).dotPerTurn = 2;
        const Framebuffer fb = b.draw();
        CHECK(regionDiffers(bare, fb, st.localX, y0, st.localX + st.localW, y1) == onPet);
        CHECK(regionDiffers(bare, fb, st.rivalX, y0, st.rivalX + st.rivalW, y1) == !onPet);
    }
    Combatant braced;
    braced.guard = 5;
    CHECK(combatStatusStrip(braced, StripBrace::Shown).n == 1);
    CHECK(combatStatusStrip(braced, StripBrace::Hidden).n == 0);
    braced.trojanTrapCount = 100;
    CHECK(combatStatusStrip(braced, StripBrace::Shown).n == CombatStatusStrip::kCap);

    // A strip longer than its owner is cut rather than reaching for the one beside it, and a
    // worm's copies fall in behind its front edge rather than into the lane.
    Bout piled;
    piled.player.trojanTrapCount = 100;
    CHECK(!regionDiffers(bare, piled.draw(), st.laneX, y0, st.rivalX, kCombatLocalPassiveY - 1));
    Bout worm;
    worm.player.wormReplicaCount = 2;
    const int floor = kCombatSpriteShelf;
    CHECK(regionDiffers(bare, worm.draw(), 0, floor - 12, st.laneX, floor));
    CHECK(!regionDiffers(bare, worm.draw(), st.laneX + 4, floor - 12, st.rivalX, floor));
}

// --- Gate: the two ends of a duel see one fight, each from its own side ---
//
// The guest's pet is Combat's enemy, so everything the screen seats or names is rebound to
// who is LOCAL. Held by fighting a bout in both slots, stopping each on the same event, and
// asking for the same picture wherever the two stand level. The events are the ones whose
// record names a slot of its own: a hit, a lost copy and a seized move.
void test_fight_guest_sees_the_same_picture() {
    struct Case {
        const char* line; const char* mine; const char* theirs;
        bool (*event)(const Combat&);
        // How the host's copy opens. A worm runs at its opponent's speed and a tie goes to
        // Combat's player, so its bout is told outright who swings first.
        Combat::Opener opener = Combat::Opener::BySpeed;
    };
    const Case cases[] = {
        {nullptr, "quick_jab", "quick_jab", [](const Combat& c) { return c.lastDamage() > 0; }},
        {"worm", "checksum_guard", "buffer_overflow",
         [](const Combat& c) { return c.lastWormKill().happened; },
         Combat::Opener::Enemy},
        {"ransomware", "aes_lockbox", "packet_storm",
         [](const Combat& c) { return c.lastSeizure().happened; }}};
    const SpriteData* ms = content().sprite("SPR_PET_PAYPUP");
    const SpriteData* ts = content().sprite("SPR_PET_PINGCUB");
    for (const Case& k : cases) {
        Combatant mine = mkCombatant(content(), "MINE", 400, 10, {k.mine});
        if (k.line) mine.setLine(content(), k.line);
        mine.stage = Stage::Daemon;
        if (k.line && std::strcmp(k.line, "worm") == 0)
            mine.wormReplicas[mine.wormReplicaCount++] = {false, 1, 1, 4};
        const Combatant theirs = mkCombatant(content(), "THEIRS", 400, 13, {k.theirs});
        const auto until = [&](const Combatant& p, const Combatant& e, uint32_t seed,
                               Combat::Opener opener) {
            Combat c;
            c.begin(p, e, {Combat::Stakes::Safe, seed, opener});
            for (int i = 0; i < 60; ++i) {
                c.step();
                if (k.event(c)) break;
            }
            return c;
        };
        int level = 0;
        std::vector<Combat> hosts, guests;
        for (uint32_t seed = 1; seed <= 40; ++seed) {
            hosts.push_back(until(mine, theirs, seed, k.opener));
            guests.push_back(until(theirs, mine, seed, Combat::Opener::BySpeed));
        }
        for (const Combat& host : hosts)
            for (const Combat& guest : guests) {
                if (level == 5) break;
                if (!k.event(host) || !k.event(guest) ||
                    host.player().health != guest.enemy().health ||
                    host.enemy().health != guest.player().health ||
                    (host.player().guard > 0) != (guest.enemy().guard > 0) ||
                    host.strikeCount() != guest.strikeCount() ||
                    host.lastByPlayer() == guest.lastByPlayer() ||
                    host.playerTurnNext() == guest.playerTurnNext())
                    continue;
                Bout h, g;
                h.v = fightView(ms, ts);
                g.v = fightView(ts, ms);
                g.v.sides.localIsEnemySide = true;
                h.v.hitBeat = g.v.hitBeat = 1;
                CHECK(same(h.draw(host), g.draw(guest)));
                ++level;
            }
        CHECK(level > 0);
    }
}

// --- Gate: the pet that seizes a move is the one that is worked up ---
void test_fight_seizure_works_up_the_pet_that_seized() {
    Bout b;
    b.player = mkCombatant(content(), "PET", 400, 10, {"aes_lockbox"});
    b.player.setLine(content(), "ransomware");
    b.player.stage = Stage::Daemon;
    b.enemy = mkCombatant(content(), "RIVAL", 400, 13, {"packet_storm"});
    Combat c = b.fight();
    for (int i = 0; i < 60 && !c.lastSeizure().happened; ++i) c.step();
    CHECK(c.lastSeizure().happened && c.lastSeizure().onPlayer);
    b.v.hitBeat = 2;
    const Framebuffer fb = b.draw(c);
    int left = 0, right = 0;
    for (int y = 40; y < kCombatSpriteShelf; ++y)
        for (int x = 0; x < kActiveW; ++x)
            if (fb.get(x, y) == palColor(Pal::DECRYPTION_GREEN))
                (x < kActiveW / 2 ? left : right)++;
    CHECK(left > 100 && right == 0);
}

// --- Gate: a fight called level is a loss from either seat ---
void test_fight_draw_is_nobodys_win() {
    Bout b;
    b.player = mkCombatant(content(), "PET", 100, 10, {"checksum_guard"});
    b.enemy = mkCombatant(content(), "RIVAL", 100, 10, {"checksum_guard"});
    Combat c = b.fight();
    for (int i = 0; i < kCombatTurnCap * 2 && c.outcome() == Combat::Outcome::Ongoing; ++i)
        c.step();
    CHECK(c.outcome() == Combat::Outcome::Draw);
    for (const bool guest : {false, true}) {
        b.v.sides.localIsEnemySide = guest;
        CHECK(finds(b.draw(c), "PET OVERWHELMED", palColor(Pal::INK)));
    }
}

// --- Gate: a picker row says what it does, and which one the cursor is on ---
void test_fight_picker_tags_the_row_they_are_beside() {
    const Rgb565 dim = palColor(Pal::INK_DIM), accent = palColor(Pal::ACCENT);
    const auto beside = [&](const Framebuffer& fb, const char* name, Rgb565 nameCol,
                            const char* tag) {
        int nameY = -1, tagY = -2;
        return finds(fb, name, nameCol, nullptr, &nameY) && finds(fb, tag, dim, nullptr, &tagY) &&
               nameY == tagY;
    };
    Bout b;
    b.player = mkCombatant(content(), "PET", 100, 20, {"quick_jab", "checksum_guard"});
    std::vector<OverrideItem> bag;
    char names[14][8];
    for (int i = 0; i < 14; ++i) {
        std::snprintf(names[i], sizeof(names[i]), "ITEM%c", 'A' + i);
        bag.push_back({"x", names[i], 10 + i});
    }
    Combat c = b.fight();
    c.openOverride(bag, {}, {});
    CHECK(c.overrideAtBands());
    CHECK(finds(b.draw(c), "x2", dim) && finds(b.draw(c), "x14", dim));
    CHECK(finds(b.draw(c), "A NEXT B OPEN C CANCEL", palColor(Pal::INK)));
    c.cycleOverride();
    c.enterOverrideBand();
    CHECK(finds(b.draw(c), "A NEXT B USE C BACK", palColor(Pal::INK)));
    for (int i = 0; i < 14; ++i) {
        char tag[16], place[16];
        std::snprintf(tag, sizeof(tag), "+%d HP", 10 + i);
        std::snprintf(place, sizeof(place), "%d/14", i + 1);
        const Framebuffer fb = b.draw(c);
        CHECK(beside(fb, names[i], accent, tag));
        CHECK(finds(fb, place, dim));
        c.cycleOverride();
    }

    // A scrambled list shows its rows out of order, each still tagged as what it is, and one
    // the pet cannot read is only ever HELD.
    b.player.scrambleTurns = 3;
    Combat s = b.fight();
    s.openOverride({}, {}, ~SigilSet{0});
    for (int i = 0; i < s.overrideRowCount(); ++i) {
        const MoveDef* m = s.player().moves[s.overrideRealRow(i)];
        char tag[16], label[32];
        std::snprintf(tag, sizeof(tag), "%s %d", moveKindTag(m->kind), m->power);
        CHECK(beside(b.draw(s), s.overrideRowLabel(i, label, sizeof(label)),
                     i == s.overridePick() ? accent : palColor(Pal::INK), tag));
    }
    Combat blind = b.fight();
    blind.openOverride({}, {}, {});
    CHECK(blind.overrideRowsHeld() == 2 && finds(b.draw(blind), "HELD", dim));
}

// --- Gate: each column's danger is its own fighter's, and a level is never invented ---
void test_fight_panel_and_header_tell_the_fighters_apart() {
    Bout b;
    b.v.statPage = 1;
    Combat c;
    Combat::Terms t{Combat::Stakes::Safe, 7};
    t.carryHealth = 10;
    b.enemy.maxHealth = 90;
    c.begin(b.player, b.enemy, t);
    const Framebuffer fb = b.draw(c);
    CHECK(finds(fb, "10/100", palColor(Pal::HOT)) && finds(fb, "90/90", palColor(Pal::INK)));

    // Resistance left over from a stun reads as the odds the next one sticks.
    CHECK(!combatVsGrid(b.player, b.enemy).has("STUN"));
    b.enemy.lockResist = 3;
    const CombatVsGrid g = combatVsGrid(b.player, b.enemy);
    char odds[12];
    std::snprintf(odds, sizeof(odds), "%d%%", stunLandPct(b.enemy));
    CHECK(g.has("STUN"));
    for (int i = 0; i < g.n; ++i)
        if (g.r[i].kind == CombatVsKind::Stun)
            CHECK(std::strcmp(g.r[i].rival, odds) == 0 && !g.r[i].local[0]);

    b.v.statPage = 0;
    CHECK(finds(b.draw(), "Lv ???", palColor(Pal::INK_DIM)));
    b.enemy.hasLevel = true;
    b.enemy.level = 12;
    CHECK(finds(b.draw(), "Lv 12", palColor(Pal::INK_DIM)));
}

// --- Gate: a wind-up counts down over the whole length of the move ---
void test_fight_windup_meter_counts_down() {
    Bout b;
    b.player = mkCombatant(content(), "PET", 400, 30, {"runaway_fork"});
    b.enemy.maxHealth = 400;
    Combat c = b.fight();
    const CombatStage st = combatStage(b.v.playerSprite, b.v.enemySprite);
    std::vector<int> lit;
    for (int i = 0; i < 30; ++i) {
        c.step();
        if (c.player().channelMoveIdx < 0) {
            if (!lit.empty()) break;
            continue;
        }
        // The meter's cells are the only bars of this shape over the pet: six wide, six deep.
        const Framebuffer fb = b.draw(c);
        const Rgb565 warn = palColor(Pal::WARN), spent = palColor(Pal::TRACK);
        int on = 0, off = 0;
        for (int y = 30; y < kCombatSpriteShelf - 10; ++y) {
            on = off = 0;
            for (int x = 0; x < st.laneX + 20; ++x) {
                const Rgb565 px = fb.get(x, y);
                const bool starts = (px == warn || px == spent) && x > 0 &&
                                    fb.get(x - 1, y) == palColor(Pal::INK_DIM);
                if (starts) (px == warn ? on : off) += 1;
            }
            if (on + off > 0) break;
        }
        CHECK(on == c.player().channelLeft);
        CHECK(on + off == b.player.moves[0]->channelTurns);
        lit.push_back(on);
    }
    CHECK(lit.size() >= 2 && lit.front() > lit.back());
}
