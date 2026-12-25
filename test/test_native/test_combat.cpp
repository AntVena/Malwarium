// test_combat.cpp: native gates for the combat engine and MODS.
//
// One slice of the native suite; see test_gates.h for the shared fixtures and
// test_main.cpp for the roster that runs these. A save-vNN gate sits with the
// feature whose field it migrates, not in a migrations pile of its own.
#include "test_gates.h"

#include <algorithm>
#include <cstdlib>

#include "core/content/creatures/creature_lines.h"
#include "core/render/ascii.h"
#include "core/model/boss_roster.h"
#include "core/model/combat_enemy.h"
#include "core/model/combat_factory.h"
#include "core/model/enemy_scaling.h"
#include "core/model/level_curves.h"
#include "core/model/sim_dummy.h"
#include "core/model/wild_roster.h"

// ARCH: the rack list shows the active pet; the record opens, holds on A (Store is the
// active pet's only action), and backs out.
void test_arch_list_and_record() {
    Game g{StartMode::Hatched};
    enterSubmenuId(g, SubmenuId::Arch);
    CHECK(g.nav() == Game::Nav::Submenu);
    CHECK(g.archScreen().view() == ArchView::Picker);  // ARCH opens on its groups
    Framebuffer fb(kActiveW, kActiveH);
    g.render(fb);
    CHECK(hasDarkInk(fb, 0, 0, kActiveW, kActiveH));   // picker reads in grayscale

    enterArchActivePet(g);                              // ACTIVE group -> the pet record
    CHECK(g.nav() == Game::Nav::Detail);
    g.render(fb);
    CHECK(hasDarkInk(fb, 0, 0, kActiveW, kActiveH));    // record reads in grayscale
    g.onButton(press(Button::A));                       // nothing to cycle to
    CHECK(g.nav() == Game::Nav::Detail);                // still on the record
    tapC(g);                       // back to the group's list
    CHECK(g.nav() == Game::Nav::Submenu);
    CHECK(g.archScreen().view() == ArchView::List);
    tapC(g);                       // back to the picker
    CHECK(g.archScreen().view() == ArchView::Picker);
    tapC(g);                       // back to the carousel
    CHECK(g.nav() == Game::Nav::Cursor);
}

// MODS data model: mods are PERMANENT. Consumed from the spare pool
// when equipped, never unequipped, only overwritten (the old one discarded, not
// returned). The seed installs two mods and holds two spares.
void test_loadout_permanent_mods() {
    ModSlots l = ModSlots::starting();
    ModPool pool = ModPool::starting();
    CHECK(l.slotOf("firewall_patch") == 0);        // installed, not a spare
    CHECK(l.slotOf("clock_speed_boost") == 1);
    CHECK(!pool.owns("firewall_patch"));           // installed mods aren't in the pool
    CHECK(pool.owns("packet_sniffer") && pool.owns("raid_mirror"));  // two spares held
    CHECK(l.equipped(2) == nullptr);

    // Install a spare into an empty slot: it's CONSUMED out of the pool.
    l.install(2, "packet_sniffer", pool);
    CHECK(l.slotOf("packet_sniffer") == 2);
    CHECK(!pool.owns("packet_sniffer"));           // consumed on install
    CHECK(l.equipped(0) != nullptr);               // did NOT move firewall out of slot 0

    // Overwrite a slot: the displaced mod is DISCARDED (not returned to the pool),
    // the new one consumed.
    l.install(0, "raid_mirror", pool);
    CHECK(l.slotOf("raid_mirror") == 0);
    CHECK(l.slotOf("firewall_patch") == -1);       // firewall gone for good
    CHECK(!pool.owns("firewall_patch") && !pool.owns("raid_mirror"));

    // Inert with no spare of that id available.
    l.install(3, "firewall_patch", pool);
    CHECK(l.equipped(3) == nullptr);
}

// MoveLoadout: a move lives in one slot. Equipping it elsewhere
// MOVES it; the innate default sits outside the slots; slot COUNT grows by Stage.
void test_move_loadout() {
    MoveLoadout l = MoveLoadout::starting();
    CHECK(std::strcmp(l.defaultMove(), "quick_jab") == 0);
    CHECK(l.slotOf("packet_storm") == 0);
    CHECK(l.equipped(1) == nullptr);                // slot 1 = Quick Jab per-slot fallback
    // fork_bomb + checksum_guard start OWNED but unequipped (the Attack/Defend spares).
    CHECK(l.owns("fork_bomb") && l.slotOf("fork_bomb") < 0);
    CHECK(l.owns("checksum_guard") && l.slotOf("checksum_guard") < 0);
    l.equip(2, "packet_storm");                       // move 0 -> 2
    CHECK(l.slotOf("packet_storm") == 2 && l.equipped(0) == nullptr);
    l.unequip(2);
    CHECK(l.equipped(2) == nullptr && l.owns("packet_storm"));   // stays owned

    // Slot counts grow Boot(1) -> Process(2) -> Script(3) -> Daemon(4).
    CHECK(MoveLoadout::slotsForStage(Stage::BootSector) == 1);
    CHECK(MoveLoadout::slotsForStage(Stage::Process) == 2);
    CHECK(MoveLoadout::slotsForStage(Stage::Script) == 3);
    CHECK(MoveLoadout::slotsForStage(Stage::Daemon) == kMaxMoveSlots);
    // Slot 1 first becomes available at Process (the "unlocks at" affordance).
    CHECK(MoveLoadout::stageUnlockingSlot(0) == Stage::BootSector);
    CHECK(MoveLoadout::stageUnlockingSlot(1) == Stage::Process);
    CHECK(MoveLoadout::stageUnlockingSlot(3) == Stage::Daemon);

    // The roster + default resolve through the registry.
    ContentRegistry r = ContentRegistry::embedded();
    CHECK(r.move("quick_jab") && r.move("quick_jab")->kind == MoveDef::Kind::Attack);
    CHECK(r.move("checksum_guard")->kind == MoveDef::Kind::Defend);
    CHECK(r.move("runaway_fork")->channelTurns == 3);   // the roster's one wind-up
    CHECK(r.move("fork_bomb")->chainNextId != nullptr);  // ...the rest chain instead
    CHECK(static_cast<int>(r.allMoves().size()) >= 4);
}

// --- Gate: every area's wild pair resolves, and every wild lives somewhere ---
//
// An area names its pair by roster id (AreaDef::wilds), and wildMalbeastIn falls back to
// the TIER's pair when an id is missing, which is also what a TYPO would do, silently.
// So the ids are checked against the roster here rather than trusted to the fallback, a
// pair is both slots or neither, and no wild is claimed by two areas (an area's wilds are
// its own). The reverse holds too: every row of the roster is fielded by some zone. An
// area's pair, the tier-3 pair the dive draws, or the crawl's own (kDarkWebWilds), so
// nothing on the roster is a 'Pedia entry no walk can ever meet.
void test_every_area_fields_a_resolving_pair() {
    std::vector<bool> fielded(kWildMalbeastCount, false);
    std::vector<const char*> claimed;
    for (int a = 0; a < kAreaCount; ++a) {
        const AreaDef& def = area(a);
        CHECK((def.wilds[0] == nullptr) == (def.wilds[1] == nullptr));
        int idx[2] = {-1, -1};
        for (uint32_t v = 0; v < kWildMalbeastVariants; ++v) {
            const CombatEnemy e = wildMalbeastIn(a, v);
            idx[v] = wildMalbeastIndex(e.name);
            CHECK(idx[v] >= 0);
            if (idx[v] >= 0) fielded[idx[v]] = true;
            if (const char* id = def.wilds[v]) {
                CHECK(idx[v] >= 0 && std::strcmp(kWildMalbeastIds[idx[v]], id) == 0);
                for (const char* prev : claimed) CHECK(std::strcmp(prev, id) != 0);
                claimed.push_back(id);
            }
        }
        CHECK(idx[0] != idx[1]);                       // a pair is two creatures
    }
    for (uint32_t v = 0; v < kWildMalbeastVariants; ++v) {
        if (const int i = wildMalbeastIndex(wildMalbeast(3, v).name); i >= 0) fielded[i] = true;
        const int c = wildMalbeastIndex(wildMalbeastOf(kDarkWebWilds, 3, v).name);
        CHECK(c >= 0 && std::strcmp(kWildMalbeastIds[c], kDarkWebWilds[v]) == 0);
        if (c >= 0) fielded[c] = true;
        for (const char* prev : claimed) CHECK(std::strcmp(prev, kDarkWebWilds[v]) != 0);
    }
    for (int i = 0; i < kWildMalbeastCount; ++i) CHECK(fielded[i]);

    // One pair by name, so a resolving-but-wrong id (another area's) cannot pass.
    int netSea = -1;
    for (int a = 0; a < kAreaCount; ++a)
        if (std::strcmp(area(a).id, "net_sea_crossing") == 0) netSea = a;
    CHECK(netSea >= 0);
    CHECK(std::strcmp(wildMalbeastIn(netSea, 0).name, "Bloatfish") == 0);
    CHECK(std::strcmp(wildMalbeastIn(netSea, 1).name, "Trialobite") == 0);
}

// A wild body read back as stat points over the top tier's frame (kWildBodyFrame*), in
// spendStatBudget's order: power, defense, speed, Health. Exact for the rows authored on
// that frame (every area pair past tier 2, and the crawl's).
static void wildBodyPoints(const CombatEnemy& e, int (&out)[kLevelStatCount]) {
    out[statIndex(LevelStat::Power)] = (e.powerMultPct - 100) / kLevelPowerPctPerPoint;
    out[statIndex(LevelStat::Defense)] = e.defense / kLevelDefensePerPoint;
    out[statIndex(LevelStat::Speed)] = (e.speed - kWildBodyFrameSpeed) / kLevelSpeedPerPoint;
    out[statIndex(LevelStat::Health)] =
        (e.maxHealth - kWildBodyFrameHealth) / kWildBodyHealthPerPoint;
}

// --- Gate: a wild past the top tier is the frame reshaped ---
//
// Every area pair from the top roster tier on (and the crawl's) is authored as the tier-3
// frame with points moved between stats, so the pair costs what the frame does and the
// shape is the creature.
void test_wild_bodies_are_the_frame_reshaped() {
    std::vector<CombatEnemy> rows;
    for (int a = 0; a < kAreaCount; ++a)
        if (areaTier(a) >= kWildTopTier)
            for (uint32_t v = 0; v < kWildMalbeastVariants; ++v) rows.push_back(wildMalbeastIn(a, v));
    for (uint32_t v = 0; v < kWildMalbeastVariants; ++v)
        rows.push_back(wildMalbeastOf(kDarkWebWilds, kWildTopTier, v));
    for (size_t i = 0; i < rows.size(); ++i) {
        const CombatEnemy& e = rows[i];
        // Whole points, or the read-back would round a body into balance.
        CHECK((e.maxHealth - kWildBodyFrameHealth) % kWildBodyHealthPerPoint == 0);
        CHECK((e.powerMultPct - 100) % kLevelPowerPctPerPoint == 0);
        CHECK(e.defense % kLevelDefensePerPoint == 0);
        int pts[kLevelStatCount];
        wildBodyPoints(e, pts);
        CHECK(pts[0] + pts[1] + pts[2] + pts[3] == 0);
        // ...and a pair is two builds, not one build under two names.
        if (i % kWildMalbeastVariants == 1) {
            int prev[kLevelStatCount];
            wildBodyPoints(rows[i - 1], prev);
            CHECK(!std::equal(prev, prev + kLevelStatCount, pts));
        }
    }
}

// --- Gate: across an area a wild grows in size and closes in on its shape ---
//
// Every stat the body has climbs evenly to kWildClimbLastPct by the last sub-area, and a
// meeting's roll moves each stat's share by at most that sub-area's spread while leaving
// the body's size alone.
static int statOf(const CombatEnemy& e, int i) {
    const int s[kLevelStatCount] = {e.powerMultPct, e.defense, e.speed, e.maxHealth};
    return s[i];
}

void test_wild_body_climbs_through_an_area() {
    CHECK(wildBodyClimbPct(0) == 0);
    CHECK(wildBodyClimbPct(kSubAreasPerArea - 1) == kWildClimbLastPct);
    for (int a = 0; a < kAreaCount; ++a)
        for (uint32_t v = 0; v < kWildMalbeastVariants; ++v) {
            const CombatEnemy base = wildMalbeastIn(a, v);
            CombatEnemy first = base, last = base;
            applyWildSubAreaRamp(first, a, 0);
            applyWildSubAreaRamp(last, a, kSubAreasPerArea - 1);
            for (int i = 0; i < kLevelStatCount; ++i) {
                CHECK(statOf(first, i) == statOf(base, i));
                // Rounded to the nearest whole stat, so within half of one of them.
                const int want2 = statOf(base, i) * (100 + kWildClimbLastPct) * 2 / 100;
                CHECK(statOf(base, i) == 0 || std::abs(statOf(last, i) * 2 - want2) <= 1);
            }
        }
}

void test_wild_body_spread_closes_through_an_area() {
    CHECK(wildBodySpreadPct(0) == kWildSpreadFirstPct);
    CHECK(wildBodySpreadPct(kSubAreasPerArea - 1) ==
          kWildSpreadFirstPct - (kSubAreasPerArea - 1) * kWildSpreadStepPct);
    for (int a = 0; a < kAreaCount; ++a) {
        int prevDrift = -1;
        for (int sub = 0; sub < kSubAreasPerArea; ++sub) {
            const int spread = wildBodySpreadPct(sub);
            long drift = 0;
            for (uint32_t v = 0; v < kWildMalbeastVariants; ++v) {
                CombatEnemy base = wildMalbeastIn(a, v);
                applyWildSubAreaRamp(base, a, sub);
                for (uint32_t roll = 1; roll <= 200; ++roll) {
                    CombatEnemy e = base;
                    rollWildBody(e, sub, roll * 2654435761u);
                    // Size kept: the stats' shares of the body still average 100%, to
                    // within the rounding of four small integers.
                    int shares = 0, sum = 0;
                    for (int i = 0; i < kLevelStatCount; ++i) {
                        const int b = statOf(base, i);
                        if (b <= 0) { CHECK(statOf(e, i) == b); continue; }
                        const int pct = statOf(e, i) * 100 / b;
                        // A weight may land `spread` off and the rescale may move it a
                        // little further, by at most the spread's own share of the others.
                        CHECK(pct >= 100 - 2 * spread - 10 && pct <= 100 + 2 * spread + 10);
                        drift += std::abs(pct - 100);
                        sum += pct;
                        ++shares;
                    }
                    CHECK(std::abs(sum - 100 * shares) <= 10 * shares);
                }
            }
            // ...and a deeper sub-area's meetings sit closer to the authored body.
            if (prevDrift >= 0) CHECK(drift < prevDrift);
            prevDrift = drift;
        }
    }
}

// Every combatant the game can put on screen must name a sprite the atlas actually
// carries. Sprites resolve by STRING at draw time, so a name with no PNG behind it
// is not a compile error and not a crash: it silently draws nothing, which is how
// the wild roster spent its life wearing the pet dog's frame. Distinctness is half
// the point: wilds sharing one sprite is the bug this locks out.
void test_every_combatant_sprite_resolves() {
    ContentRegistry r = ContentRegistry::embedded();
    std::vector<const char*> wildSprites;

    // The whole roster, row by row: the tier pairs miss the wilds that areas name in
    // pairs of their own.
    for (int i = 0; i < kWildMalbeastCount; ++i) {
        const CombatEnemy e = wildMalbeastAt(i);
        CHECK(e.spriteName != nullptr);
        CHECK(r.sprite(e.spriteName) != nullptr);
        wildSprites.push_back(e.spriteName);
        // The name is also what the 'Pedia's seen/defeated masks key on, and it has to
        // land on THIS row's bit: a name resolving to a neighbour's would credit the
        // wrong creature in every save.
        CHECK(wildMalbeastIndex(e.name) == i);
    }
    for (size_t i = 0; i < wildSprites.size(); ++i)
        for (size_t j = i + 1; j < wildSprites.size(); ++j)
            CHECK(std::strcmp(wildSprites[i], wildSprites[j]) != 0);

    for (int tier = 0; tier <= 1; ++tier) {
        const CombatEnemy d = simDummy(tier);
        CHECK(d.spriteName != nullptr);
        CHECK(r.sprite(d.spriteName) != nullptr);
    }

    // The bosses: every sheet an area names resolves, is two rows (idle, attack), and is
    // that boss's alone, and an area boss stands taller than the gang it leads. A boss
    // with no sheet named yet wears kUndrawnBossSprite, which has to resolve too.
    std::vector<const char*> bossSprites;
    for (int a = 0; a < kAreaCount; ++a) {
        const AreaDef& def = area(a);
        for (int s = 0; s < kSubAreasPerArea; ++s) {
            const BossGauntlet sg = subAreaBoss(a, s);
            for (const CombatEnemy& e : sg.rounds) CHECK(r.sprite(e.spriteName) != nullptr);
            // A round naming its own sheet wears it; any other wears its boss's.
            for (int k = 0; k < def.subBosses[s].roundCount(); ++k)
                if (const char* own = def.subBosses[s].round(k).sprite)
                    CHECK(std::strcmp(sg.rounds[k].spriteName, own) == 0);
            if (const char* spr = def.subBosses[s].sprite) {
                const SpriteData* sd = r.sprite(spr);
                CHECK(sd != nullptr && sd->rows == 2);
                bossSprites.push_back(spr);
            }
        }
        const BossGauntlet g = areaBoss(a);
        for (const CombatEnemy& e : g.rounds) CHECK(r.sprite(e.spriteName) != nullptr);
        if (const char* spr = def.areaBossSprite) {
            const SpriteData* sd = r.sprite(spr);
            CHECK(sd != nullptr && sd->rows == 2);
            bossSprites.push_back(spr);
            for (int s = 0; s < kSubAreasPerArea; ++s)
                if (const char* sub = def.subBosses[s].sprite)
                    CHECK(sd && r.sprite(sub) && sd->h > r.sprite(sub)->h);
        }
    }
    for (size_t i = 0; i < bossSprites.size(); ++i) {
        for (const char* w : wildSprites) CHECK(std::strcmp(bossSprites[i], w) != 0);
        for (size_t j = i + 1; j < bossSprites.size(); ++j)
            CHECK(std::strcmp(bossSprites[i], bossSprites[j]) != 0);
    }
    CHECK(!bossSprites.empty());                     // guard against a vacuous pass

    // Same contract for the raisable roster: every creature row's art exists.
    for (const CreatureDef* c : r.allCreatures()) {
        CHECK(c->spriteName != nullptr);
        CHECK(r.creatureSprite(*c) != nullptr);
    }
}

// ===========================================================================
// The shared combat engine
// ===========================================================================

static Combat::Outcome runToEnd(Combat& cb) {
    int guard = 0;
    while (cb.outcome() == Combat::Outcome::Ongoing && guard++ < 1000) cb.step();
    return cb.outcome();
}

// Deterministic resolution: the same seed replays an identical fight; a strong
// player beats a weak dummy.
void test_combat_deterministic() {
    ContentRegistry r = ContentRegistry::embedded();
    Combatant p = mkCombatant(r, "P", 60, 10, {"quick_jab", "packet_storm"});
    Combatant e = mkCombatant(r, "E", 20, 8, {"quick_jab"});

    Combat a; a.begin(p, e, {Combat::Stakes::Safe, 12345});
    CHECK(runToEnd(a) == Combat::Outcome::Win);
    Combat b; b.begin(p, e, {Combat::Stakes::Safe, 12345});
    CHECK(runToEnd(b) == Combat::Outcome::Win);
    CHECK(a.player().health == b.player().health);   // identical replay
}

// The autonomous roll never repeats a move twice in a row.
void test_combat_no_consecutive() {
    ContentRegistry r = ContentRegistry::embedded();
    Combatant p = mkCombatant(r, "P", 100, 10, {"quick_jab", "packet_storm"});
    Combatant e = mkCombatant(r, "E", 100, 5, {"quick_jab"});
    Combat cb; cb.begin(p, e, {Combat::Stakes::Safe, 777});
    const char* prev = nullptr; int checks = 0;
    for (int i = 0; i < 80 && cb.outcome() == Combat::Outcome::Ongoing; ++i) {
        const bool pturn = cb.playerTurnNext();
        cb.step();
        if (pturn) {
            if (prev) CHECK(std::strcmp(prev, cb.lastMoveName()) != 0);
            prev = cb.lastMoveName(); ++checks;
        }
    }
    CHECK(checks > 3);
}

// A one-shot `guard` is spent whole on the next hit, so a pure-brace Defend rolled while
// the brace is still up buys nothing but overkill. braceOnlyDefend classifies the rows it
// applies to, and the roll re-rolls off them.
void test_brace_only_defend_is_not_recast() {
    ContentRegistry r = ContentRegistry::embedded();
    // Classification first: a bare brace qualifies; a Defend that ALSO pools a shield,
    // arms a trap or stacks the Cipher cut is worth its turn whatever the brace is doing.
    CHECK(braceOnlyDefend(*r.move("checksum_guard")));
    CHECK(braceOnlyDefend(*r.move("null_route")));
    CHECK(!braceOnlyDefend(*r.move("spoof_bubble")));    // pools instead of bracing
    CHECK(!braceOnlyDefend(*r.move("killswitch")));      // arms a trap
    CHECK(!braceOnlyDefend(*r.move("aes_lockbox")));     // stacks the Cipher cut
    CHECK(!braceOnlyDefend(*r.move("packet_storm")));    // not a Defend at all

    // A brace-heavy kit that still owns one attack, against a slow enemy so the player
    // takes runs of turns: the shape that stacks brace onto live brace if nothing stops it.
    Combatant p = mkCombatant(r, "P", 200, 30,
                              {"quick_jab", "checksum_guard", "null_route"});
    Combatant e = mkCombatant(r, "E", 200, 4, {"quick_jab"});
    Combat cb;
    cb.begin(p, e, {Combat::Stakes::Safe, 4242});
    int braces = 0;
    for (int i = 0; i < 200 && cb.outcome() == Combat::Outcome::Ongoing; ++i) {
        const bool pturn = cb.playerTurnNext();
        const int before = cb.player().guard;
        cb.step();
        if (!pturn) continue;
        if (cb.player().guard > before) {   // the player braced this turn
            CHECK(before == 0);             // ...never onto one already standing
            ++braces;
        }
    }
    CHECK(braces > 2);                      // the kit really did brace, repeatedly
}

// stealMaxHpPct MOVES a Health pool: the caster gains the ceiling and the Health inside
// it, the target loses both. A ceiling alone would be unreachable (combat has no heal to
// climb into one), so the transfer is what makes the rider a reward and not just a debuff.
void test_steal_max_health_moves_the_pool() {
    ContentRegistry r = ContentRegistry::embedded();
    const MoveDef* toll = r.move("toll_charge");
    CHECK(toll->stealMaxHpPct > 0);

    // Slow, fat target so the steal lands before anything dies, and the caster opens.
    Combatant p = mkCombatant(r, "P", 100, 30, {"toll_charge"});
    Combatant e = mkCombatant(r, "E", 200, 1, {"quick_jab"});
    Combat cb;
    cb.begin(p, e, {Combat::Stakes::Safe, 31337});
    const int pMaxBefore = cb.player().maxHealth;
    const int eMaxBefore = cb.enemy().maxHealth;
    for (int i = 0; i < 8 && cb.outcome() == Combat::Outcome::Ongoing; ++i) {
        const bool pturn = cb.playerTurnNext();
        cb.step();
        if (pturn) break;
    }
    const int gained = cb.player().maxHealth - pMaxBefore;
    CHECK(gained > 0);                                   // a ceiling crossed
    CHECK(eMaxBefore - cb.enemy().maxHealth == gained);   // ...off the target, exactly
    // The Health came with it: the caster is not sitting under a ceiling it cannot reach.
    CHECK(cb.player().health == cb.player().maxHealth);
}

// A chained move hands its slot to a follow-up step: the entry resolves normally and
// COMMITS the caster's next turn to the step, so both turns are real casts. That is the
// difference from the wind-up it replaces, where the first turn resolved nothing at all.
void test_chained_move_plays_both_halves() {
    ContentRegistry r = ContentRegistry::embedded();
    const MoveDef* lure = r.move("smish_hook");
    CHECK(lure->chainNextId != nullptr);
    CHECK(lure->channelTurns == 1);                      // a chain is not a channel
    // The step is reachable as a step and NOT as a move: nothing can own, equip, be
    // taught or be rolled one, which is why it lives outside the move roster.
    CHECK(r.chainStep(lure->chainNextId) != nullptr);
    CHECK(r.move(lure->chainNextId) == nullptr);

    // A pet holding only the lure: every one of its turns is either the lure or its step,
    // so the alternation is observable without the roll getting a say.
    Combatant p = mkCombatant(r, "P", 400, 50, {"smish_hook"});
    Combatant e = mkCombatant(r, "E", 400, 50, {"quick_jab"});
    Combat cb;
    cb.begin(p, e, {Combat::Stakes::Safe, 1});
    int lures = 0, strikes = 0;
    const char* prev = nullptr;
    for (int i = 0; i < 12 && cb.outcome() == Combat::Outcome::Ongoing; ++i) {
        const bool pturn = cb.playerTurnNext();
        cb.step();
        if (!pturn) continue;
        const bool isLure = std::strcmp(cb.lastMoveName(), "Smish-Hook") == 0;
        if (isLure) ++lures; else ++strikes;
        // Neither half ever resolves as a charge: a chain spends no turn winding up.
        CHECK(!cb.lastWasCharge());
        CHECK(cb.lastDamage() > 0);                      // ...and both halves connect
        // Strictly alternating, and the step always follows its entry.
        if (prev) CHECK(std::strcmp(prev, cb.lastMoveName()) != 0);
        prev = cb.lastMoveName();
    }
    CHECK(lures > 1 && strikes > 1);
}

// The level stats' three curve SHAPES, asserted directly (each is a total function).
// Power and max-Health ACCELERATE past their specialisation point, Defence's rating is a
// straight line, and Defence's tiers are thresholds rather than curves at all.
void test_level_stat_curves() {
    // Power: base rate to the spec point, the higher rate past it, and no ceiling.
    CHECK(levelPowerPct(0) == 0);
    CHECK(levelPowerPct(kLevelPowerSpecPoints) ==
          kLevelPowerSpecPoints * kLevelPowerPctPerPoint);
    CHECK(levelPowerPct(kLevelPowerSpecPoints + 2) ==
          kLevelPowerSpecPoints * kLevelPowerPctPerPoint + 2 * kLevelPowerPctPerSpecPoint);
    CHECK(levelPowerPct(1000) == kLevelPowerSpecPoints * kLevelPowerPctPerPoint +
                                 (1000 - kLevelPowerSpecPoints) * kLevelPowerPctPerSpecPoint);
    // The point of the bend: the point AFTER it is worth more than the one before.
    const int beforeBend = levelPowerPct(kLevelPowerSpecPoints) -
                           levelPowerPct(kLevelPowerSpecPoints - 1);
    const int afterBend = levelPowerPct(kLevelPowerSpecPoints + 2) -
                          levelPowerPct(kLevelPowerSpecPoints + 1);
    CHECK(afterBend > beforeBend);

    CHECK(levelHealthPct(0) == 0);
    CHECK(levelHealthPct(kLevelHealthSpecPoints) ==
          kLevelHealthSpecPoints * kLevelHealthPctPerPoint);
    CHECK(levelHealthPct(1000) == kLevelHealthSpecPoints * kLevelHealthPctPerPoint +
                                  (1000 - kLevelHealthSpecPoints) * kLevelHealthPctPerSpecPoint);

    // Defence does not bend at all: the rating is linear, and the diminishing half lives
    // in the curve a hit is put through (defendedDamage), not in the points.
    CHECK(levelDefenseRating(0) == 0);
    CHECK(levelDefenseRating(-3) == 0);
    CHECK(levelDefenseRating(kStatTier3Points) == kStatTier3Points * kLevelDefensePerPoint);
    CHECK(levelDefenseRating(1000) == 1000 * kLevelDefensePerPoint);   // no ceiling

    // Defence's tiers: nothing at all until the threshold, then the whole bonus.
    CHECK(levelDefensePierceResistPct(kLevelDefensePierceResistPoints - 1) == 0);
    CHECK(levelDefensePierceResistPct(kLevelDefensePierceResistPoints) ==
          kLevelDefensePierceResistPct);
    CHECK(levelDefenseBraceRetainPct(kLevelDefenseBraceRetainPoints - 1) == 0);
    CHECK(levelDefenseBraceRetainPct(kLevelDefenseBraceRetainPoints) ==
          kLevelDefenseBraceRetainPct);
}

// Defence tier 2 in a fight: an over-sized one-shot brace used to bin whatever the hit it
// ate did not need. A committed wall CARRIES that remainder to the next hit instead:
// efficiency, which is the thing the % cut's own ceiling stops it being paid in.
void test_defence_tier_retains_an_unspent_brace() {
    ContentRegistry r = ContentRegistry::embedded();
    // Equal speed so the order is exactly P(brace), E(hit): one brace meeting one hit is
    // the whole question, and a speed edge either way would blur it into several.
    auto run = [&](int defPoints, Combat& out) {
        // A big brace against a small hit, so there is a real remainder to argue about.
        Combatant p = mkCombatant(r, "P", 200, 50, {"onion_layer"});
        const int pts[4] = {0, defPoints, 0, 0};
        applyLevelStatPoints(p, pts);
        Combatant e = mkCombatant(r, "E", 200, 50, {"quick_jab"});
        out.begin(p, e, {Combat::Stakes::Safe, 3, Combat::Opener::BySpeed});
    };
    // Uncommitted: the brace is spent whole on one hit whatever it had left over.
    Combat plain; run(0, plain);
    CHECK(plain.player().braceRetainPct == kBraceRetainBasePct);   // the baseline everyone has
    // Committed: the same brace against the same hit keeps MORE of the remainder.
    Combat spec; run(kLevelDefenseBraceRetainPoints, spec);
    CHECK(spec.player().braceRetainPct ==
          kBraceRetainBasePct + kLevelDefenseBraceRetainPct);
    // One brace, then one hit into it, and compare what is left standing.
    for (int i = 0; i < 2; ++i) { plain.step(); spec.step(); }
    CHECK(spec.player().guard > plain.player().guard);   // investment carries more of it
}

// The Ransomware seizure (RansomSeizure): a FULL Cipher wall with a ransom already running
// stops absorbing and takes the attack that hits it, swinging it out of the brace's own slot
// until the ransom settles, then handing it back. Cipher on its own only ever bought
// survival, which is why the line's defend-heavy pets measured worst of the four.
void test_ransom_seizes_the_attack_that_hits_a_full_wall() {
    ContentRegistry r = ContentRegistry::embedded();
    const MoveDef* cipher = r.move("aes_lockbox");
    const MoveDef* enemyHit = r.move("packet_storm");
    CHECK(cipher->stackDefensePct > 0);                  // it is a Cipher row

    Combatant p = mkCombatant(r, "P", 400, 10, {"aes_lockbox"});
    p.setLine(r, "ransomware");                          // the passive rides the LINE
    p.stage = Stage::Daemon;                             // ...and its arm chance by stage
    Combatant e = mkCombatant(r, "E", 400, 10, {"packet_storm"});
    Combat cb;
    cb.begin(p, e, {Combat::Stakes::Safe, 5});

    // Run until the wall is full, a ransom is running, and a hit has landed into it.
    int slot = -1;
    for (int i = 0; i < 60 && !cb.player().ransomSeizure.holding(); ++i) cb.step();
    CHECK(cb.player().ransomSeizure.holding());          // something was taken
    CHECK(cb.lastSeizure().happened && cb.lastSeizure().onPlayer);   // the screen's cue
    slot = cb.player().ransomSeizure.slot;
    CHECK(slot >= 0);
    // What it took is the attack that hit, and it now occupies the brace's own slot, so
    // the roll, the picker and every readout see it without knowing what a seizure is.
    CHECK(cb.player().moves[slot] == enemyHit);
    CHECK(cb.player().ransomSeizure.heldMove == cipher);  // ...and the brace is waiting
    CHECK(cb.player().ransomTurnsLeft > 0);               // held only while the ransom is

    // Settle the ransom: the seized move goes home and the brace comes back.
    for (int i = 0; i < 40 && cb.player().ransomSeizure.holding(); ++i) cb.step();
    CHECK(!cb.player().ransomSeizure.holding());
    CHECK(cb.player().moves[slot] == cipher);            // given back, same slot
}

// A Cipher cast ARMS the ransom outright: at Boot, where Ransom Note never rolls, so the
// only thing that can have armed it is the brace. A pet without the passive arms nothing.
void test_cipher_cast_arms_the_ransom() {
    ContentRegistry r = ContentRegistry::embedded();
    auto armed = [&](const char* line) {
        Combatant p = mkCombatant(r, "P", 400, 50, {"aes_lockbox"});
        p.setLine(r, line);
        p.stage = Stage::BootSector;
        Combatant e = mkCombatant(r, "E", 400, 5, {"quick_jab"});
        Combat c; c.begin(p, e, {Combat::Stakes::Safe, 5});
        c.step();
        return c.player().ransomArmed;
    };
    CHECK(r.move("aes_lockbox")->armsRansom);
    CHECK(armed("ransomware"));
    CHECK(!armed("phishing"));
}

// WORKED UP: while the ransom pool holds damage, a brace turns a share of it into Power
// and a landed attack turns a share into damage cut, and neither spends the pool.
void test_ransom_pool_works_the_pet_up() {
    ContentRegistry r = ContentRegistry::embedded();
    const int si = stageIndex(Stage::Daemon);
    auto cast = [&](const char* moveId) {
        Combatant p = mkCombatant(r, "P", 400, 50, {moveId});
        p.setLine(r, "ransomware");
        p.stage = Stage::Daemon;
        p.ransomPool = 40;
        p.ransomTurnsLeft = 3;
        Combatant e = mkCombatant(r, "E", 400, 5, {"quick_jab"});
        Combat c; c.begin(p, e, {Combat::Stakes::Safe, 5});
        const Combatant before = c.player();
        c.step();
        CHECK(c.player().ransomPool == 40);
        return std::make_pair(before, c.player());
    };
    const auto brace = cast("null_route");
    CHECK(brace.second.powerMultPct ==
          brace.first.powerMultPct + 40 * kRansomBracePowerPctByStage[si] / 100);
    const auto hit = cast("packet_storm");
    CHECK(hit.second.defense ==
          hit.first.defense + 40 * kRansomStrikeDefensePctByStage[si] / 100);
    // Screen Locker spends its turn the way a brace does, and works the pet up the same.
    const auto lock = cast("screen_locker");
    CHECK(lock.second.powerMultPct ==
          lock.first.powerMultPct + 40 * kRansomBracePowerPctByStage[si] / 100);
}

// A Cipher brace DEMANDS a share of the held pool straight off the opponent, so a body built
// of defend slots still does damage on the turns it braces.
void test_cipher_brace_demands_the_pool() {
    ContentRegistry r = ContentRegistry::embedded();
    Combatant p = mkCombatant(r, "P", 400, 50, {"aes_lockbox"});
    p.setLine(r, "ransomware");
    p.stage = Stage::Daemon;
    p.ransomPool = 40;
    p.ransomTurnsLeft = 3;
    Combatant e = mkCombatant(r, "E", 400, 5, {"quick_jab"});
    Combat c; c.begin(p, e, {Combat::Stakes::Safe, 5});
    c.step();
    CHECK(c.enemy().health == 400 - 40 * r.move("aes_lockbox")->ransomCashPct / 100);
    CHECK(c.player().ransomPool == 40);
}

// Poisoned data (MoveDef::poolRetaliateDot): the Obfuscation ladder's second rung trades
// pool depth for a bite. An enemy attack landing on the live bubble plants a DoT on the
// ATTACKER. It rides the POOL rows on purpose: this line's steals ride its attack moves, and
// a pet with one attack slot and three defend slots almost never equips one, so a conversion
// routed through them never reaches the pets that need it.
void test_obfuscation_pool_salts_whoever_reads_it() {
    ContentRegistry r = ContentRegistry::embedded();
    // The ladder: padding, then a bite for less padding, then both.
    CHECK(r.move("spoof_bubble")->poolRetaliateDot == 0);
    CHECK(r.move("proxy_shell")->poolRetaliateDot > 0);
    CHECK(r.move("bathyspoof")->poolRetaliateDot > r.move("proxy_shell")->poolRetaliateDot);
    CHECK(r.move("bathyspoof")->power > r.move("proxy_shell")->power);   // ...and deeper

    // A phishing pet holding only the salted pool, against an attacker that only swings.
    Combatant p = mkCombatant(r, "P", 300, 30, {"bathyspoof"});
    p.setLine(r, "phishing");
    p.stage = Stage::Daemon;
    Combatant e = mkCombatant(r, "E", 300, 30, {"packet_storm"});
    Combat cb;
    cb.begin(p, e, {Combat::Stakes::Safe, 11});
    cb.step();                                           // P lays the pool
    CHECK(cb.player().shieldHp > 0);
    CHECK(cb.player().poolDotDamage == r.move("bathyspoof")->poolRetaliateDot);
    CHECK(cb.enemy().dotTurnsLeft == 0);                 // nothing has read it yet
    cb.step();                                           // E strikes the bubble
    // The striker is now rotting, and the DoT it carries is the pool's, not its own.
    CHECK(cb.enemy().dotTurnsLeft > 0);
    CHECK(cb.enemy().dotPerTurn == r.move("bathyspoof")->poolRetaliateDot);
    // ...and it costs the enemy real Health, through nothing it can mitigate.
    const int before = cb.enemy().health;
    cb.step();                                           // P again
    cb.step();                                           // E's turn opens with the rot
    CHECK(cb.enemy().health < before);
}

// The Exploit override commands the next move AND breaks the no-consecutive rule:
// it can repeat the move just played. Opening doesn't spend; committing does.
void test_combat_override_breaks_rule() {
    ContentRegistry r = ContentRegistry::embedded();
    Combatant p = mkCombatant(r, "P", 100, 10, {"quick_jab", "packet_storm"});
    Combatant e = mkCombatant(r, "E", 300, 10, {"quick_jab"});   // equal speed → strict alternation
    Combat cb; cb.begin(p, e, {Combat::Stakes::Safe, 42});
    // Resolve the first player turn, note the move it played.
    cb.step();                                   // player acts (player-first on tie)
    const char* m1 = cb.lastMoveName();
    int idx = -1;
    for (int i = 0; i < static_cast<int>(cb.player().moves.size()); ++i)
        if (std::strcmp(cb.player().moves[i]->displayName, m1) == 0) idx = i;
    CHECK(idx >= 0);

    CHECK(cb.exploitReady());
    cb.openPicker();
    CHECK(cb.exploitReady());                   // opening does NOT spend
    while (cb.picker().cursor() != idx) cb.picker().next();
    cb.commitPick();                         // commit the SAME move → spends
    CHECK(!cb.exploitReady());

    cb.step();                                   // enemy turn
    cb.step();                                   // player turn → forced repeat
    CHECK(std::strcmp(cb.lastMoveName(), m1) == 0 && cb.lastByPlayer());
}

// The Exploit picker's USE-ITEM branch: committing an item patches transient
// Health (clamped to max), spends one use, and reports the id back for the Game to
// consume exactly once. The item sits past the moves in the flat picker list.
void test_combat_override_item_use() {
    ContentRegistry r = ContentRegistry::embedded();
    Combatant p = mkCombatant(r, "P", 100, 10, {"quick_jab", "packet_storm"});
    Combatant e = mkCombatant(r, "E", 300, 5, {"quick_jab"});
    Combat cb;
    cb.begin(p, e, {Combat::Stakes::Safe, 42, Combat::Opener::BySpeed,
             /*carryPlayerHealth=*/50, /*exploitUses=*/1});
    CHECK(cb.player().health == 50);
    cb.openPicker({{"dyno_nuggets", "Dyno Nuggets", 30}});
    CHECK(cb.picker().isOpen() && cb.picker().bandRows(ExploitBand::Move) == 2);
    while (cb.picker().bandAt(cb.picker().bandPick()) != ExploitBand::Item)
        cb.picker().next();
    cb.picker().enterBand();
    cb.commitPick();
    CHECK(cb.player().health == 80);             // +30 patch
    CHECK(std::strcmp(cb.lastMoveName(), "PATCH +30") == 0 && cb.lastByPlayer());
    CHECK(!cb.exploitReady());                  // the single use is spent
    const char* used = cb.takeCommittedItem();
    CHECK(used && std::strcmp(used, "dyno_nuggets") == 0);
    CHECK(cb.takeCommittedItem() == nullptr);    // reported exactly once

    // The patch clamps to max Health (no overheal).
    cb.begin(p, e, {Combat::Stakes::Safe, 42, Combat::Opener::BySpeed, /*carryPlayerHealth=*/90, 1});
    cb.openPicker({{"dyno_nuggets", "Dyno Nuggets", 30}});
    while (cb.picker().bandAt(cb.picker().bandPick()) != ExploitBand::Item)
        cb.picker().next();
    cb.picker().enterBand();
    cb.commitPick();
    CHECK(cb.player().health == 100);
}

// exploitUsesPerBattle: >1 lets the override fire more than once; each commit
// spends one, and begin() resets the allowance for the next fight / gauntlet round.
void test_exploit_uses_per_battle() {
    ContentRegistry r = ContentRegistry::embedded();
    Combatant p = mkCombatant(r, "P", 100, 10, {"quick_jab", "packet_storm"});
    Combatant e = mkCombatant(r, "E", 300, 5, {"quick_jab"});
    Combat cb;
    cb.begin(p, e, {Combat::Stakes::Safe, 42, Combat::Opener::BySpeed, -1, /*exploitUses=*/2});
    CHECK(cb.exploitsTotal() == 2 && cb.exploitsLeft() == 2);
    cb.openPicker(); cb.commitPick();       // force a move
    CHECK(cb.exploitsLeft() == 1 && cb.exploitReady());
    cb.openPicker(); cb.commitPick();
    CHECK(cb.exploitsLeft() == 0 && !cb.exploitReady());
    cb.openPicker();
    CHECK(!cb.picker().isOpen());                    // exhausted → won't reopen
    cb.begin(p, e, {Combat::Stakes::Safe, 7, Combat::Opener::BySpeed, -1, 2});
    CHECK(cb.exploitsLeft() == 2);            // a fresh fight restores it

    // The fight waits for as long as the picker is open, and an open one, or a move it
    // forced, does not outlive the fight it was for.
    cb.openPicker();
    CHECK(!cb.step());
    cb.begin(p, e, {Combat::Stakes::Safe, 7, Combat::Opener::BySpeed, -1, 2});
    CHECK(!cb.picker().isOpen() && cb.step());
    const auto firstMoveAfter = [&](bool forced) {
        cb.begin(p, e, {Combat::Stakes::Safe, 7, Combat::Opener::BySpeed, -1, 2});
        if (forced) {
            cb.openPicker();
            cb.picker().next();
            cb.commitPick();
            cb.begin(p, e, {Combat::Stakes::Safe, 8, Combat::Opener::BySpeed, -1, 2});
        } else {
            cb.begin(p, e, {Combat::Stakes::Safe, 8, Combat::Opener::BySpeed, -1, 2});
        }
        std::string moves;
        for (int i = 0; i < 8; ++i) {
            cb.step();
            moves += cb.lastMoveName();
        }
        return moves;
    };
    CHECK(firstMoveAfter(true) == firstMoveAfter(false));
    // Nor does it open on a fight that is over.
    cb.callBeforeFirstBlow(Combat::Outcome::Win);
    cb.openPicker();
    CHECK(!cb.picker().isOpen());
}

// A crew Exploit fired a second time adds to what the first one left, for the kinds that
// count hits and the kinds that count turns.
void test_crew_exploits_stack_when_fired_again() {
    ContentRegistry r = ContentRegistry::embedded();
    const Combatant p = mkCombatant(r, "P", 100, 10, {"quick_jab"});
    const Combatant e = mkCombatant(r, "E", 300, 5, {"quick_jab"});
    const auto fired = [&](CrewExploitKind kind, int magnitude) {
        Combat cb;
        cb.begin(p, e, {Combat::Stakes::Safe, 7, Combat::Opener::BySpeed, -1, 2});
        for (int i = 0; i < 2; ++i) {
            cb.openPicker({}, CrewExploit{"X", kind, magnitude});
            cb.picker().next();
            cb.picker().enterBand();
            CHECK(cb.commitPick());
        }
        return cb;
    };
    CHECK(fired(CrewExploitKind::NegateNextHits, 3).player().crewExploit.charges == 6);
    CHECK(fired(CrewExploitKind::LeechOnHit, 3).player().crewExploit.turns == 6);
}

// End-to-end: A+C in a live fight opens the picker with the combat item, and
// committing it consumes the inventory stack + spends the single use.
void test_combat_item_in_game() {
    Game g{StartMode::Hatched, "paypup"};
    g.startDummyFight(Combat::Stakes::Live);
    CHECK(g.nav() == Game::Nav::Combat);
    const int snacks0 = g.inventory().count("dyno_nuggets");
    CHECK(snacks0 > 0);
    g.model().setHunger(10);
    g.onButton({Button::A, true, true});           // A+C -> open picker
    CHECK(g.combat().picker().isOpen());
    while (g.combat().picker().bandAt(g.combat().picker().bandPick()) != ExploitBand::Item)
        g.onButton(press(Button::A));              // walk the bands to ITEMS
    g.onButton(press(Button::B));                  // open the band
    CHECK(!g.combat().picker().atBands());
    g.onButton(press(Button::B));                  // commit -> use item
    CHECK(g.inventory().count("dyno_nuggets") == snacks0 - 1);
    CHECK(!g.combat().exploitReady());            // single use spent
    CHECK(g.petAteFood("dyno_nuggets"));           // eaten in a fight is still eaten
    CHECK(g.model().hunger() > 10);                // and still fills the pet
    // ...but it answered the fight and not the hunger, so it builds no Food Bond.
    CHECK(g.petRecord().upgrades.bondBp[static_cast<int>(BondSource::Food)] == 0);
}

namespace {
// What every screen may ask, answered by an empty game: fresh records, clocks at rest, and
// moves that go nowhere.
struct ScreenHostProbe : virtual ScreenHost {
    ContentRegistry reg = ContentRegistry::embedded();
    Operator op;
    Pet pet;
    Settings settings;
    Inventory bag;
    DeviceStatus device;
    int sounds = 0;
    const ContentRegistry& content() const override { return reg; }
    const Operator& operatorRecord() const override { return op; }
    const Pet& petRecord() const override { return pet; }
    const Settings& settingsRecord() const override { return settings; }
    const Inventory& inventory() const override { return bag; }
    const DeviceStatus& deviceStatus() const override { return device; }
    const SpriteData* petSprite() const override { return nullptr; }
    int screenBeat() const override { return 0; }
    int fxBeat() const override { return 0; }
    void openDetail() override {}
    void closeDetail() override {}
    void leaveToCarousel() override {}
    void armHoldB() override {}
    void markDirty() override {}
    void playSound(Sound) override { ++sounds; }
};

// The least of a game the Combat screen needs: one fight, and a tally of what the screen
// asked the game to do with it.
struct FightScreenProbe : FightScreenHost, ScreenHostProbe {
    Fight run;
    ShiboleetMeeting meeting;
    int finishes = 0;
    bool handsOff = false;
    const Fight& fight() const override { return run; }
    Fight& liveFight() override { return run; }
    LinkPlay noDuel;
    const LinkPlay& linkPlay() const override { return noDuel; }
    bool combatOutroEligible() const override { return false; }
    uint32_t rivalTeachableMoveMask() const override { return 0; }
    SceneId stageScene() const override { return SceneId{}; }
    const ShiboleetMeeting& shiboleetMeeting() const override { return meeting; }
    void stepGuardianFlock() override {}
    int pickerAsks = 0;
    void openExploitPicker() override { ++pickerAsks; }
    void consumeCombatItem(const char*) override {}
    bool exploreFightLive() const override { return false; }
    bool verdictHandsOff() const override { return handsOff; }
    void finishCombat() override { ++finishes; }
};
}  // namespace

// The Combat screen owns its panel, its stage clock and its input, and drives the fight
// only through its host. B pages the panel and wraps; A asks for a turn; C flees, except
// from an arena bout; the clock steps on kCombatAnimMs and, each time, ages the fight's
// hit clock; closing the screen re-primes the clock.
void test_fight_screen_owns_its_panel_clock_and_input() {
    FightScreenProbe host;
    host.run = Fight::started(FightCaller::Sim);
    host.run.combat.begin(mkCombatant(host.reg, "A", 40, 10, {"packet_storm"}),
                          mkCombatant(host.reg, "B", 40, 10, {"packet_storm"}),
                          {Combat::Stakes::Safe, 7, Combat::Opener::BySpeed, -1, 1});
    FightScreen screen;
    for (int i = 1; i <= kCombatStatPages; ++i) {
        screen.onButton(host, press(Button::B));
        CHECK(screen.statsPage() == i);
    }
    screen.onButton(host, press(Button::B));
    CHECK(screen.statsPage() == 0);                      // wrapped shut
    host.run.turnBeat = host.run.hitBeat = 3;
    screen.onButton(host, press(Button::A));
    CHECK(host.run.combat.lastWasStrike() && host.run.turnBeat == 0 && host.run.hitBeat == 0);

    host.run.caller = FightCaller::Tourney;
    screen.onButton(host, press(Button::C));
    CHECK(!host.run.over());
    host.run.caller = FightCaller::Sim;
    screen.onButton(host, press(Button::C));
    CHECK(host.run.combat.outcome() == Combat::Outcome::Fled);

    screen.closed(1000);
    CHECK(!screen.tick(host, 1000 + kCombatAnimMs - 1));
    const int hit = host.run.hitBeat;
    CHECK(screen.tick(host, 1000 + kCombatAnimMs));
    CHECK(host.run.hitBeat == hit + 1);
    screen.onButton(host, press(Button::B));
    screen.shutPanel();
    CHECK(screen.statsPage() == 0);
}

// Left alone, a fight plays itself a turn at a time and holds its verdict, which closes by
// itself only where nobody is expected at the button.
void test_fight_screen_paces_the_fight() {
    FightScreenProbe host;
    host.run = Fight::started(FightCaller::Sim);
    host.run.combat.begin(mkCombatant(host.reg, "A", 40, 10, {"packet_storm"}),
                          mkCombatant(host.reg, "B", 40, 10, {"packet_storm"}),
                          {Combat::Stakes::Safe, 7, Combat::Opener::BySpeed, -1, 1});
    FightScreen screen;
    const int wait = host.run.beatsForTurn();
    for (int i = 1; i < wait; ++i) screen.beat(host);
    CHECK(host.run.turnBeat == wait - 1 && !host.run.combat.lastWasStrike());
    screen.beat(host);
    CHECK(host.run.turnBeat == 0 && host.run.combat.lastWasStrike());
    for (int i = 0; i < 400 && !host.run.over(); ++i) screen.beat(host);
    CHECK(host.run.over());
    for (int i = 0; i < kExploreRevealHoldBeats * 2; ++i) screen.beat(host);
    CHECK(host.finishes == 0);
    host.handsOff = true;
    screen.beat(host);
    CHECK(host.finishes == 1);
}

// Failing to run hands the rival a free swing, and it lands like any other: its number and
// flash start from the blow, and the next turn waits its full beat.
void test_a_failed_flee_lands_like_any_other_hit() {
    ContentRegistry r = ContentRegistry::embedded();
    int failed = 0;
    for (uint32_t seed = 1; seed <= 40; ++seed) {
        Fight f = Fight::started(FightCaller::Wild);
        f.combat.begin(mkCombatant(r, "A", 90, 10, {"packet_storm"}),
                       mkCombatant(r, "B", 90, 10, {"packet_storm"}),
                       {Combat::Stakes::Live, seed});
        f.turnBeat = f.hitBeat = 9;
        f.flee();
        if (f.over()) continue;
        ++failed;
        CHECK(!f.combat.lastByPlayer() && f.combat.player().health < 90);
        CHECK(f.hitBeat == 0 && f.turnBeat == 0);
    }
    CHECK(failed > 0);
}

namespace {
// The least of a game the encounter intro needs: a bypass item that can be held or not,
// and a record of which way out the screen took, with which wild.
struct EncounterProbe : EncounterHost, ScreenHostProbe {
    const ItemDef* bypass = nullptr;
    int fights = 0, flees = 0, sinkholes = 0;
    std::string lastWild;
    const ItemDef* heldEncounterBypass() const override { return bypass; }
    void fightWild(const CombatEnemy& w) override { ++fights; lastWild = w.name; }
    void resolveFlee(const CombatEnemy& w) override { ++flees; lastWild = w.name; }
    void resolveSinkhole(const ItemDef& d) override { ++sinkholes; CHECK(&d == bypass); }
};
}  // namespace

// The intro cycles Fight and Flee on A, and Sinkhole too only while a bypass is held. B
// takes the row under the cursor and C is the flee shortcut from any row; each hands the
// wild it was opened with to the game, and opening again puts the cursor back on Fight.
void test_encounter_screen_offers_its_wild_three_ways_out() {
    EncounterProbe host;
    CombatEnemy wild{};
    wild.name = "Glitchhog";
    EncounterScreen screen;
    screen.open(wild);
    CHECK(screen.choice() == 0);
    screen.onButton(host, press(Button::A));
    screen.onButton(host, press(Button::A));
    CHECK(screen.choice() == 0);                         // two rows: wrapped to Fight
    screen.onButton(host, press(Button::B));
    CHECK(host.fights == 1 && host.lastWild == "Glitchhog");
    screen.onButton(host, press(Button::A));
    screen.onButton(host, press(Button::B));
    CHECK(host.flees == 1);
    screen.onButton(host, press(Button::C));
    CHECK(host.flees == 2);

    host.bypass = host.reg.item("sinkhole_trap");
    CHECK(host.bypass != nullptr);
    screen.open(wild);
    screen.onButton(host, press(Button::A));
    screen.onButton(host, press(Button::A));
    CHECK(screen.choice() == 2);                         // the third row shows
    screen.onButton(host, press(Button::B));
    CHECK(host.sinkholes == 1 && host.fights == 1 && host.flees == 2);
    screen.onButton(host, press(Button::A));
    CHECK(screen.choice() == 0);
}

// A multi-turn channel move winds up (no damage) then detonates for full power.
void test_combat_channel() {
    ContentRegistry r = ContentRegistry::embedded();
    // Runaway Fork is the roster's one remaining wind-up, and the only row where winding
    // up IS the move, so it is what holds this path. Every other two-beat move CHAINS
    // (MoveDef::chainNextId), which spends both of its turns on something.
    Combatant p = mkCombatant(r, "P", 100, 10, {"runaway_fork"});  // channel 3, power 52
    Combatant e = mkCombatant(r, "E", 100, 10, {"quick_jab"});     // equal speed → P,E,P…
    Combat cb; cb.begin(p, e, {Combat::Stakes::Safe, 1});
    cb.step();                                   // player: wind-up begins
    CHECK(cb.lastByPlayer() && cb.lastWasCharge() && cb.lastDamage() == 0);
    CHECK(cb.enemy().health == 100);             // no payoff yet
    cb.step();                                   // enemy turn
    cb.step();                                   // player: still charging
    CHECK(cb.lastByPlayer() && cb.lastWasCharge() && cb.lastDamage() == 0);
    CHECK(cb.enemy().health == 100);             // ...and still no payoff
    cb.step();                                   // enemy turn
    cb.step();                                   // player: detonate
    CHECK(cb.lastByPlayer() && !cb.lastWasCharge() && cb.lastDamage() == 52);
    CHECK(cb.enemy().health == 48);
}

// MODS passives measurably change the fight.
void test_combat_mod_passives() {
    ContentRegistry r = ContentRegistry::embedded();
    Combatant enemy = mkCombatant(r, "E", 100, 10, {"packet_storm"});  // 12 dmg, fast

    // Firewall Patch defends by its own magnitude (read off the mod row).
    const int fwCut = r.mod("firewall_patch")->magnitude;
    Combatant plain = mkCombatant(r, "P", 100, 5, {"quick_jab"});      // slower → enemy first
    Combat a; a.begin(plain, enemy, {Combat::Stakes::Safe, 5});
    a.step();
    CHECK(a.player().health == 88);                                    // 12 full
    Combatant fire = plain; fire.defense = fwCut;
    Combat b; b.begin(fire, enemy, {Combat::Stakes::Safe, 5});
    b.step();
    CHECK(b.player().health == 100 - defendedDamage(12, fwCut));        // reduced

    // RAID Mirror negates exactly the first incoming hit, then is consumed.
    Combatant mir = plain; mir.mods.arm(ModEffect::RaidMirror);
    Combat c; c.begin(mir, enemy, {Combat::Stakes::Safe, 5});
    c.step();
    CHECK(c.player().health == 100);                                   // first hit negated
    c.step(); c.step();                                               // player, then enemy again
    CHECK(c.player().health == 88);                                    // mirror gone → full hit

    // Clock-Speed Boost flips initiative: enemy(12) outspeeds base(10), the boost wins.
    Combatant base = mkCombatant(r, "P", 100, kCombatBaseSpeed, {"quick_jab"});
    Combatant fast = mkCombatant(r, "E", 100, 12, {"quick_jab"});
    Combat d; d.begin(base, fast, {Combat::Stakes::Safe, 9});
    CHECK(!d.playerActsFirst());
    Combatant boosted = base; boosted.speed += r.mod("clock_speed_boost")->magnitude;
    Combat eC; eC.begin(boosted, fast, {Combat::Stakes::Safe, 9});
    CHECK(eC.playerActsFirst());
}

// Stakes: safe flee quits immediately (Sim-Battle C). makePlayer/Enemy builders
// wire stage→maxHealth, the default move, and mod passives.
void test_combat_builders_and_flee() {
    ContentRegistry r = ContentRegistry::embedded();
    const CreatureDef* pet = r.creature("paypup");        // Process → 2 slots, 60 HP
    MoveLoadout ml = MoveLoadout::starting();
    ModSlots mods = ModSlots::starting();                   // Firewall + Clock-Speed equipped
    Combatant pc = makePlayerCombatant(r, *pet, ml, mods);
    CHECK(pc.maxHealth == kMaxHealthByStage[stageIndex(Stage::Process)]);
    // One pool entry per unlocked slot: slot 0's equipped packet_storm, and
    // slot 1 falls back to the Quick Jab default (the starter leaves it unequipped).
    CHECK(pc.moves.size() == 2);
    CHECK(std::strcmp(pc.moves[0]->id, "packet_storm") == 0);
    CHECK(std::strcmp(pc.moves[1]->id, "quick_jab") == 0);
    CHECK(pc.speed == kCombatBaseSpeed + r.mod("clock_speed_boost")->magnitude);  // Clock-Speed read
    CHECK(pc.defense == r.mod("firewall_patch")->magnitude);                 // Firewall read

    CombatEnemy spec{"Dummy", "SPR_PET_CACHEMUTT", 1, 30, 8, {"quick_jab"}};
    Combatant ec = makeEnemyCombatant(r, spec);
    CHECK(ec.maxHealth == 30 && ec.diffPips == 1 && ec.moves.size() == 1);

    Combat cb; cb.begin(pc, ec, {Combat::Stakes::Safe, 3});
    cb.flee();
    CHECK(cb.outcome() == Combat::Outcome::Fled);          // safe stakes → instant quit
}

// MODS equip flow: open an empty slot's picker, choose a spare, inspect its detail
// then equip it (no confirm for an empty slot). The mod is CONSUMED out of
// the spare pool: equipping is permanent.
void test_mods_equip_flow() {
    Game g{StartMode::Hatched};
    enterLoadoutTab(g, 0);
    CHECK(g.nav() == Game::Nav::Submenu);
    Framebuffer fb(kActiveW, kActiveH);
    g.render(fb);
    CHECK(hasDarkInk(fb, 0, 0, kActiveW, kActiveH));     // list grayscale

    g.onButton(press(Button::A));                  // slot 1 -> slot 2
    g.onButton(press(Button::A));                  // slot 2 -> slot 3 (empty)
    CHECK(g.petRecord().mods.equipped(2) == nullptr);
    g.onButton(press(Button::B));                  // open slot 3 picker
    CHECK(g.nav() == Game::Nav::Detail);
    g.render(fb);
    CHECK(hasDarkInk(fb, 0, 0, kActiveW, kActiveH));     // picker grayscale
    g.onButton(press(Button::B));                  // open the first spare's detail
    Framebuffer det = fb;
    g.render(det);
    CHECK(hasDarkInk(det, 0, 0, kActiveW, kActiveH));    // detail grayscale
    CHECK(g.petRecord().mods.equipped(2) == nullptr);          // inspecting equips nothing yet
    // C backs out of the detail to the picker without equipping.
    tapC(g);
    CHECK(g.nav() == Game::Nav::Detail && g.petRecord().mods.equipped(2) == nullptr);
    g.onButton(press(Button::B));                  // re-open detail
    g.onButton(press(Button::B));                  // EQUIP from the detail
    CHECK(g.nav() == Game::Nav::Submenu);
    const char* installed = g.petRecord().mods.equipped(2);
    CHECK(installed != nullptr);                    // a spare is now installed there
    CHECK(!g.operatorRecord().modPool.owns(installed));  // consumed out of the pool (permanent)
}

// MODS overwrite confirm: equipping over a slot that already holds a
// different mod opens the inline Cancel/Confirm "discards {current}; permanent"
// warning. Confirm installs the new mod and DISCARDS the old one; Cancel leaves the
// slot unchanged and the spare un-consumed.
void test_mods_overwrite_confirm() {
    // Confirm path. Slot 0 holds Firewall Patch; selecting a spare opens its detail
    // and EQUIP raises the overwrite confirm back on the picker.
    { Game g{StartMode::Hatched};
      enterLoadoutTab(g, 0);          // slot 1 holds Firewall Patch
      CHECK(std::strcmp(g.petRecord().mods.equipped(0), "firewall_patch") == 0);
      g.onButton(press(Button::B));                // open slot 1 picker (rows = spares)
      const char* spare = g.operatorRecord().modPool.owned().front().id;  // first available spare
      g.onButton(press(Button::B));                // open the spare's detail
      g.onButton(press(Button::B));                // EQUIP -> inline confirm on picker
      CHECK(g.nav() == Game::Nav::Detail);         // still in the picker (confirm up)
      Framebuffer fb(kActiveW, kActiveH); g.render(fb);
      CHECK(hasDarkInk(fb, 0, 0, kActiveW, kActiveH));
      g.onButton(press(Button::A));                // Cancel -> Confirm
      g.onButton(press(Button::B));                // commit
      CHECK(g.nav() == Game::Nav::Submenu);
      CHECK(std::strcmp(g.petRecord().mods.equipped(0), spare) == 0);   // new mod installed
      CHECK(g.petRecord().mods.slotOf("firewall_patch") == -1);         // old mod discarded
      CHECK(!g.operatorRecord().modPool.owns("firewall_patch")); }  // not returned to pool

    // Cancel path leaves the slot unchanged and the spare un-consumed.
    { Game g{StartMode::Hatched};
      enterLoadoutTab(g, 0);
      const char* spare = g.operatorRecord().modPool.owned().front().id;
      g.onButton(press(Button::B));                // open slot 1 picker
      g.onButton(press(Button::B));                // open the spare's detail
      g.onButton(press(Button::B));                // EQUIP -> confirm (default Cancel)
      g.onButton(press(Button::B));                // B on Cancel -> abort
      CHECK(std::strcmp(g.petRecord().mods.equipped(0), "firewall_patch") == 0);
      CHECK(g.operatorRecord().modPool.owns(spare)); }            // spare still held (not consumed)
}

// The ONE-SHOT caveat is drawn for a consumed-on-trigger mod and absent otherwise. It is
// prose, so it draws no HOT: on a page where no gate is failing HOT appears
// nowhere.
void test_mod_detail_oneshot() {
    ContentRegistry r = ContentRegistry::embedded();
    const ModDef* oneShot = r.mod("raid_mirror");
    CHECK(oneShot && oneShot->oneShot);
    ModDef reuse = *oneShot;
    reuse.oneShot = false;

    Framebuffer os(kActiveW, kActiveH), ru(kActiveW, kActiveH);
    ModSlots slots;
    ModPool pool;
    const ModHoldings load{slots, pool};
    ModDetailView dv;
    dv.slot = 2;
    dv.petLevel = modEquipLevel(*oneShot);
    dv.storageCap = kModCopyCapBase;
    drawModDetail(os, r, load, *oneShot, dv);
    drawModDetail(ru, r, load, reuse, dv);
    bool differ = false;
    bool hot = false;
    // From the panel top down, so the name row's own 1-SHOT tag can't count as the caveat.
    for (int y = 56; y < kActiveH; ++y)
        for (int x = 0; x < kActiveW; ++x) {
            if (os.get(x, y) != ru.get(x, y)) differ = true;
            if (os.get(x, y) == palColor(Pal::HOT)) hot = true;
        }
    CHECK(differ);
    CHECK(!hot);
}

// A mod holds at most one slot per pet: install() refuses an id already occupying a
// different slot, and doesn't consume a spare on refusal.
void test_loadout_one_slot_per_mod() {
    ModSlots l;
    ModPool pool;
    CHECK(pool.grant("firewall_patch", kModCopyCapBase));
    CHECK(pool.grant("firewall_patch", kModCopyCapBase));
    CHECK(pool.countOf("firewall_patch") == 2);
    l.install(0, "firewall_patch", pool);
    CHECK(std::strcmp(l.equipped(0), "firewall_patch") == 0);
    CHECK(pool.countOf("firewall_patch") == 1);

    l.install(1, "firewall_patch", pool);
    CHECK(l.equipped(1) == nullptr);
    CHECK(pool.countOf("firewall_patch") == 1);
}

// mod effects are DATA-DRIVEN (effectKind + magnitude): makePlayerCombatant
// reads each equipped mod and pokes the matching Combatant field, replacing the old
// hardcoded per-mod `if`. A line-affinity mod adds its bonus only for a matching line.
void test_mod_effects_data_driven() {
    ContentRegistry r = ContentRegistry::embedded();
    const CreatureDef* pet = r.creature("paypup");        // Process, ransomware line
    CHECK(pet && pet->line && std::strcmp(pet->line, "ransomware") == 0);
    MoveLoadout ml = MoveLoadout::starting();
    ModSlots empty;                                        // no slots filled
    Combatant base = makePlayerCombatant(r, *pet, ml, empty);
    auto build = [&](const char* mod) {
        ModSlots l; l.setEquipped(0, mod);
        return makePlayerCombatant(r, *pet, ml, l);
    };
    // Magnitudes come off the ROW, not from a number restated here: what these pin is
    // that the row reaches the combatant, and a balance pass must not be able to fail it.
    auto mag = [&](const char* id) { return r.mod(id)->magnitude; };
    // PowerPct is a MULTIPLIER on the pet's own output, not a flat add (combat_factory.cpp).
    CHECK(build("crypto_coprocessor").powerMultPct ==
          base.powerMultPct * (100 + mag("crypto_coprocessor")) / 100);
    CHECK(build("tpm_chip").defense == base.defense + mag("tpm_chip"));
    CHECK(build("solid_state_cache").maxHealth == base.maxHealth + mag("solid_state_cache"));
    Combatant oc = build("overclock_chip");
    CHECK(oc.speed == base.speed + 5);                                  // +speed
    CHECK(oc.powerMultPct == base.powerMultPct * (100 - 8) / 100);      // ...at a power cost
    CHECK(build("honeytoken").mods.mag(ModEffect::Thorns) == 4);
    CHECK(build("deadman_switch").mods.mag(ModEffect::DeathBlast) == 12);
    // Line affinity: Cipher ASIC is +32 DEF generic, +40 more for a Ransomware pet (=72).
    CHECK(build("cipher_asic").defense == base.defense + 72);
    // The plain-magnitude originals apply their row value straight through.
    CHECK(build("firewall_patch").defense == base.defense + r.mod("firewall_patch")->magnitude);
    CHECK(build("clock_speed_boost").speed == base.speed + r.mod("clock_speed_boost")->magnitude);
    CHECK(build("raid_mirror").mods.armed(ModEffect::RaidMirror));
}

// Backup Drive's death-save (ItemEffect::ArmCombatShieldBuff, save v30) is NOT the RAID
// Mirror's negate-the-first-hit: a survivable hit lands in full and leaves the drive
// untouched, so it's still there for the blow that actually puts the pet down.
void test_backup_drive_death_save_ignores_survivable_hits() {
    ContentRegistry r = ContentRegistry::embedded();
    Combatant pc = mkCombatant(r, "P", 100, 5, {"quick_jab"});
    pc.itemShield = true;
    Combatant e = mkCombatant(r, "E", 100, 12, {"packet_storm"});  // fast → hits first
    Combat c; c.begin(pc, e, {Combat::Stakes::Safe, 5});             // full Health: survivable
    c.step();
    CHECK(c.player().health < 100);              // the hit landed in full...
    CHECK(c.player().health > 0);
    CHECK(c.player().itemShield);                // ...and the drive is still held
    CHECK(c.player().backupUse == Combatant::BackupUse::None);
}

// A pet that goes down is restored with half its MAX Health, measured from where it
// actually landed, so the same drive gives back the same amount whatever knocked it
// over. Records BackupUse::Restored (unlike mirrorFired, not reset per-turn) so Game can
// clear the buff's timed save-side deadline once the fight ends.
void test_backup_drive_death_save_restores_half_max_health() {
    ContentRegistry r = ContentRegistry::embedded();
    Combatant pc = mkCombatant(r, "P", 100, 5, {"quick_jab"});
    pc.itemShield = true;
    Combatant e = mkCombatant(r, "E", 100, 12, {"quick_jab"});
    // begin() always resets Health to maxHealth unless told to carry a wounded value in
    // (the gauntlet no-heal-between-rounds path): use that to start on death's door.
    Combat c; c.begin(pc, e, {Combat::Stakes::Safe, 5, Combat::Opener::BySpeed,
                       /*carryPlayerHealth=*/1});
    const int jab = r.move("quick_jab")->power;
    c.step();
    // 1 Health, minus the jab that took it under, plus the drive's half of max (50).
    CHECK(c.player().health == 1 - jab + 50);
    CHECK(c.player().health > 0);
    CHECK(!c.player().itemShield);               // spent
    CHECK(c.player().backupUse == Combatant::BackupUse::Restored);  // Game reads this post-fight
    CHECK(c.outcome() != Combat::Outcome::Lose); // the fight did NOT end here

    // A blow that lands on exactly 0 puts the pet down too, so it spends the drive.
    c.begin(pc, e, {Combat::Stakes::Safe, 5, Combat::Opener::BySpeed, jab});
    c.step();
    CHECK(c.player().health == 50 && c.outcome() == Combat::Outcome::Ongoing);
    CHECK(c.player().backupUse == Combatant::BackupUse::Restored);
}

// The save asks one question: is this pet down?, so it needs to know nothing about
// what put it there: a fatal DoT tick at turn-start restores exactly like a fatal hit.
void test_backup_drive_death_save_covers_a_fatal_dot() {
    ContentRegistry r = ContentRegistry::embedded();
    Combatant pc = mkCombatant(r, "P", 100, 12, {"quick_jab"});   // fast → its turn first
    pc.itemShield = true;
    pc.dotPerTurn = 8;
    pc.dotTurnsLeft = 3;
    Combatant e = mkCombatant(r, "E", 100, 5, {"quick_jab"});
    Combat c; c.begin(pc, e, {Combat::Stakes::Safe, 5, Combat::Opener::BySpeed,
                       /*carryPlayerHealth=*/5});
    c.step();                                    // the pet's turn opens with the rot tick
    CHECK(c.player().health == 5 - 8 + 50);      // rotted under, then restored
    CHECK(c.player().backupUse == Combatant::BackupUse::Restored);
    CHECK(c.outcome() != Combat::Outcome::Lose);
}

// ...and it is a restore, not immortality: half of max added to a deep enough hole still
// leaves the pet under, and it dies. This is the case that keeps the save honest: it
// falls straight out of adding a fixed amount rather than setting a floor.
void test_backup_drive_death_save_loses_to_overkill() {
    ContentRegistry r = ContentRegistry::embedded();
    Combatant pc = mkCombatant(r, "P", 100, 12, {"quick_jab"});
    pc.itemShield = true;
    pc.dotPerTurn = 90;                          // 5 - 90 = -85, past the drive's 50
    pc.dotTurnsLeft = 3;
    Combatant e = mkCombatant(r, "E", 100, 5, {"quick_jab"});
    Combat c; c.begin(pc, e, {Combat::Stakes::Safe, 5, Combat::Opener::BySpeed,
                       /*carryPlayerHealth=*/5});
    c.step();
    CHECK(c.player().health == 0);               // clamped at the floor, and gone
    CHECK(c.player().backupUse == Combatant::BackupUse::Overwhelmed);  // spent trying
    CHECK(c.outcome() == Combat::Outcome::Lose);
}

// Thorns (Honeytoken) reflects onto any attacker; Deadman Switch blasts the
// enemy when the pet is KO'd (a mutual KO resolves as a Win via enemy-death priority).
void test_mod_thorns_and_deathblast() {
    ContentRegistry r = ContentRegistry::embedded();
    // Thorns: a fast enemy hits the player and takes the reflect back.
    Combatant pc = mkCombatant(r, "P", 100, 5, {"quick_jab"});
    pc.mods.arm(ModEffect::Thorns, 4);
    Combatant enemy = mkCombatant(r, "E", 100, 12, {"quick_jab"});     // fast → acts first
    Combat c; c.begin(pc, enemy, {Combat::Stakes::Safe, 5});
    c.step();                                                          // enemy hits player
    CHECK(c.player().health < 100);                                    // player took the hit
    CHECK(c.enemy().health == 96);                                     // ...reflected 4 back
    // Deadman Switch: a hit that KOs the pet blasts the enemy for deathBlast. A blast
    // that also drops the enemy is a mutual KO → resolves as a Win (enemy-death priority).
    Combatant weak = mkCombatant(r, "P", 5, 5, {"quick_jab"});
    weak.mods.arm(ModEffect::DeathBlast, 12);
    Combatant strong = mkCombatant(r, "E", 12, 12, {"packet_storm"});  // 12 dmg → KOs the 5hp pet
    Combat d; d.begin(weak, strong, {Combat::Stakes::Safe, 5});
    d.step();                                                          // enemy KO → deathblast
    CHECK(d.player().health == 0);
    CHECK(d.enemy().health == 0);                                      // 12 - 12 parting blast
    CHECK(d.outcome() == Combat::Outcome::Win);                        // mutual KO = a Win
    // A blast that does NOT finish the enemy is still a Loss (no free win).
    Combatant weak2 = mkCombatant(r, "P", 5, 5, {"quick_jab"});
    weak2.mods.arm(ModEffect::DeathBlast, 12);
    Combatant tank = mkCombatant(r, "E", 40, 12, {"packet_storm"});    // survives the 12 blast
    Combat d2; d2.begin(weak2, tank, {Combat::Stakes::Safe, 5});
    d2.step();
    CHECK(d2.enemy().health == 28);                                    // 40 - 12
    CHECK(d2.outcome() == Combat::Outcome::Lose);
}

// --- THE HIT PIPELINE'S ORDER ---------------------------------------------------------
//
// applyEffect carries one damage value through a fixed run of phases (combat.h names them
// in running order). Several are only CORRECT in their current slot, and nothing about the
// code says so: reordering two of them still compiles and still passes every gate that
// only checks a final number. These pin the orderings that would otherwise be prose.
//
// Each is one short fight with the phases in question armed, arranged so the two possible
// orders give DIFFERENT answers. A gate that both orders satisfy would be worthless here.

// FIRST STRIKE is claimed in swingDamage, before anything on the far side has a say, so
// the opening blow is doubled and then capped, not capped and then doubled.
void test_pipeline_first_strike_lands_before_the_ceilings() {
    ContentRegistry r = ContentRegistry::embedded();
    Combatant pc = mkCombatant(r, "P", 100, 5, {"quick_jab"});
    pc.mods.arm(ModEffect::MaxHitCapPct, 25);            // ECC, in capAndSplit
    Combatant e = mkCombatant(r, "E", 100, 5, {"buffer_overflow"});   // 20 power
    e.firstStrikeMult = 2;                               // Speed T1, in swingDamage
    Combat c; c.begin(pc, e, {Combat::Stakes::Safe, 5, Combat::Opener::Enemy});
    c.step();
    // Doubled to 40, then the cap refuses all but 25. Were the cap first it would be inert
    // against a 20 hit and the double would land 40: twice as much through a mod bought
    // to stop exactly that.
    CHECK(c.player().health == 75);
}

// The three post-mitigation ceilings compose in one order: ECC caps the hit, THEN the Load
// Balancer splits what is left. Reversed, the cap measures a hit the split already shrank
// and stops binding at all.
void test_pipeline_ecc_caps_before_the_balancer_splits() {
    ContentRegistry r = ContentRegistry::embedded();
    Combatant pc = mkCombatant(r, "P", 100, 5, {"quick_jab"});
    pc.mods.arm(ModEffect::MaxHitCapPct, 10);
    pc.mods.arm(ModEffect::LoadBalance, 5, 50);          // threshold 5, half deferred
    Combatant e = mkCombatant(r, "E", 100, 5, {"buffer_overflow"});   // 20 power
    Combat c; c.begin(pc, e, {Combat::Stakes::Safe, 5, Combat::Opener::Enemy});
    c.step();
    CHECK(c.player().health == 95);        // 20 -> cap 10 -> split 5 now
    c.step();                              // the deferred half comes due at turn-start
    CHECK(c.player().health == 90);        // ...for 10 in total, not the 20 a reorder lands
}

// The min-1 penetration floor lives INSIDE the mitigation branch, so it cannot resurrect a
// hit something else deliberately deleted. A floor applied after the whole phase would put
// a point of chip damage through a RAID Mirror, which is the one thing that mod is for.
void test_pipeline_floor_does_not_resurrect_a_negated_hit() {
    ContentRegistry r = ContentRegistry::embedded();
    Combatant pc = mkCombatant(r, "P", 100, 5, {"quick_jab"});
    pc.mods.arm(ModEffect::RaidMirror);
    Combatant e = mkCombatant(r, "E", 100, 5, {"buffer_overflow"});
    Combat c; c.begin(pc, e, {Combat::Stakes::Safe, 5, Combat::Opener::Enemy});
    c.step();
    CHECK(c.player().health == 100);                     // zero, not one
    CHECK(c.player().mirrorFired);
}

// A MIRRORED hit carries no riders: the negation is of the whole hit, not of its damage
// half. This is the only suppression the rider phase honours, which is why it reads
// mirrorFired and nothing else.
void test_pipeline_a_mirrored_hit_plants_no_riders() {
    ContentRegistry r = ContentRegistry::embedded();
    Combatant pc = mkCombatant(r, "P", 100, 5, {"quick_jab"});
    pc.mods.arm(ModEffect::RaidMirror);
    Combatant e = mkCombatant(r, "E", 100, 5, {"system_hang"});       // lockTurns 2
    Combat c; c.begin(pc, e, {Combat::Stakes::Safe, 5, Combat::Opener::Enemy});
    c.step();
    CHECK(c.player().lockedTurnsLeft == 0);
}

// A hit an Obfuscation pool swallows WHOLE lands NO rider: a rider rides on damage, and
// the pool ate the damage. Economy, not keyword: the pool counters a move that bought both.
void test_pipeline_a_soaked_hit_lands_no_rider() {
    ContentRegistry r = ContentRegistry::embedded();
    auto hit = [&](const char* moveId, int pool) {
        Combatant pc = mkCombatant(r, "P", 100, 5, {"quick_jab"});
        pc.shieldHp = pool;
        Combatant e = mkCombatant(r, "E", 100, 5, {moveId});
        Combat c; c.begin(pc, e, {Combat::Stakes::Safe, 5, Combat::Opener::Enemy});
        c.step();
        return c.player();
    };
    CHECK(hit("system_hang", 40).lockedTurnsLeft == 0);   // 10 power + stun 2
    CHECK(hit("c2_hijack", 40).scrambleTurns == 0);       //  8 power + scramble 3
    CHECK(hit("data_rot", 40).dotTurnsLeft == 0);         //  6 power + DoT 5x3
    CHECK(hit("system_hang", 40).health == 100);          // nothing reached Health either

    // A pool that only PARTLY covers the hit stops nothing: some of it landed, and a rider
    // is not a thing you take a share of.
    CHECK(hit("system_hang", 4).lockedTurnsLeft == 2);
    CHECK(hit("system_hang", 0).lockedTurnsLeft == 2);
}

// A PURE RIDER (a cast that deals no damage) reaches the pet through everything, because
// every defence in the pipeline absorbs damage and there is none to absorb. This is the
// promise the loadout screen makes, so it is asserted against each interceptor in turn
// rather than in one fight that happens to meet none of them.
void test_pure_rider_reaches_the_pet_through_every_defence() {
    ContentRegistry r = ContentRegistry::embedded();
    // No such move ships yet (the band is a board item), so the gate builds one. That is
    // the point: the RULE holds before the content does, and the content lands against it.
    static const MoveDef kPureStun{"t_pure_stun", "Pure Stun", MoveDef::Kind::Attack,
                                   /*power=*/0, 1, "", Stage::BootSector, nullptr,
                                   0, 0, 0, 0, /*armorPiercePct=*/0, /*lockTurns=*/2};
    auto cast = [&](void (*arm)(Combatant&)) {
        Combatant pc = mkCombatant(r, "P", 200, 5, {"quick_jab"});
        arm(pc);
        Combatant e = mkCombatant(r, "E", 200, 5, {"quick_jab"});
        e.moves.clear();
        e.moves.push_back(&kPureStun);
        Combat c; c.begin(pc, e, {Combat::Stakes::Safe, 5, Combat::Opener::Enemy});
        c.step();
        return c.player();
    };
    CHECK(cast([](Combatant&) {}).lockedTurnsLeft == 2);                    // undefended
    CHECK(cast([](Combatant& p) { p.shieldHp = 500; }).lockedTurnsLeft == 2);   // deep pool
    CHECK(cast([](Combatant& p) { p.shieldHp = 500; }).shieldHp == 500);        // ...untouched
    CHECK(cast([](Combatant& p) { p.mods.arm(ModEffect::RaidMirror); })
              .lockedTurnsLeft == 2);                                        // mirror
    // ...and the mirror is not SPENT by a cast it never had damage to negate.
    CHECK(cast([](Combatant& p) { p.mods.arm(ModEffect::RaidMirror); })
              .mods.armed(ModEffect::RaidMirror));
    CHECK(cast([](Combatant& p) { p.guard = 30; }).lockedTurnsLeft == 2);          // brace
    CHECK(cast([](Combatant& p) { p.guard = 30; }).guard == 30);                   // ...intact
}

// The swarm was the one interceptor that took a pure rider, because a replica ate any hit
// whatever its damage. A body stands in front of damage; it cannot stand in front of a
// stun, so the cast goes past it to the worm that owns it.
void test_pure_rider_goes_past_the_swarm_to_the_worm() {
    ContentRegistry r = ContentRegistry::embedded();
    static const MoveDef kPureStun{"t_pure_stun2", "Pure Stun", MoveDef::Kind::Attack,
                                   /*power=*/0, 1, "", Stage::BootSector, nullptr,
                                   0, 0, 0, 0, /*armorPiercePct=*/0, /*lockTurns=*/2};
    // Every seed, not one: interception is a weighted draw, so a single fight could miss
    // the replica branch and pass while telling us nothing.
    for (uint32_t seed = 1; seed <= 40; ++seed) {
        Combatant pc = mkCombatant(r, "P", 400, 5, {"quick_jab"});
        pc.wormReplicaCount = 3;
        for (int i = 0; i < 3; ++i) pc.wormReplicas[i] = WormReplica{true, 30, 30};
        Combatant e = mkCombatant(r, "E", 400, 5, {"quick_jab"});
        e.moves.clear();
        e.moves.push_back(&kPureStun);
        Combat c; c.begin(pc, e, {Combat::Stakes::Safe, seed, Combat::Opener::Enemy});
        c.step();
        CHECK(c.player().lockedTurnsLeft == 2);        // the pet, every time
        CHECK(c.player().wormReplicaCount == 3);       // and no body spent stopping it
    }
}

// ...while a DAMAGING hit is still intercepted by the swarm, which is what a swarm is for.
// Without this the gate above would also pass on a replica system that had stopped working.
void test_the_swarm_still_eats_a_damaging_hit() {
    ContentRegistry r = ContentRegistry::embedded();
    int intercepted = 0;
    for (uint32_t seed = 1; seed <= 40; ++seed) {
        Combatant pc = mkCombatant(r, "P", 400, 5, {"quick_jab"});
        pc.wormReplicaCount = 3;
        for (int i = 0; i < 3; ++i) pc.wormReplicas[i] = WormReplica{true, 30, 30};
        Combatant e = mkCombatant(r, "E", 400, 5, {"system_hang"});   // 10 power + stun
        Combat c; c.begin(pc, e, {Combat::Stakes::Safe, seed, Combat::Opener::Enemy});
        c.step();
        if (c.player().lockedTurnsLeft == 0) ++intercepted;           // a body took it
    }
    CHECK(intercepted > 20);        // the swarm is still doing its job, and by a mile
}

// A SELF-BUFF pays on damage dealt to anything. A power siphon swallowed whole by a bubble
// still takes the Power, and pays the thief more than the victim lost, so two siphoning
// kits ramp each other instead of trading the same number back and forth.
void test_siphon_pays_through_a_bubble_and_nets_positive() {
    ContentRegistry r = ContentRegistry::embedded();
    Combatant pc = mkCombatant(r, "P", 200, 5, {"quick_jab"});
    pc.shieldHp = 500;
    Combatant e = mkCombatant(r, "E", 200, 5, {"dropped_packet"});   // 8 power, siphon 12%
    Combat c; c.begin(pc, e, {Combat::Stakes::Safe, 5, Combat::Opener::Enemy});
    const int before = c.player().powerMultPct;
    c.step();
    const int stolen = before * 12 / 100;
    CHECK(c.player().health == 200);                                   // nothing reached Health
    CHECK(c.player().powerMultPct == before - stolen);
    CHECK(c.enemy().powerMultPct == before + stolen * kStealPowerGainPct / 100);
    CHECK(c.enemy().powerMultPct - before > stolen);
}

// A siphon is a transfer all the way down: at the floor the victim has nothing left to lose,
// so the thief gains nothing either, and a stat already under the floor is not raised to it.
void test_siphon_pays_only_what_the_floor_lets_go() {
    ContentRegistry r = ContentRegistry::embedded();
    const auto gained = [&](int victimPower, float victimSpeed) {
        Combatant p = mkCombatant(r, "P", 5000, 5, {"quick_jab"});
        p.powerMultPct = victimPower;
        p.speed = victimSpeed;
        Combatant e = mkCombatant(r, "E", 5000, 5, {"spear_strike"});   // Power and speed
        e.shieldHp = 500;                                             // the speed half's bubble
        Combat c; c.begin(p, e, {Combat::Stakes::Safe, 5, Combat::Opener::Enemy});
        const Combatant before = c.enemy(), was = c.player();
        c.step();
        CHECK(c.player().powerMultPct <= was.powerMultPct && c.player().speed <= was.speed);
        const int lost = was.powerMultPct - c.player().powerMultPct;
        CHECK(c.enemy().powerMultPct - before.powerMultPct == lost * kStealPowerGainPct / 100);
        CHECK(c.enemy().speed - before.speed == was.speed - c.player().speed);
        return lost;
    };
    CHECK(gained(100, 64) > 0);
    CHECK(gained(kStealPowerFloorPct + 1, 64) == 1);         // one point above it: one point
    CHECK(gained(kStealPowerFloorPct, kStealSpeedFloor) == 0);
    CHECK(gained(kStealPowerFloorPct / 2, 64) == 0);
}

// THE LURE: any attack a Phishing pet lands siphons a little Power, whatever row swung it,
// and a pet off the line siphons nothing with the very same row.
void test_phishing_lure_siphons_on_any_hit() {
    ContentRegistry r = ContentRegistry::embedded();
    auto after = [&](const char* line) {
        Combatant p = mkCombatant(r, "P", 400, 50, {"packet_storm"});   // no steal field
        p.setLine(r, line);
        p.stage = Stage::Daemon;
        Combatant e = mkCombatant(r, "E", 400, 5, {"quick_jab"});
        Combat c; c.begin(p, e, {Combat::Stakes::Safe, 5});
        const int before = c.enemy().powerMultPct;
        c.step();
        return std::make_pair(before, c.enemy().powerMultPct);
    };
    const auto lured = after("phishing");
    CHECK(lured.second == lured.first - lured.first *
                                          kPhishLureSiphonPctByStage[stageIndex(Stage::Daemon)] /
                                          100);
    const auto plain = after("worm");
    CHECK(plain.second == plain.first);
}

// ...and the same for a hit a worm copy ate: the Lockout stack banks whichever body took it.
void test_lockout_stack_pays_when_a_replica_eats_the_hit() {
    ContentRegistry r = ContentRegistry::embedded();
    int eaten = 0;
    for (uint32_t seed = 1; seed <= 40; ++seed) {
        Combatant pc = mkCombatant(r, "P", 400, 5, {"quick_jab"});
        pc.wormReplicaCount = 3;
        for (int i = 0; i < 3; ++i) pc.wormReplicas[i] = WormReplica{true, 300, 300};
        Combatant e = mkCombatant(r, "E", 400, 5, {"payload_drop"});
        Combat c; c.begin(pc, e, {Combat::Stakes::Safe, seed, Combat::Opener::Enemy});
        c.step();
        if (c.player().health == 400) ++eaten;
        CHECK(c.enemy().stackPowerBonus == r.move("payload_drop")->stackPowerPct);
    }
    CHECK(eaten > 20);
}

// A DoT rider STACKS: its per-turn damage adds to what is already ticking, and the clock
// runs to the longer of the two, so a recast is a ramp, never a wasted turn.
void test_dot_rider_stacks_and_keeps_the_longer_clock() {
    ContentRegistry r = ContentRegistry::embedded();
    auto after = [&](int per, int turns) {                  // data_rot plants 5 x 3
        Combatant pc = mkCombatant(r, "P", 400, 5, {"quick_jab"});
        pc.dotPerTurn = per;
        pc.dotTurnsLeft = turns;
        Combatant e = mkCombatant(r, "E", 400, 5, {"data_rot"});
        Combat c; c.begin(pc, e, {Combat::Stakes::Safe, 5, Combat::Opener::Enemy});
        c.step();
        return c.player();
    };
    CHECK(after(4, 10).dotPerTurn == 9);
    CHECK(after(4, 10).dotTurnsLeft == 10);   // the running clock was longer
    CHECK(after(2, 2).dotPerTurn == 7);
    CHECK(after(2, 2).dotTurnsLeft == 3);     // the new one was
    CHECK(after(4, 0).dotPerTurn == 5);       // a spent DoT's leftover number does not stack
}

// A DEFENDER that eats a hit bites back at whoever swung, by the worm's stage; an ATTACKER
// copy that eats one does not. Every seed, because which body takes the hit is a draw.
void test_worm_defender_bites_back() {
    ContentRegistry r = ContentRegistry::embedded();
    const int bite = 12 * kWormDefenderBitePctByStage[stageIndex(Stage::Daemon)] / 100;
    int bitten = 0;
    for (uint32_t seed = 1; seed <= 40; ++seed) {
        Combatant pc = mkCombatant(r, "P", 400, 5, {"quick_jab"});
        pc.stage = Stage::Daemon;
        pc.wormReplicaCount = 3;
        for (int i = 0; i < 3; ++i) pc.wormReplicas[i] = WormReplica{true, 300, 300};
        Combatant e = mkCombatant(r, "E", 400, 5, {"packet_storm"});   // 12 power
        Combat c; c.begin(pc, e, {Combat::Stakes::Safe, seed, Combat::Opener::Enemy});
        c.step();
        if (c.player().health < 400) CHECK(c.enemy().health == 400);   // the pet took it
        else { CHECK(c.enemy().health == 400 - bite); ++bitten; }
    }
    CHECK(bite > 0 && bitten > 20);
}

// A BOSS stands on lock resistance and never sheds below it, so a freeze on one is a roll
// from the first cast; a wild or a dummy starts at none.
void test_boss_holds_its_lock_resistance() {
    ContentRegistry r = ContentRegistry::embedded();
    Combatant boss = makeEnemyCombatant(r, subAreaBoss(0, 0).rounds[0]);
    CHECK(boss.lockResist == kBossLockResist && boss.lockResistFloor == kBossLockResist);
    CHECK(makeEnemyCombatant(r, wildMalbeast(1, 0)).lockResistFloor == 0);
    boss.lockResist = kBossLockResist + 3;                 // as if just chain-stunned
    Combatant pc = mkCombatant(r, "P", 400, 5, {"checksum_guard"});
    Combat c; c.begin(pc, boss, {Combat::Stakes::Safe, 5});
    for (int i = 0; i < 20; ++i) c.step();                 // plenty of boss turns to shed
    CHECK(c.enemy().lockResist == kBossLockResist);
}

// Every rider actually fires. Cheap, but it is what stops the rider phase becoming dead
// code that the ordering gates above would still pass over.
void test_pipeline_every_rider_fires() {
    ContentRegistry r = ContentRegistry::embedded();
    auto hitBy = [&](const char* moveId) {
        Combatant pc = mkCombatant(r, "P", 400, 5, {"quick_jab"});
        Combatant e = mkCombatant(r, "E", 400, 5, {moveId});
        Combat c; c.begin(pc, e, {Combat::Stakes::Safe, 5, Combat::Opener::Enemy});
        c.step();
        return c.player();
    };
    CHECK(hitBy("system_hang").lockedTurnsLeft > 0);     // STUN
    CHECK(hitBy("data_rot").dotTurnsLeft > 0);           // DoT
    CHECK(hitBy("data_rot").dotPerTurn > 0);
    CHECK(hitBy("c2_hijack").scrambleTurns > 0);         // SCRAMBLE
}

// Deferred-mod pass. ECC Memory: a max single-hit cap. The primitive clamps any ONE
// incoming hit to the cap (after all mitigation); makePlayerCombatant resolves the
// mod's magnitude% of max Health into that flat cap.
void test_mod_ecc_memory_hitcap() {
    ContentRegistry r = ContentRegistry::embedded();
    // Primitive: a 20-power enemy hit is clamped to the cap; without the cap it lands full.
    auto oneHit = [&](int cap) {
        Combatant pc = mkCombatant(r, "P", 100, 5, {"quick_jab"});
        pc.mods.arm(ModEffect::MaxHitCapPct, cap);
        Combatant e = mkCombatant(r, "E", 100, 12, {"buffer_overflow"});  // 20 dmg, acts first
        Combat c; c.begin(pc, e, {Combat::Stakes::Safe, 5});
        c.step();                                                          // enemy hits player
        return c.player().health;
    };
    CHECK(oneHit(0) == 80);      // uncapped: 100 - 20
    CHECK(oneHit(15) == 85);     // capped at 15: 100 - 15
    CHECK(oneHit(30) == 80);     // cap above the hit is inert (still 100 - 20)
    // Data-driven wiring: equipping ecc_memory resolves cap = 35% of the pet's max Health.
    const CreatureDef* pet = r.creature("paypup");
    MoveLoadout ml = MoveLoadout::starting();
    ModSlots empty;
    Combatant base = makePlayerCombatant(r, *pet, ml, empty);
    CHECK(base.mods.mag(ModEffect::MaxHitCapPct) == 0);                   // no mod → uncapped
    ModSlots l; l.setEquipped(0, "ecc_memory");
    Combatant ecc = makePlayerCombatant(r, *pet, ml, l);
    CHECK(ecc.mods.mag(ModEffect::MaxHitCapPct) == base.maxHealth * 35 / 100);
    CHECK(ecc.mods.mag(ModEffect::MaxHitCapPct) > 0);
}

// Deferred-mod pass. Load Balancer: a big hit is SPLIT (immediate portion now, the rest
// deferred to the victim's next turn-start). Unlike ECC it doesn't reduce total damage.
void test_mod_load_balancer_split() {
    ContentRegistry r = ContentRegistry::embedded();
    // Split + timing: a 20 hit (>= threshold 10) with split 50% lands 10 now, 10 next turn.
    Combatant pc = mkCombatant(r, "P", 100, 5, {"quick_jab"});
    pc.mods.arm(ModEffect::LoadBalance, 10, 50);
    Combatant e = mkCombatant(r, "E", 100, 5, {"buffer_overflow"});        // 20 dmg
    // Equal speed + Opener::Enemy → strict E,P,E,P (enemy leads, no double-actions).
    Combat c; c.begin(pc, e, {Combat::Stakes::Safe, 5, Combat::Opener::Enemy});
    c.step();                                                              // enemy hits player
    CHECK(c.player().health == 90);                                        // only the immediate half
    c.step();                                                              // player's turn-start tick
    CHECK(c.player().health == 80);                                        // deferred half now due
    CHECK(c.enemy().health == 94);                                         // ...and the pet still acted (jab 6)
    // Below the threshold: the hit is NOT split. It lands full immediately, no debt.
    Combatant pc2 = mkCombatant(r, "P", 100, 5, {"quick_jab"});
    pc2.mods.arm(ModEffect::LoadBalance, 25, 50);                          // 20 < 25 → untouched
    Combat c2; c2.begin(pc2, e, {Combat::Stakes::Safe, 5, Combat::Opener::Enemy});
    c2.step();  CHECK(c2.player().health == 80);                           // full 20 now
    c2.step();  CHECK(c2.player().health == 80);                           // no deferred tick
    // The deferred debt can KO ON ITS OWN at turn-start, and the actor then doesn't act.
    Combatant weak = mkCombatant(r, "P", 12, 5, {"quick_jab"});
    weak.mods.arm(ModEffect::LoadBalance, 10, 50);
    Combat d; d.begin(weak, e, {Combat::Stakes::Safe, 5, Combat::Opener::Enemy});
    d.step();                                                              // 20 → 10 now (12→2), 10 deferred
    CHECK(d.player().health == 2 && d.outcome() == Combat::Outcome::Ongoing);
    d.step();                                                              // turn-start debt: 2 - 10 → KO
    CHECK(d.player().health == 0);
    CHECK(d.outcome() == Combat::Outcome::Lose);
    CHECK(d.enemy().health == 100);                                        // pet never got to swing
    CHECK(std::strcmp(d.lastMoveName(), "OVERLOAD") == 0);
    // Data-driven wiring: equipping load_balancer resolves threshold = 30% of max Health,
    // split = 50%; an unmodded pet has no threshold (feature off).
    const CreatureDef* pet = r.creature("paypup");
    MoveLoadout ml = MoveLoadout::starting();
    ModSlots empty;
    Combatant base = makePlayerCombatant(r, *pet, ml, empty);
    CHECK(base.mods.mag(ModEffect::LoadBalance) == 0);
    ModSlots l; l.setEquipped(0, "load_balancer");
    Combatant lb = makePlayerCombatant(r, *pet, ml, l);
    CHECK(lb.mods.mag(ModEffect::LoadBalance) == base.maxHealth * 30 / 100);
    CHECK(lb.mods.mag(ModEffect::LoadBalance) > 0);
    CHECK(lb.mods.mag2(ModEffect::LoadBalance) == 50);
}

// Deferred-mod pass. Watchdog Timer: the THREAT is a STUN move (system_hang, lockTurns)
// that freezes the player's turns; the MOD clamps how many turns a stun may last (a hung
// process reboots after N turns).
void test_mod_watchdog_timer() {
    ContentRegistry r = ContentRegistry::embedded();
    // Burn: a pre-set 2-turn stun costs exactly 2 turns and deals NO damage in either
    // direction. The enemy is untouched until the pet is free.
    Combatant pc = mkCombatant(r, "P", 100, 12, {"quick_jab"});            // acts first
    pc.lockedTurnsLeft = 2;
    Combatant e = mkCombatant(r, "E", 100, 12, {"quick_jab"});            // equal → P,E,P,E,P
    Combat c; c.begin(pc, e, {Combat::Stakes::Safe, 5});
    c.step();  CHECK(c.enemy().health == 100);                            // turn 1 skipped
    CHECK(std::strcmp(c.lastMoveName(), "STUN LOCK") == 0);
    c.step();                                                             // enemy hits pet
    c.step();  CHECK(c.enemy().health == 100);                            // turn 2 still skipped
    CHECK(std::strcmp(c.lastMoveName(), "STUN LOCK") == 0);
    c.step();                                                             // enemy hits pet
    c.step();  CHECK(c.enemy().health == 94);                             // freed → jab lands (6)
    // Clamp at application: the STUN move sets the lock to lockTurns (2), but the pet's
    // Watchdog clamps it to its own magnitude. Read the live lock right after the hit lands.
    auto lockAfterHit = [&](int watchdog) {
        Combatant p = mkCombatant(r, "P", 100, 5, {"quick_jab"});         // slow → stunned
        p.mods.arm(ModEffect::WatchdogClamp, watchdog);
        Combatant s = mkCombatant(r, "E", 100, 12, {"system_hang"});      // lockTurns 2, first
        Combat cb; cb.begin(p, s, {Combat::Stakes::Safe, 5});
        cb.step();                                                        // enemy stuns the pet
        return cb.player().lockedTurnsLeft;
    };
    CHECK(lockAfterHit(0) == 2);                                          // no watchdog: full 2
    CHECK(lockAfterHit(1) == 1);                                          // watchdog clamps to 1
    // Data-driven wiring: equipping watchdog_timer sets the clamp to its magnitude (1).
    const CreatureDef* pet = r.creature("paypup");
    MoveLoadout ml = MoveLoadout::starting();
    ModSlots empty;
    Combatant base = makePlayerCombatant(r, *pet, ml, empty);
    CHECK(base.mods.mag(ModEffect::WatchdogClamp) == 0);
    ModSlots l; l.setEquipped(0, "watchdog_timer");
    Combatant w = makePlayerCombatant(r, *pet, ml, l);
    CHECK(w.mods.mag(ModEffect::WatchdogClamp) == 1);
}

// Stun chaining: a lock that lands leaves RESISTANCE behind (one point per turn frozen,
// shed one per turn the victim gets to act), and the next stun has to roll against it,
// so a chain-stunned fighter is never locked out of its own fight with no way back.
void test_stun_chain_resistance() {
    ContentRegistry r = ContentRegistry::embedded();
    // The odds themselves, off the combatant: full chance with a clean pile, then the
    // Defence curve. Every banked point still pays, and none makes a stun impossible.
    Combatant c = mkCombatant(r, "P", 100, 12, {"quick_jab"});
    CHECK(stunLandPct(c) == 100);
    c.lockResist = 1;  CHECK(stunLandPct(c) == defendedDamage(100, kLockResistRatingPerPoint));
    c.lockResist = 2;  CHECK(stunLandPct(c) == defendedDamage(100, 2 * kLockResistRatingPerPoint));
    int prev = 100;
    for (int k = 1; k <= 60; ++k) {
        c.lockResist = k;
        CHECK(stunLandPct(c) <= prev);
        CHECK(stunLandPct(c) >= 1);
        prev = stunLandPct(c);
    }
    c.lockResist = 1000; CHECK(stunLandPct(c) == 1);
    // Max-Health points stand on the same curve from the first cast, and add to what a
    // chain banks rather than replacing it.
    {
        Combatant h = mkCombatant(r, "P", 100, 12, {"quick_jab"});
        int pts[kLevelStatCount] = {0, 0, 0, 32};
        applyLevelStatPoints(h, pts);
        CHECK(h.stunResistRating == 32 * kLevelHealthStunResistPerPoint);
        CHECK(stunLandPct(h) == defendedDamage(100, h.stunResistRating));
        CHECK(stunLandPct(h) < 100);
        h.lockResist = 1;
        CHECK(stunLandPct(h) ==
              defendedDamage(100, kLockResistRatingPerPoint + h.stunResistRating));
    }
    // Ratchet: a landed 2-turn stun banks 2 points on the VICTIM...
    Combatant p = mkCombatant(r, "P", 100, 5, {"quick_jab"});             // slow → stunned
    Combatant e = mkCombatant(r, "E", 100, 12, {"system_hang"});          // lockTurns 2, first
    Combat cb; cb.begin(p, e, {Combat::Stakes::Safe, 5});
    cb.step();                                                            // enemy stuns the pet
    CHECK(cb.player().lockedTurnsLeft == 2);
    CHECK(cb.player().lockResist == 2);
    // ...which the two BURNED turns leave alone...
    int guard = 0;
    while (cb.player().lockedTurnsLeft > 0 && guard++ < 20) cb.step();
    CHECK(cb.player().lockResist == 2);                                   // burnt turns pay nothing
    // ...and the first turn the pet actually spends fighting pays one back. Against an
    // enemy that cannot re-stun, so no seed can land a second lock over the shed.
    {
        Combatant sp = mkCombatant(r, "P", 100, 12, {"quick_jab"});       // faster → acts first
        sp.lockResist = 2;
        Combatant se = mkCombatant(r, "E", 100, 5, {"quick_jab"});
        Combat sc; sc.begin(sp, se, {Combat::Stakes::Safe, 5});
        sc.step();
        CHECK(sc.player().lockResist == 1);
    }
    // The roll itself: against a pet already carrying resistance the same stun sometimes
    // lands and sometimes doesn't, and the hit that fails to freeze still does its damage.
    int landed = 0, missed = 0;
    for (uint32_t seed = 1; seed <= 40; ++seed) {
        Combatant rp = mkCombatant(r, "P", 100, 5, {"quick_jab"});
        rp.lockResist = 1;
        Combatant re = mkCombatant(r, "E", 100, 12, {"system_hang"});
        Combat rc; rc.begin(rp, re, {Combat::Stakes::Safe, seed});
        rc.step();
        CHECK(rc.player().health < 100);                                  // damage lands either way
        if (rc.player().lockedTurnsLeft > 0) ++landed; else ++missed;
    }
    CHECK(landed > 0);
    CHECK(missed > 0);
}

// Deferred-mod pass. Faraday Cage: the THREAT is a DoT move (data_rot, dot*) that plants
// corruption ticking at each of the victim's turn-starts; the MOD cuts (or negates) it.
void test_mod_faraday_cage() {
    ContentRegistry r = ContentRegistry::embedded();
    // DoT tick: a pre-set 5/turn × 3 DoT bites at the START of each of the pet's next 3 turns,
    // independent of acting. Enemy only DEFENDS, so the pet's Health drops purely from the DoT.
    Combatant pc = mkCombatant(r, "P", 100, 12, {"quick_jab"});           // acts first
    pc.dotPerTurn = 5; pc.dotTurnsLeft = 3;
    Combatant e = mkCombatant(r, "E", 200, 5, {"checksum_guard"});        // never hits back
    Combat c; c.begin(pc, e, {Combat::Stakes::Safe, 5});
    c.step();  CHECK(c.player().health == 95);                            // tick 1 (-5)
    c.step();                                                             // enemy defends
    c.step();  CHECK(c.player().health == 90);                            // tick 2
    c.step();
    c.step();  CHECK(c.player().health == 85);                            // tick 3
    c.step();
    c.step();  CHECK(c.player().health == 85);                            // DoT spent: no tick 4
    // Faraday cut at application: the DoT magnitude is reduced (or zeroed) when it's PLANTED.
    auto dotAfterHit = [&](int cut) {
        Combatant p = mkCombatant(r, "P", 100, 5, {"quick_jab"});
        p.mods.arm(ModEffect::FaradayCut, cut);
        Combatant s = mkCombatant(r, "E", 100, 12, {"data_rot"});         // 5/turn, acts first
        Combat cb; cb.begin(p, s, {Combat::Stakes::Safe, 5});
        cb.step();                                                        // enemy plants the DoT
        return cb.player().dotPerTurn;
    };
    CHECK(dotAfterHit(0) == 5);                                           // no cage: full 5/turn
    CHECK(dotAfterHit(50) == 2);                                          // 50% cut: 5*50/100
    CHECK(dotAfterHit(100) == 0);                                         // immune: nothing planted
    // The DoT can KO on its own at a turn-start (and the pet then doesn't act).
    Combatant weak = mkCombatant(r, "P", 8, 12, {"quick_jab"});
    weak.dotPerTurn = 5; weak.dotTurnsLeft = 3;
    Combatant tank = mkCombatant(r, "E", 200, 5, {"checksum_guard"});
    Combat d; d.begin(weak, tank, {Combat::Stakes::Safe, 5});
    d.step();  CHECK(d.player().health == 3 && d.outcome() == Combat::Outcome::Ongoing);
    d.step();                                                             // enemy defends
    d.step();  CHECK(d.player().health == 0);                             // 3 - 5 → KO
    CHECK(d.outcome() == Combat::Outcome::Lose);
    CHECK(std::strcmp(d.lastMoveName(), "CORRUPTED") == 0);
    // Data-driven wiring: equipping faraday_cage sets the cut to its own magnitude. Read
    // off the row, since where that number sits on the DoT ladder is a balance question.
    const CreatureDef* pet = r.creature("paypup");
    MoveLoadout ml = MoveLoadout::starting();
    ModSlots empty;
    Combatant base = makePlayerCombatant(r, *pet, ml, empty);
    CHECK(base.mods.mag(ModEffect::FaradayCut) == 0);
    ModSlots l; l.setEquipped(0, "faraday_cage");
    Combatant f = makePlayerCombatant(r, *pet, ml, l);
    CHECK(f.mods.mag(ModEffect::FaradayCut) == r.mod("faraday_cage")->magnitude);
}

// content calibration: each mod carries the right rarity, its power tier agrees with
// where it actually DROPS, and the signature Cipher ASIC is the ransomware-affinity mod.
void test_mod_content_rarity_tier() {
    ContentRegistry r = ContentRegistry::embedded();
    struct Exp { const char* id; ItemDef::Rarity rar; };
    const Exp exp[] = {
        {"clock_speed_boost", ItemDef::Rarity::Common},
        {"packet_sniffer", ItemDef::Rarity::Common},
        {"crypto_coprocessor", ItemDef::Rarity::Uncommon},
        {"tpm_chip", ItemDef::Rarity::Uncommon},
        {"solid_state_cache", ItemDef::Rarity::Uncommon},
        {"firewall_patch", ItemDef::Rarity::Rare},
        {"watchdog_timer", ItemDef::Rarity::Epic},  // threat-adjacent (Pirate Bayou)
        {"overclock_chip", ItemDef::Rarity::Uncommon},
        {"heat_sink", ItemDef::Rarity::Rare},
        {"honeytoken", ItemDef::Rarity::Rare},
        {"cipher_asic", ItemDef::Rarity::Rare},
        {"faraday_cage", ItemDef::Rarity::Epic},    // threat-adjacent (Napstorrent)
        {"deadman_switch", ItemDef::Rarity::Epic},
        {"raid_mirror", ItemDef::Rarity::Epic},
        {"ecc_memory", ItemDef::Rarity::Epic},
        {"load_balancer", ItemDef::Rarity::Epic},
        // --- Niche-flavour mods ---
        {"canary_trap", ItemDef::Rarity::Rare},
        {"scratch_disk_buffer", ItemDef::Rarity::Common},
        {"botnet_swarm", ItemDef::Rarity::Uncommon},
        {"airgap_ward", ItemDef::Rarity::Uncommon},
        {"tripwire", ItemDef::Rarity::Rare},
        {"cold_storage", ItemDef::Rarity::Uncommon},
        {"prowlware", ItemDef::Rarity::Rare},
        {"meltdown_core", ItemDef::Rarity::Rare},
        {"zero_day_exploit", ItemDef::Rarity::Rare},
        {"phishing_rod", ItemDef::Rarity::Epic},
        {"extortion_ledger", ItemDef::Rarity::Epic},
        {"backup_uplink", ItemDef::Rarity::Rare},
    };
    for (const Exp& e : exp) {
        const ModDef* m = r.mod(e.id);
        CHECK(m);
        CHECK(m->rarity == e.rar);
    }
    // powerTier is NOT restated above, because it is not independent data: a rank IS a
    // ladder depth, so a mod's rank must equal the tier of the SHALLOWEST area whose pool
    // drops it. (Shallowest, not only: a deeper area may re-stock an earlier counter (the
    // keep does it for Watchdog and Faraday, the Net-Sea for Watchdog), and that restock
    // must not restate the mod as harder than where it first appears.) Checked by walking
    // the pools, so inserting or reordering an area is caught here as a contradiction
    // rather than passing on a table nobody re-derived.
    for (const ModDef* mp : r.allMods()) {
        const ModDef& m = *mp;
        int home = -1;
        for (int a = 0; a < kExplSectors && home < 0; ++a)
            for (int k = 0; k < area(a).modPoolCount; ++k)
                if (std::strcmp(area(a).modPoolIds[k], m.id) == 0) { home = areaTier(a); break; }
        if (home < 0)                                  // DeepWeb-only: no ladder rung of
            for (int k = 0; k < kDeepWebDive.modPoolCount; ++k)   // its own, so it states one
                if (std::strcmp(kDeepWebDive.modPoolIds[k], m.id) == 0) { home = kDeepWebModTier; break; }
        CHECK(home > 0);                               // every mod drops SOMEWHERE
        CHECK(m.powerTier == home);
    }
    const ModDef* ca = r.mod("cipher_asic");
    CHECK(ca && ca->line && std::strcmp(ca->line, "ransomware") == 0);
    CHECK(ca->affinityBonus == 40);
    // Niche-flavour pass: the two hard-gated signatures carry ModDef::requiresLine (a
    // real EQUIP block, distinct from the soft `line`/`affinityBonus` every other mod
    // uses. Cipher ASIC above stays fully line-agnostic).
    // One hard-gated build-around PER LINE, each naming its own line. Walked off
    // kCreatureLines rather than a list of ids, so a line added without a mod of its own
    // fails here rather than shipping with nothing that speaks to what it is.
    for (const CreatureLine& cl : kCreatureLines) {
        int gated = 0;
        for (const ModDef* m : r.allMods())
            if (m->requiresLine && std::strcmp(m->requiresLine, cl.id) == 0) ++gated;
        if (gated != 1) std::printf("  LINE %s has %d hard-gated mods\n", cl.id, gated);
        CHECK(gated == 1);
    }
    // A hard gate only ever names a REAL line, and only ever sits on an effect kind that
    // would be inert off-line: the rule that keeps `requiresLine` from being reached for
    // where a soft `line`/`affinityBonus` would do (content_mods.cpp).
    for (const ModDef* m : r.allMods()) {
        if (!m->requiresLine) continue;
        CHECK(creatureLine(m->requiresLine) != nullptr);
        // Every one of them amplifies its line's own PASSIVE. A flat stat bonus is never
        // worth a slot at this tier however large the number, so none is admitted.
        CHECK(m->effectKind == ModEffect::StealAmplifyPct ||
              m->effectKind == ModEffect::ExecOverridePct ||
              m->effectKind == ModEffect::ReplicaWorthPct ||
              m->effectKind == ModEffect::ExtortionLedger ||
              m->effectKind == ModEffect::PolymorphEffectPct);
        CHECK(m->line == nullptr);                     // never both shapes at once
    }
    // Every line also has a SOFT-affinity mod, and it gates far shallower than the hard
    // one: "your line starts paying early" is the property, not "a line has some mod".
    for (const CreatureLine& cl : kCreatureLines) {
        int soft = 0, shallowest = kModEquipLevelMax, hard = 0;
        for (const ModDef* m : r.allMods()) {
            if (m->line && std::strcmp(m->line, cl.id) == 0) {
                ++soft;
                if (m->equipLevel < shallowest) shallowest = m->equipLevel;
            }
            if (m->requiresLine && std::strcmp(m->requiresLine, cl.id) == 0)
                hard = m->equipLevel;
        }
        if (soft < 1) std::printf("  LINE %s has no soft-affinity mod\n", cl.id);
        CHECK(soft >= 1);
        CHECK(shallowest < hard);
    }
    // ...and it pays at EVERY DEPTH, not at two of them. One row per line per power tier,
    // counting both shapes (the deepest band's is the hard-gated build-around), walked off
    // kCreatureLines and the tier count rather than a list of ids, so a band that hands
    // some line nothing fails here rather than shipping a stretch of the ladder over which
    // a pet's family stops meaning anything.
    for (const CreatureLine& cl : kCreatureLines)
        for (int t = 1; t <= kModPowerTiers; ++t) {
            int rows = 0;
            for (const ModDef* m : r.allMods()) {
                if (m->powerTier != t) continue;
                if ((m->line && std::strcmp(m->line, cl.id) == 0) ||
                    (m->requiresLine && std::strcmp(m->requiresLine, cl.id) == 0))
                    ++rows;
            }
            if (rows < 1) std::printf("  LINE %s has no mod at tier %d\n", cl.id, t);
            CHECK(rows >= 1);
        }
}

// The equip ladder: gates are authored per row (ModDef::equipLevel) rather than derived
// from the tier, which buys the density this checks. Ordering is checked in the same
// place because authoring is exactly what makes it possible to break.
// The SCRAMBLE rider (MoveDef::scrambleTurns, The Silk Lode's apex threat). What it takes
// is the A+C picker: the rows are reordered and drawn in the Cant, so how much of it the
// pet can still use is exactly how much of the Cant it can read. The fight itself is
// untouched, which is the whole shape of the thing: it costs the player their
// interventions, never the pet its turns.
void test_override_scramble_holds_the_picker() {
    ContentRegistry r = ContentRegistry::embedded();
    const CreatureDef* pet = r.allCreatures()[0];
    MoveLoadout ml = MoveLoadout::startingForLine(r, pet->line);
    ModSlots mods;
    auto openWith = [&](Combat& cb, SigilSet sigils) {
        cb.openPicker({{"disk_scrubber", "Disk Scrubber", 20}}, {}, sigils);
    };
    // (1) Unscrambled the picker is plain: every row legible, and the
    //     label that comes back is the row's own displayName.
    {
        Combat cb;
        Combatant p = makePlayerCombatant(r, *pet, ml, mods);
        Combatant e = makeEnemyCombatant(r, simDummy(0));
        cb.begin(p, e, {Combat::Stakes::Safe, 1});
        openWith(cb, 0);
        char buf[32];
        for (int i = 0; i < cb.picker().rowCount(); ++i) {
            CHECK(cb.picker().legible(i));
            CHECK(cb.picker().label(i, buf, sizeof(buf)) != nullptr);
        }
    }
    // (2) Scrambled with NO sigils: every row is held, so the picker is gone. The cursor
    //     has to sit somewhere, but B refuses it and the use is not spent: the lockout
    //     is the mechanic's floor and is asserted rather than avoided.
    {
        Combat cb;
        Combatant p = makePlayerCombatant(r, *pet, ml, mods);
        p.scrambleTurns = 3;
        Combatant e = makeEnemyCombatant(r, simDummy(0));
        cb.begin(p, e, {Combat::Stakes::Safe, 7});
        openWith(cb, 0);
        CHECK(cb.picker().rowCount() > 0);
        for (int i = 0; i < cb.picker().rowCount(); ++i) CHECK(!cb.picker().legible(i));
        const int uses = cb.exploitsLeft();
        cb.commitPick();
        CHECK(cb.exploitsLeft() == uses);     // refused, not spent
    }
    // (3) Scrambled with the WHOLE Cant: nothing is held, because every letter reads
    //     plain. Fluency is the counterplay, and this is that claim as an assertion.
    {
        Combat cb;
        Combatant p = makePlayerCombatant(r, *pet, ml, mods);
        p.scrambleTurns = 3;
        Combatant e = makeEnemyCombatant(r, simDummy(0));
        cb.begin(p, e, {Combat::Stakes::Safe, 7});
        SigilSet all = 0;
        for (int i = 0; i < kCantSigils; ++i) all = learnSigil(all);
        openWith(cb, all);
        for (int i = 0; i < cb.picker().rowCount(); ++i) CHECK(cb.picker().legible(i));
        // ...and a label drawn through a fully-learned cipher is the plain one.
        char buf[32];
        const char* lbl = cb.picker().label(0, buf, sizeof(buf));
        CHECK(lbl && lbl[0] != '\0');
    }
    // (4) Crib Sheet REFUSES the rider outright rather than shortening it, and the rider
    //     itself refreshes rather than stacks.
    {
        const MoveDef* hijack = r.move("c2_hijack");
        CHECK(hijack && hijack->scrambleTurns > 0);
        ModSlots ward;
        ward.setEquipped(0, "crib_sheet");
        Combatant warded = makePlayerCombatant(r, *pet, ml, ward);
        CHECK(warded.mods.mag(ModEffect::ScrambleWard) > 0);
        CHECK(makePlayerCombatant(r, *pet, ml, mods).mods.mag(ModEffect::ScrambleWard) == 0);
    }
}

void test_mod_equip_ladder_is_ordered_and_dense() {
    ContentRegistry r = ContentRegistry::embedded();
    // Every gate is inside the ceiling, and a deeper TIER never gates shallower than a
    // shallower tier's deepest row. Tier still means ladder depth even though it no
    // longer computes the level, so the two must not contradict each other.
    int lo[kModPowerTiers + 1], hi[kModPowerTiers + 1];
    for (int t = 0; t <= kModPowerTiers; ++t) { lo[t] = kModEquipLevelMax + 1; hi[t] = -1; }
    for (const ModDef* m : r.allMods()) {
        CHECK(m->equipLevel >= 0 && m->equipLevel <= kModEquipLevelMax);
        CHECK(m->powerTier >= 1 && m->powerTier <= kModPowerTiers);
        if (m->equipLevel < lo[m->powerTier]) lo[m->powerTier] = m->equipLevel;
        if (m->equipLevel > hi[m->powerTier]) hi[m->powerTier] = m->equipLevel;
    }
    for (int t = 2; t <= kModPowerTiers; ++t) {
        if (hi[t - 1] >= lo[t])
            std::printf("  TIER %d tops at %d but tier %d starts at %d\n",
                        t - 1, hi[t - 1], t, lo[t]);
        CHECK(hi[t - 1] < lo[t]);
    }
    // DENSITY: walking the sorted gates, no step larger than kModLadderMaxGap, which is
    // why the level is authored per row: a raising pet should never cross more
    // than a couple of levels with nothing new to slot. Checked as a max STEP rather than
    // a per-bucket count so it stays true however the roster is grouped.
    constexpr int kModLadderMaxGap = 2;
    std::vector<int> gates;
    for (const ModDef* m : r.allMods()) gates.push_back(m->equipLevel);
    std::sort(gates.begin(), gates.end());
    CHECK(gates.front() == 0);                       // something is always equippable
    for (size_t i = 1; i < gates.size(); ++i) {
        if (gates[i] - gates[i - 1] > kModLadderMaxGap)
            std::printf("  LADDER gap %d -> %d\n", gates[i - 1], gates[i]);
        CHECK(gates[i] - gates[i - 1] <= kModLadderMaxGap);
    }
    // ...and it reaches deep enough that a SIXTH area extends the ladder rather than
    // forcing a re-band of every row already on it (content_mods.cpp).
    CHECK(gates.back() >= 60);
}

// earn path: an area's mod loot table draws ONLY that area's power tier (an
// early area never hands out a late mod), and grantMod rolls the per-instance
// equip-level gate inside the tier's band (the "lucky roll" mechanic).
void test_mod_earn_tables_and_reqlevel() {
    ContentRegistry r = ContentRegistry::embedded();
    Game g{StartMode::Hatched};
    // An area's table never rolls a mod from DEEPER than that area: a rung may re-stock
    // an earlier counter (the keep does, for both), but nothing hands out a mod from
    // further down the ladder than the player has reached. Walked off the ladder, so an
    // insert re-derives the bound instead of failing on a stale index.
    auto sampled = std::set<std::string>{};
    for (int i = 0; i < 120; ++i) {
        for (int a = 0; a < kExplSectors; ++a) {
            const char* id = g.rollAreaModId(a);
            CHECK(id);
            CHECK(r.mod(id)->powerTier <= areaTier(a));
            sampled.insert(id);
        }
        const char* dw = g.rollAreaModId(kDeepWebSector);
        CHECK(dw);
        CHECK(r.mod(dw)->powerTier == kDeepWebModTier);   // the dive's own authored rung
        sampled.insert(dw);
    }
    // Every pooled mod is actually REACHABLE: the tier check above would pass just as
    // happily on a pool whose ids never came up, so assert the sample covers the union of
    // every table. That subsumes the per-id spot-checks (ECC, Load Balancer, Watchdog,
    // Faraday, Ghost Process, the niche-flavour ids) without naming one of them, and it
    // keeps covering a new area's pool the day it lands without a line added here.
    for (int a = 0; a < kExplSectors; ++a)
        for (int k = 0; k < area(a).modPoolCount; ++k)
            CHECK(sampled.count(area(a).modPoolIds[k]) == 1);
    for (int k = 0; k < kDeepWebDive.modPoolCount; ++k)
        CHECK(sampled.count(kDeepWebDive.modPoolIds[k]) == 1);
    // A mod's equip gate is its OWN, authored on the row, and the same for every copy:
    // there is no roll to land inside a band. Sampled off two real mods at opposite ends
    // of the ladder rather than named tiers, and asserted to be deterministic, which is
    // the property that replaced the roll.
    const ModDef* deep = r.mod("ghost_process");
    const ModDef* shallow = r.mod("packet_sniffer");
    CHECK(modEquipLevel(*deep) == deep->equipLevel);
    CHECK(modEquipLevel(*shallow) == 0);            // the shallowest rung
    CHECK(modEquipLevel(*deep) > modEquipLevel(*shallow));
    for (int i = 0; i < 8; ++i) {                   // every grant agrees with the row
        Game gd{StartMode::Hatched};
        gd.grantMod("ghost_process");
        CHECK(gd.operatorRecord().modPool.countOf("ghost_process") == 1);
        CHECK(modEquipLevel(*r.mod("ghost_process")) == modEquipLevel(*deep));
    }
}

// --- Niche-flavour mods -----------------------------------------------------------

// Data-driven wiring: makePlayerCombatant reads each new ModEffect kind and pokes the
// matching Combatant field, same idiom as test_mod_effects_data_driven above.
// A soft-affinity mod pays its line more, and the prose is the only place the operator
// learns WHICH line: the stat line's ON LINE row carries the number but not the name.
void test_mod_affinity_prose_names_the_bonus() {
    ContentRegistry r = ContentRegistry::embedded();
    for (const ModDef* m : r.allMods()) {
        if (!m->line || !m->affinityBonus) continue;
        if (!std::strstr(m->effect, "{magBonus}") && !std::strstr(m->effect, "{bonus}")) {
            std::printf("  %s never states its on-line bonus\n", m->id);
            CHECK(false);
        }
    }
}

void test_mod_niche_flavour_data_driven() {
    ContentRegistry r = ContentRegistry::embedded();
    const CreatureDef* pet = r.creature("paypup");         // Process, ransomware line
    MoveLoadout ml = MoveLoadout::starting();
    ModSlots empty;
    Combatant base = makePlayerCombatant(r, *pet, ml, empty);
    auto build = [&](const char* mod) {
        ModSlots l; l.setEquipped(0, mod);
        return makePlayerCombatant(r, *pet, ml, l);
    };
    CHECK(build("prowlware").mods.armed(ModEffect::FirstStrikeRankMult));
    CHECK(build("canary_trap").mods.mag(ModEffect::FirstHitCutPct) == 50);
    Combatant mc = build("meltdown_core");
    CHECK(mc.mods.mag(ModEffect::LowHealthPowerPct) == 30 &&
          mc.mods.mag2(ModEffect::LowHealthPowerPct) == 40);
    Combatant zd = build("zero_day_exploit");
    CHECK(zd.mods.mag(ModEffect::GambleBattlePowerPct) == 25 &&
          zd.mods.mag2(ModEffect::GambleBattlePowerPct) == 60);
    Combatant tw = build("tripwire");
    CHECK(tw.mods.mag(ModEffect::ConditionalThorns) == 10 &&
          tw.mods.mag2(ModEffect::ConditionalThorns) == 40);
    Combatant cs = build("cold_storage");
    CHECK(cs.maxHealth == base.maxHealth + r.mod("cold_storage")->magnitude);
    CHECK(cs.speed == base.speed - 2);
    CHECK(build("scratch_disk_buffer").defense == base.defense + 9);
    CHECK(build("phishing_rod").mods.mag(ModEffect::StealAmplifyPct) == 75);
    // Extortion Ledger's requiresLine gate is an EQUIP-time check (core/model/mod_fit.h),
    // not a combat-engine one: makePlayerCombatant applies whatever is already
    // installed, so it correctly still wires up here even off-line (see
    // test_mod_hard_line_gate for the actual gate enforcement).
    //
    // It parks its two magnitudes rather than moving powerMultPct at build time: the
    // second one only pays while a seizure is being held, which is a state a fight
    // reaches and loses again, so the damage path reads both live.
    // The STANDING half is DEF rating and lands on the base; only the seizure window is
    // parked live, because it opens and closes mid-fight. Power is deliberately not the
    // standing currency: a flat attack bonus measured worth nothing at this tier.
    const Combatant el = build("extortion_ledger");
    CHECK(el.defense == base.defense + 54);
    CHECK(el.powerMultPct == base.powerMultPct);
    const ModState* els = el.mods.find(ModEffect::ExtortionLedger);
    CHECK(els && els->mag2 == 90);
    // Replication Bus pays a copy's WORTH, so it is visible where a copy is priced rather
    // than on the parent's own stat line.
    const Combatant rb = build("replication_bus");
    CHECK(rb.mods.mag(ModEffect::ReplicaWorthPct) == 350);
    CHECK(wormAttackerDamage(rb, /*movePower=*/20, /*pct=*/50) >
          wormAttackerDamage(base, /*movePower=*/20, /*pct=*/50));
    // Backup Uplink is read post-battle by the Game (like Packet Sniffer), not stored
    // on Combatant at all: assert its content data directly instead.
    const ModDef* bu = r.mod("backup_uplink");
    CHECK(bu && bu->effectKind == ModEffect::PostBattleBits && bu->magnitude == 20);
}

// Botnet Swarm / Air-Gap Ward: bonus scales with the COUNT of equipped Attack/Defend
// moves. Built with an explicit loadout so the composition (2 Attack, 1 Defend) is
// self-evident rather than relying on MoveLoadout::starting()'s defaults.
void test_mod_botnet_swarm_and_airgap_ward() {
    ContentRegistry r = ContentRegistry::embedded();
    const CreatureDef* pet = r.creature("malbear");        // Script, 3 unlocked slots
    CHECK(pet);
    MoveLoadout ml = MoveLoadout::starting();
    ml.equip(0, "packet_storm");    // Attack
    ml.equip(1, "fork_bomb");       // Attack
    ml.equip(2, "checksum_guard");  // Defend
    ModSlots empty;
    Combatant base = makePlayerCombatant(r, *pet, ml, empty);
    CHECK(base.moves.size() == 3);

    ModSlots withSwarm; withSwarm.setEquipped(0, "botnet_swarm");
    Combatant sw = makePlayerCombatant(r, *pet, ml, withSwarm);
    // Multiplicative, as ModEffect::PowerPct is and for the same reason: it scales the
    // pet's own output rather than adding onto a stage-inflated base. Its sibling below
    // stays additive: defense is a RATING the Defence curve reads, not a multiplier.
    const int swarm = r.mod("botnet_swarm")->magnitude;
    CHECK(sw.powerMultPct == base.powerMultPct * (100 + swarm * 2) / 100);  // 2 Attack moves

    ModSlots withWard; withWard.setEquipped(0, "airgap_ward");
    Combatant wd = makePlayerCombatant(r, *pet, ml, withWard);
    CHECK(wd.defense == base.defense + 7 * 1);    // +7 DEF per Defend move (1)
}

// The per-kind combine rules (mod_state.cpp): what happens when two equipped mods
// declare the same ModEffect. Asserted straight on ModStateSet::apply: the loadout can
// only reach a handful of these pairings with the shipped roster, but every rule has to
// hold for the next mod that lands on an existing kind.
void test_mod_state_combine_rules() {
    // Sum: magnitudes accumulate.
    ModStateSet sum;
    sum.apply(ModEffect::Thorns, 4, 0);
    sum.apply(ModEffect::Thorns, 3, 0);
    CHECK(sum.mag(ModEffect::Thorns) == 7);

    // HighestMag: the stronger cut wins outright and brings its OWN mag2 with it, so a
    // weaker copy can neither dilute it nor swap in a mismatched payload.
    ModStateSet high;
    high.apply(ModEffect::LowHealthPowerPct, 30, 40);
    high.apply(ModEffect::LowHealthPowerPct, 20, 90);
    CHECK(high.mag(ModEffect::LowHealthPowerPct) == 30 &&
          high.mag2(ModEffect::LowHealthPowerPct) == 40);
    high.apply(ModEffect::LowHealthPowerPct, 45, 10);
    CHECK(high.mag(ModEffect::LowHealthPowerPct) == 45 &&
          high.mag2(ModEffect::LowHealthPowerPct) == 10);

    // ...and a capped kind never records past its ceiling.
    ModStateSet capped;
    capped.apply(ModEffect::FaradayCut, 150, 0);
    CHECK(capped.mag(ModEffect::FaradayCut) == 100);

    // LowestMag: the tightest guarantee wins, so stacking a second copy can only ever
    // narrow the ceiling. A 0 magnitude reads as "no ceiling yet", not as the tightest.
    ModStateSet low;
    CHECK(low.mag(ModEffect::MaxHitCapPct) == 0);          // absent reads as 0
    low.apply(ModEffect::MaxHitCapPct, 0, 0);              // declares nothing
    CHECK(low.mag(ModEffect::MaxHitCapPct) == 0);
    low.apply(ModEffect::MaxHitCapPct, 35, 0);
    low.apply(ModEffect::MaxHitCapPct, 50, 0);             // looser: loses
    CHECK(low.mag(ModEffect::MaxHitCapPct) == 35);
    low.apply(ModEffect::MaxHitCapPct, 20, 0);             // tighter: wins
    CHECK(low.mag(ModEffect::MaxHitCapPct) == 20);
    // The winner's mag2 rides along (Load Balancer's split share follows its threshold).
    ModStateSet lb;
    lb.apply(ModEffect::LoadBalance, 30, 50);
    lb.apply(ModEffect::LoadBalance, 20, 75);
    CHECK(lb.mag(ModEffect::LoadBalance) == 20 && lb.mag2(ModEffect::LoadBalance) == 75);

    // HighestMag2: Tripwire's threshold is its SECOND magnitude, so the widest window
    // wins and carries its own reflect amount.
    ModStateSet tw;
    tw.apply(ModEffect::ConditionalThorns, 10, 40);
    tw.apply(ModEffect::ConditionalThorns, 99, 25);
    CHECK(tw.mag(ModEffect::ConditionalThorns) == 10 &&
          tw.mag2(ModEffect::ConditionalThorns) == 40);

    // Replace: a gamble has no "better" pair to prefer, so the last one equipped defines it.
    ModStateSet gamble;
    gamble.apply(ModEffect::GambleBattlePowerPct, 25, 60);
    gamble.apply(ModEffect::GambleBattlePowerPct, 10, 90);
    CHECK(gamble.mag(ModEffect::GambleBattlePowerPct) == 10 &&
          gamble.mag2(ModEffect::GambleBattlePowerPct) == 90);

    // Arm + one-shot: a second copy adds no extra use, and spend() burns exactly one.
    ModStateSet arm;
    CHECK(!arm.armed(ModEffect::RaidMirror) && !arm.spend(ModEffect::RaidMirror));
    arm.apply(ModEffect::RaidMirror, 0, 0);
    arm.apply(ModEffect::RaidMirror, 0, 0);
    CHECK(arm.armed(ModEffect::RaidMirror));
    CHECK(arm.spend(ModEffect::RaidMirror));
    CHECK(!arm.armed(ModEffect::RaidMirror) && !arm.spend(ModEffect::RaidMirror));

    // A kind that folds into a base stat (or is read post-battle) keeps no entry at all.
    ModStateSet none;
    none.apply(ModEffect::PowerPct, 10, 0);
    none.apply(ModEffect::PostBattleBits, 10, 0);
    CHECK(none.size() == 0);

    // arm() stages a passive at resolved values, one-shots included, and re-arming the
    // same kind overwrites rather than stacking a second entry.
    ModStateSet direct;
    direct.arm(ModEffect::FirstHitCutPct, 50);
    CHECK(direct.mag(ModEffect::FirstHitCutPct) == 50 &&
          direct.armed(ModEffect::FirstHitCutPct));
    direct.arm(ModEffect::FirstHitCutPct, 20);
    CHECK(direct.mag(ModEffect::FirstHitCutPct) == 20 && direct.size() == 1);
}

// Prowlware's rank: distinct Attack-move power tiers, ascending (weakest = rank 1),
// resolved per slot, including the empty-slot Quick Jab fallback.
void test_mod_prowlware_rank_computation() {
    ContentRegistry r = ContentRegistry::embedded();
    const CreatureDef* pet = r.creature("malbear");        // Script; slotKinds A,A,D,A
    CHECK(pet);
    MoveLoadout ml = MoveLoadout::starting();
    ml.equip(0, "quick_jab");       // power 6  -> weakest tier
    ml.equip(1, "packet_storm");    // power 12 -> strongest tier
    // slot 2 (Defend-typed) left unequipped -> falls back to quick_jab (Attack, power 6).
    ModSlots l; l.setEquipped(0, "prowlware");
    Combatant c = makePlayerCombatant(r, *pet, ml, l);
    CHECK(c.mods.armed(ModEffect::FirstStrikeRankMult));
    CHECK(c.moves.size() == 3);
    CHECK(attackPowerRank(c.moves, 0) == 1);   // quick_jab (6) -> weakest of 2 tiers
    CHECK(attackPowerRank(c.moves, 1) == 2);   // packet_storm (12) -> strongest
    CHECK(attackPowerRank(c.moves, 2) == 1);   // fallback quick_jab -> weakest
    CHECK(attackPowerRank(c.moves, 3) == 0);   // past the kit -> no rank
    CHECK(attackPowerRank(c.moves, -1) == 0);  // a hijacked cast indexes no slot
    // A Defend move never ranks, and a kit with one attack tier ranks 1 throughout (no
    // bonus): the mod only pays off on a genuine power spread.
    Combatant flat = mkCombatant(r, "F", 100, 5, {"quick_jab", "checksum_guard"});
    CHECK(attackPowerRank(flat.moves, 0) == 1);
    CHECK(attackPowerRank(flat.moves, 1) == 0);
}

// Prowlware's runtime effect: the first landed damaging hit multiplies by rank, fires
// only once, and a fully-mirrored (0-damage) hit doesn't consume it.
void test_mod_prowlware_combat_effect() {
    ContentRegistry r = ContentRegistry::embedded();
    // Three distinct Attack tiers, strongest in slot 0 (rank 3). The Exploit override
    // commands that slot both times, so the two hits are the same move and the only
    // difference between them is whether Prowlware is still armed.
    Combatant pc = mkCombatant(r, "P", 100, 12,
                               {"buffer_overflow", "quick_jab", "packet_storm"});
    pc.mods.arm(ModEffect::FirstStrikeRankMult);
    Combatant e = mkCombatant(r, "E", 100, 5, {"quick_jab"});
    Combat c; c.begin(pc, e, {Combat::Stakes::Safe, 5, Combat::Opener::BySpeed,
                      /*carryPlayerHealth=*/-1, /*exploitUses=*/2});
    c.openPicker(); c.commitPick(); c.step();                // forced buffer_overflow
    CHECK(c.enemy().health == 100 - 20 * 3);                       // rank-3 multiplied
    CHECK(!c.player().mods.armed(ModEffect::FirstStrikeRankMult)); // consumed
    const int afterFirst = c.enemy().health;
    while (!c.playerTurnNext()) c.step();                          // let the enemy swing
    c.openPicker(); c.commitPick(); c.step();                // the same move again
    CHECK(c.enemy().health == afterFirst - 20);                    // plain damage, no repeat

    Combatant pc2 = mkCombatant(r, "P", 100, 12, {"quick_jab"});
    pc2.mods.arm(ModEffect::FirstStrikeRankMult);
    Combatant e2 = mkCombatant(r, "E", 100, 5, {"quick_jab"});
    e2.mods.arm(ModEffect::RaidMirror);                           // negates the first hit
    Combat c2; c2.begin(pc2, e2, {Combat::Stakes::Safe, 5});
    c2.step();
    CHECK(c2.enemy().health == 100);                              // fully mirrored
    CHECK(c2.player().mods.armed(ModEffect::FirstStrikeRankMult));  // not consumed
}

// Canary Trap: an extra cut on the FIRST hit taken this fight only.
void test_mod_canary_trap() {
    ContentRegistry r = ContentRegistry::embedded();
    Combatant pc = mkCombatant(r, "P", 100, 5, {"quick_jab"});    // slow, acts second
    pc.mods.arm(ModEffect::FirstHitCutPct, 50);
    Combatant e = mkCombatant(r, "E", 100, 12, {"packet_storm"}); // fast, power 12
    Combat c; c.begin(pc, e, {Combat::Stakes::Safe, 5});
    c.step();                                                     // enemy's first hit
    CHECK(c.player().health == 100 - 6);                          // 12 cut 50% -> 6
    CHECK(!c.player().mods.armed(ModEffect::FirstHitCutPct));   // absorbed
    c.step();                                                     // player's turn
    c.step();                                                     // enemy's second hit: no cut
    CHECK(c.player().health == 100 - 6 - 12);
}

// Meltdown Core: attack power gains the comeback bonus only while at/under the
// health threshold. Checked live every attack, not a one-shot.
void test_mod_meltdown_core() {
    ContentRegistry r = ContentRegistry::embedded();
    Combatant low = mkCombatant(r, "P", 100, 12, {"quick_jab"});
    low.health = 25;                                              // 25% <= the 30% threshold
    low.mods.arm(ModEffect::LowHealthPowerPct, 30, 40);
    Combatant e1 = mkCombatant(r, "E", 100, 5, {"quick_jab"});
    // begin() otherwise starts the player at full Health: carryPlayerHealth is what
    // actually seats the pre-set low.health (25) for the fight.
    Combat c1; c1.begin(low, e1, {Combat::Stakes::Safe, 5, Combat::Opener::BySpeed, 25});
    c1.step();
    CHECK(c1.enemy().health == 100 - 6 * 140 / 100);              // 6 * 1.4 -> 8

    Combatant healthy = mkCombatant(r, "P", 100, 12, {"quick_jab"});
    healthy.health = 50;                                          // above the threshold
    healthy.mods.arm(ModEffect::LowHealthPowerPct, 30, 40);
    Combatant e2 = mkCombatant(r, "E", 100, 5, {"quick_jab"});
    Combat c2; c2.begin(healthy, e2, {Combat::Stakes::Safe, 5, Combat::Opener::BySpeed, 50});
    c2.step();
    CHECK(c2.enemy().health == 100 - 6);                          // no bonus
}

// Race Condition: a one-time gamble rolled in Combat::begin(). Tested at its two
// deterministic boundaries (0% and 100% chance) rather than reverse-engineering a seed.
void test_mod_race_condition() {
    ContentRegistry r = ContentRegistry::embedded();
    Combatant always = mkCombatant(r, "P", 100, 12, {"quick_jab"});
    always.mods.arm(ModEffect::GambleBattlePowerPct, 100, 60);
    Combatant e1 = mkCombatant(r, "E", 100, 5, {"quick_jab"});
    Combat c1; c1.begin(always, e1, {Combat::Stakes::Safe, 5});
    CHECK(c1.player().powerMultPct == 160);

    Combatant never = mkCombatant(r, "P", 100, 12, {"quick_jab"});
    never.mods.arm(ModEffect::GambleBattlePowerPct, 0, 60);
    Combatant e2 = mkCombatant(r, "E", 100, 5, {"quick_jab"});
    Combat c2; c2.begin(never, e2, {Combat::Stakes::Safe, 5});
    CHECK(c2.player().powerMultPct == 100);
}

// Tripwire: reflects only while own Health is at/under the threshold, and stays a
// SEPARATE accumulation from an always-on Thorns mod (Honeytoken) equipped alongside it.
void test_mod_tripwire() {
    ContentRegistry r = ContentRegistry::embedded();
    Combatant low = mkCombatant(r, "P", 100, 5, {"quick_jab"});
    low.health = 30;                                              // 30% <= the 40% threshold
    low.mods.arm(ModEffect::ConditionalThorns, 10, 40);
    Combatant e1 = mkCombatant(r, "E", 100, 12, {"quick_jab"});    // fast, hits first
    // carryPlayerHealth seats the pre-set low.health (30): begin() otherwise resets
    // the player to full.
    Combat c1; c1.begin(low, e1, {Combat::Stakes::Safe, 5, Combat::Opener::BySpeed, 30});
    c1.step();
    CHECK(c1.enemy().health == 100 - 10);                         // reflected

    Combatant healthy = mkCombatant(r, "P", 100, 5, {"quick_jab"});
    healthy.health = 100;                                         // above the threshold
    healthy.mods.arm(ModEffect::ConditionalThorns, 10, 40);
    Combatant e2 = mkCombatant(r, "E", 100, 12, {"quick_jab"});
    Combat c2; c2.begin(healthy, e2, {Combat::Stakes::Safe, 5, Combat::Opener::BySpeed, 100});
    c2.step();
    CHECK(c2.enemy().health == 100);                              // dormant

    Combatant both = mkCombatant(r, "P", 100, 5, {"quick_jab"});
    both.health = 100;                                            // above Tripwire's threshold
    both.mods.arm(ModEffect::Thorns, 4);                           // Honeytoken: always-on
    both.mods.arm(ModEffect::ConditionalThorns, 10, 40);           // Tripwire: dormant here
    Combatant e3 = mkCombatant(r, "E", 100, 12, {"quick_jab"});
    Combat c3; c3.begin(both, e3, {Combat::Stakes::Safe, 5, Combat::Opener::BySpeed, 100});
    c3.step();
    CHECK(c3.enemy().health == 100 - 4);                          // only Honeytoken fires
}

// Bubble-gated half of the steal track: stealSpeedPct/stealCurrentHpPct only fire while
// the caster's Obfuscation shield is up (shieldHp > 0). The interplay the line is built
// around (the volatile bonus costs the defensive pool's uptime). Both combatants sit at
// speed 50 (not the usual 10) so 6% of it (smish_hook's stealSpeedPct) lands on an
// exact float (3.0) instead of a repeating binary fraction. Stage stays at its BootSector
// default so the Perfect-Bite chance is a guaranteed 0% (kPhishingBiteChancePctByStage[0]),
// isolating the BASE bubble-gated amounts from the chance-based bonus (see
// test_phishing_perfect_bite). Feed-frenzy also lives here, since a landed power siphon
// while the bubble's up triggers it.
//
// The track is CHAINED, not channelled: order is P(lure), E(quick_jab), P(strike), and
// every one of those turns resolves something. The lure carries the siphons; the strike
// (smish_strike, content_chain_steps.cpp) is the damage half and steals nothing.
void test_phishing_bubble_steal() {
    ContentRegistry r = ContentRegistry::embedded();
    auto run = [&](int shield, Combat& out) {
        Combatant pc = mkCombatant(r, "P", 100, 50, {"smish_hook"});
        pc.shieldHp = shield;
        Combatant e = mkCombatant(r, "E", 100, 50, {"quick_jab"});
        out.begin(pc, e, {Combat::Stakes::Safe, 1});
        out.step(); out.step(); out.step();
    };
    // No bubble: the unconditional siphons fire (power, and the max-Health take), the
    // bubble-gated pair does not.
    Combat c0; run(0, c0);
    CHECK(c0.player().speed == 50 && c0.enemy().speed == 50);      // no speed siphon
    CHECK(c0.player().powerMultPct == 108 && c0.enemy().powerMultPct == 92);
    // The max-Health take is NOT bubble-gated, and the pool MOVES: 6% of the enemy's 100
    // crosses whole, ceiling and contents, so the pet is topped up at its new ceiling.
    CHECK(c0.enemy().maxHealth == 94 && c0.player().maxHealth == 106);
    // The power siphon then feeds back into BOTH sides' later damage, which is the whole
    // reason the line steals it: quick_jab lands 5 rather than 6 off the enemy's siphoned
    // 92%, and the strike lands 23 rather than 22 off the pet's 108%.
    // player: 100 + 6 (the pool that crossed) - 5 (quick_jab) = 101.
    CHECK(c0.player().health == 101);
    // enemy: 100 - 6 (lure) - 23 (strike) = 71. Two real casts, which is the point of the
    // chain: the wind-up this replaced spent the fight's first turn doing nothing.
    CHECK(c0.enemy().health == 71);

    // Bubble up: stealSpeedPct/stealCurrentHpPct now fire at their base (6%) amounts on
    // top of the power siphon, and the landed power siphon feeds Feed-Frenzy. The
    // player's OWN shieldHp(50) also absorbs quick_jab's 6 damage outright (the
    // pre-existing Obfuscation absorb, ahead of any steal effect) instead of it
    // touching Health, so Health only ever moves via this hit's own heals.
    Combat c1; run(50, c1);
    // The bubble does not merely PERMIT the two gated steals now, it SIZES them
    // (phishPoolSiphonBonusPct): a 50 pool against a 100 body is +50%, so the authored 6%
    // siphons at 9%. 9% of 50 = 4.5, exactly representable, which is why both sides sit at
    // half-points rather than the whole ones the base rate gave.
    // The scale itself, asserted where it is a pure function of a combatant rather than
    // off the end of a fight (by then the pool has been chewed and the body has grown, so
    // the live ratio is no longer the one that sized the siphon).
    {
        Combatant probe = mkCombatant(r, "X", 100, 50, {"smish_hook"});
        // Stage set explicitly: the denominator is the STAGE's body (kMaxHealthByStage),
        // not this pet's levelled maxHealth, so that a pet does not get worse at its own
        // line's mechanic for having raised Health.
        probe.stage = Stage::Daemon;                          // ...a body of 100
        CHECK(phishPoolSiphonBonusPct(probe) == 0);           // no bubble, no bonus
        probe.shieldHp = 50;
        CHECK(phishPoolSiphonBonusPct(probe) == 50);           // half a body -> +50%
        probe.shieldHp = 100;
        CHECK(phishPoolSiphonBonusPct(probe) == 100);          // a whole one -> doubled
        probe.shieldHp = 10000;
        CHECK(phishPoolSiphonBonusPct(probe) == kPhishPoolSiphonMaxPct);   // ...and capped
    }
    // This pet is at the BootSector default (to keep Perfect Bite at a guaranteed 0%), so
    // its body is 40 and a 50 pool reads as +125%: the authored 6% siphons at 13%.
    CHECK(c1.player().speed == 56.5f && c1.enemy().speed == 43.5f);   // 13% of 50 = 6.5
    // enemy: 100 - 6 (lure) - 12 (13% of 94, lifesteal) - 23 (siphon-boosted strike) = 59.
    CHECK(c1.enemy().health == 59);
    // player: the lifesteal lands while the ceiling is still 100 (so it caps there), the
    // crossed pool then lifts both to 106, and the frenzy's +1 caps again. quick_jab is
    // absorbed by the shield and never reaches Health.
    CHECK(c1.player().maxHealth == 106 && c1.player().health == 106);
}

// Perfect Bite: while the bubble's up, a stage-scaled chance (kPhishingBiteChancePctByStage)
// additionally doubles WHICHEVER of stealSpeedPct/stealCurrentHpPct lands the hit (picked at
// random when a move sets both, as every Phishing steal-attack does); the Phishing Rod's
// the Phishing Rod scales that bonus specifically, not the base amount. Daemon (45%) is the
// easiest stage to observe both a biting and a non-biting roll in a short scan. Stage is
// set directly on the Combatant purely to select the chance-table row: Combat itself never
// checks a move's minStage (that gate lives at the picker/equip layer).
void test_phishing_perfect_bite() {
    ContentRegistry r = ContentRegistry::embedded();
    auto run = [&](uint32_t seed, int amplify, Combat& out) {
        Combatant pc = mkCombatant(r, "P", 100, 50, {"smish_hook"});
        pc.stage = Stage::Daemon;
        pc.shieldHp = 50;
        pc.mods.arm(ModEffect::StealAmplifyPct, amplify);
        Combatant e = mkCombatant(r, "E", 100, 50, {"quick_jab"});
        out.begin(pc, e, {Combat::Stakes::Safe, seed, Combat::Opener::BySpeed,
                  /*carryPlayerHealth=*/50});
        out.step(); out.step(); out.step();
    };
    // Baselines (no bite). Both gated steals are sized by the pool as well as gated by it
    // (phishPoolSiphonBonusPct: a 50 pool on a Daemon body of 100 is +50%), so the 6% siphons
    // at 9%: speed 50 -> 54.5/45.5. Health: quick_jab is absorbed by the player's OWN
    // shieldHp(50), not Health (the pre-existing Obfuscation absorb, ahead of any steal
    // effect), so carryPlayerHealth(50) only ever moves via the lure's own take. +8
    // lifesteal (9% of 94), +6 for the max-Health pool crossing whole, +1 frenzy = 65.
    // A bite doubles ONE of the two volatile steals before the pool scales it: speed goes
    // to 57.5, or Health to 71, never both.
    constexpr float kBaseSpeed = 54.5f;
    constexpr int kBaseHealth = 65;

    uint32_t biteSpeedSeed = 0, biteHpSeed = 0, noBiteSeed = 0;
    for (uint32_t s = 1; s <= 80 && !(biteSpeedSeed && biteHpSeed && noBiteSeed); ++s) {
        Combat c; run(s, 0, c);
        const bool bitSpeed = c.player().speed > kBaseSpeed;
        const bool bitHp = c.player().health > kBaseHealth;
        CHECK(!(bitSpeed && bitHp));                 // exactly one stat bites per hit
        if (bitSpeed && !biteSpeedSeed) biteSpeedSeed = s;
        else if (bitHp && !biteHpSeed) biteHpSeed = s;
        else if (!bitSpeed && !bitHp && !noBiteSeed) noBiteSeed = s;
    }
    CHECK(biteSpeedSeed && biteHpSeed && noBiteSeed);   // all three outcomes reachable

    // Rod: re-running a biting seed with the Rod equipped scales the hit up further. It
    // reaches BOTH bubble-gated steals, not only the bitten one: the mod scales the pool
    // SIPHON that gates them rather than the bite bonus alone, which is what gives it a
    // floor to stand on (a bite is a roll on top of a condition, and a mod confined to it
    // paid on a fraction of a fraction). The bite itself stays exclusive: still one stat
    // doubled per hit, which the loop above is what pins.
    Combat plainSpeed; run(biteSpeedSeed, 0, plainSpeed);
    Combat rodSpeed; run(biteSpeedSeed, 75, rodSpeed);
    CHECK(rodSpeed.player().speed > plainSpeed.player().speed);
    CHECK(rodSpeed.player().health >= plainSpeed.player().health);

    Combat plainHp; run(biteHpSeed, 0, plainHp);
    Combat rodHp; run(biteHpSeed, 75, rodHp);
    CHECK(rodHp.player().health > plainHp.player().health);
    CHECK(rodHp.player().speed >= plainHp.player().speed);
}

// Feed-frenzy combo gate: the run is counted by the BUBBLE, not by move adjacency. A
// two-slot kit alternates strictly (no-consecutive-repeat over two moves), so the
// Spoof-Bubble cast lands between every pair of bites, and the run survives it, because
// raising the bubble is the thing the combo is gated ON. maxHealth is far above anything
// the pool reaches so the frenzy LEAN stays off and this measures the gate alone.
void test_phishing_frenzy_survives_the_bubble() {
    ContentRegistry r = ContentRegistry::embedded();
    Combatant pc = mkCombatant(r, "P", 4000, 50, {"smish_hook", "spoof_bubble"});
    pc.shieldHp = 200;                       // up from the first bite onward
    Combatant e = mkCombatant(r, "E", 4000, 50, {"quick_jab"});
    Combat cb;
    cb.begin(pc, e, {Combat::Stakes::Safe, 1});
    for (int i = 0; i < 40; ++i) cb.step();

    // Interleaving the brace does not restart the run: several bites have banked, so the
    // streak is past its first cast and the flat bonus is non-zero. Under an ADJACENCY
    // rule (break on anything but a bite) this kit could never bank anything at all.
    CHECK(cb.player().phishStreak > 1);
    CHECK(cb.player().phishComboBonus > 0);
}

// ...and the run DOES break on a bite taken with the bubble down: EXPOSURE is the fail
// state, not "any other move". Same kit, same seed, no starting pool and no way to raise
// one (attack-only kit), so every cast is an exposed one.
void test_phishing_frenzy_breaks_when_exposed() {
    ContentRegistry r = ContentRegistry::embedded();
    Combatant pc = mkCombatant(r, "P", 4000, 50, {"smish_hook"});
    Combatant e = mkCombatant(r, "E", 4000, 50, {"quick_jab"});
    Combat cb;
    cb.begin(pc, e, {Combat::Stakes::Safe, 1});
    for (int i = 0; i < 40; ++i) cb.step();
    CHECK(cb.player().phishStreak == 0);        // never got off the ground
    CHECK(cb.player().phishComboBonus == 0);    // and banked nothing

    // The break is about EXPOSURE, not about which move: a generic swing taken with the
    // bubble down ends a banked run too, so a mixed kit can't swing off-line moves
    // through the exposed stretch and re-bubble with its run intact.
    auto swing = [&](const char* moveId, int shield, int streakIn, Combat& out) {
        Combatant p2 = mkCombatant(r, "P", 4000, 50, {moveId});
        p2.shieldHp = shield;
        p2.phishStreak = streakIn;
        p2.phishComboBonus = 10;                // already banked; never decays either way
        Combatant e2 = mkCombatant(r, "E", 4000, 1, {"quick_jab"});
        out.begin(p2, e2, {Combat::Stakes::Safe, 1});
        for (int i = 0; i < 6; ++i) out.step();
    };
    Combat exposed; swing("packet_storm", 0, 5, exposed);
    CHECK(exposed.player().phishStreak == 0);        // generic swing, bubble down: broken
    CHECK(exposed.player().phishComboBonus == 10);   // ...but the bank is never given back

    // ...and with the bubble UP a generic swing is frenzy-neutral: it neither advances
    // the run (it steals nothing) nor breaks it, which is what keeps a heavy off-line
    // hitter a real choice in a Phishing kit rather than a strictly wrong one.
    Combat covered; swing("packet_storm", 400, 5, covered);
    CHECK(covered.player().phishStreak == 5);
}

// The frenzy LEAN: a pool stacked past the pet's own max Health re-rolls Defend picks
// into Attack ones, and the ratchet reads the pool's HIGH-WATER mark, so it holds while
// the bubble is chewed down and releases only when the pool is actually overrun.
void test_phishing_frenzy_lean_ratchets_until_the_bubble_pops() {
    ContentRegistry r = ContentRegistry::embedded();
    // The ramp itself, at its most granular point: the combat screen draws its frenzy
    // ribs off this same function, so the tell and the behaviour can't drift apart.
    Combatant probe = mkCombatant(r, "P", 100, 50, {"smish_hook"});
    CHECK(phishFrenzyLeanPct(probe) == 0);            // no pool at all
    probe.phishShieldPeak = 100;
    CHECK(phishFrenzyLeanPct(probe) == 0);            // at max Health, not past it
    probe.phishShieldPeak = 150;
    CHECK(phishFrenzyLeanPct(probe) == 50);           // halfway to the full-lean point
    probe.phishShieldPeak = 200;
    CHECK(phishFrenzyLeanPct(probe) == kPhishFrenzyLeanMaxPct);        // 2x -> saturated
    probe.phishShieldPeak = 10000;
    CHECK(phishFrenzyLeanPct(probe) == kPhishFrenzyLeanMaxPct);        // ...and clamped

    // The attack half is quick_jab, not one of the line's own lures: a lure takes max
    // Health off the target and adds it to the caster, and this pet's maxHealth is the
    // DENOMINATOR the frenzy lean is measured against (phishFrenzyLeanPct). Fighting with
    // one would move the very quantity under test, and the ratchet would look unstable
    // when what actually changed was the pet's size.
    auto run = [&](int maxHp, int shield, int enemyPower, Combat& out) {
        Combatant pc = mkCombatant(r, "P", maxHp, 50, {"quick_jab", "spoof_bubble"});
        pc.shieldHp = shield;
        Combatant e = mkCombatant(r, "E", 4000, 50, {enemyPower ? "rootkit_strike"
                                                                : "quick_jab"});
        e.powerMultPct = enemyPower ? enemyPower : 100;
        out.begin(pc, e, {Combat::Stakes::Safe, 1});
    };
    // maxHealth 20 against a 200 pool: peak is 10x max Health, so the lean saturates.
    // begin() seeds the ratchet off a pool the pet walked in with.
    Combat armed; run(20, 200, 0, armed);
    CHECK(armed.player().phishShieldPeak == 200);
    for (int i = 0; i < 40; ++i) armed.step();
    CHECK(armed.player().phishShieldPeak == 200);   // ratchet holds as the pool drains

    // The SAME kit and seed with max Health above the pool leaves the lean off, so the
    // pet keeps alternating and tops the bubble up instead of only spending it.
    Combat unarmed; run(4000, 200, 0, unarmed);
    for (int i = 0; i < 40; ++i) unarmed.step();
    CHECK(unarmed.player().shieldHp > armed.player().shieldHp);

    // Popping it releases the ratchet: a heavy hitter breaks through the pool, and the
    // peak clears so the pet returns to mixed play.
    Combat popped; run(20, 40, 900, popped);
    CHECK(popped.player().phishShieldPeak == 40);
    int guard = 0;
    while (popped.player().shieldHp > 0 && guard++ < 200) popped.step();
    CHECK(popped.player().shieldHp == 0);           // overrun
    CHECK(popped.player().phishShieldPeak == 0);    // ...and the lean is spent
}

// Obfuscation shield pool (Phishing defensive track): a shieldPool Defend move POOLS
// into shieldHp (a second health bar) that absorbs before real Health, overflows the
// remainder to Health when it pops, and STACKS additively on recast. Distinct from the
// one-shot `guard` brace every other Defend move sets.
void test_phishing_shield_pool() {
    ContentRegistry r = ContentRegistry::embedded();
    const MoveDef* sb = r.move("spoof_bubble");
    CHECK(sb && sb->kind == MoveDef::Kind::Defend && sb->shieldPool > 0 && sb->power == 12);

    // Absorb + overflow: cast the bubble (shieldHp 12), then eat a 20-power hit. The
    // shield soaks 12 and pops, the remaining 8 carries through to Health.
    Combatant p = mkCombatant(r, "P", 100, 10, {"spoof_bubble"});
    Combatant e = mkCombatant(r, "E", 100, 10, {"buffer_overflow"});  // 20 power, no rider
    Combat c; c.begin(p, e, {Combat::Stakes::Safe, 1});
    c.step();                                            // P casts Spoof-Bubble
    CHECK(c.player().shieldHp == 12);
    CHECK(c.player().health == 100);                     // nothing spent yet
    c.step();                                            // E hits for 20
    CHECK(c.player().shieldHp == 0);                     // popped
    CHECK(c.player().health == 92);                      // overflow 8 through to Health

    // A non-shield Defend move still sets the one-shot guard, NOT the pool.
    Combatant p2 = mkCombatant(r, "P", 100, 10, {"checksum_guard"});
    Combatant e2 = mkCombatant(r, "E", 100, 10, {"checksum_guard"});
    Combat c2; c2.begin(p2, e2, {Combat::Stakes::Safe, 1});
    c2.step();
    CHECK(c2.player().shieldHp == 0);
    CHECK(c2.player().guard == 14);                      // ordinary brace, not pooled

    // Additive stacking: with an enemy that only defends (no damage), two player casts
    // pool to 24 rather than refreshing to 12.
    Combatant p3 = mkCombatant(r, "P", 100, 10, {"spoof_bubble"});
    Combatant e3 = mkCombatant(r, "E", 100, 10, {"checksum_guard"});
    Combat c3; c3.begin(p3, e3, {Combat::Stakes::Safe, 1});
    // Stepped until the second cast lands rather than assuming a strict P,E,P order: a
    // brace can hand tempo back (MoveDef::speedRefundPct), so which side acts next is not
    // this test's business. What is, is that two casts POOL to 24 instead of refreshing
    // to 12.
    for (int i = 0; i < 10 && c3.player().shieldHp < 24; ++i) c3.step();
    CHECK(c3.player().shieldHp == 24);
}

// A pool that covers a hit is worn down by it, so it stops only as much as it holds.
void test_a_shield_pool_wears_down() {
    ContentRegistry r = ContentRegistry::embedded();
    Combatant p = mkCombatant(r, "P", 100, 10, {"checksum_guard"});
    p.shieldHp = 50;
    Combatant e = mkCombatant(r, "E", 100, 10, {"buffer_overflow"});  // 20 power, no rider
    Combat c;
    c.begin(p, e, {Combat::Stakes::Safe, 1, Combat::Opener::Enemy});
    c.step();
    CHECK(c.player().shieldHp == 30 && c.player().health == 100);
}

// Speed action economy: relative speed drives how many actions each pet gets. Equal
// speed alternates strictly (matches the pre-scheduler engine); a faster pet acts more
// often, in proportion to the speed ratio.
void test_speed_action_economy() {
    ContentRegistry r = ContentRegistry::embedded();
    // Equal speed -> strict alternation. Both pets only defend, so nobody dies and the
    // scheduler can be observed over many turns.
    {
        Combatant p = mkCombatant(r, "P", 100, 10, {"checksum_guard"});
        Combatant e = mkCombatant(r, "E", 100, 10, {"checksum_guard"});
        Combat c; c.begin(p, e, {Combat::Stakes::Safe, 1});
        bool want = c.playerActsFirst();
        for (int i = 0; i < 8; ++i) {
            CHECK(c.playerTurnNext() == want);
            c.step();
            want = !want;
        }
    }
    // A 3x-faster pet takes comfortably more than twice as many actions over a long run.
    {
        Combatant p = mkCombatant(r, "P", 100, 30, {"checksum_guard"});
        Combatant e = mkCombatant(r, "E", 100, 10, {"checksum_guard"});
        Combat c; c.begin(p, e, {Combat::Stakes::Safe, 1});
        int pl = 0, en = 0;
        for (int i = 0; i < 40; ++i) {
            if (c.playerTurnNext()) ++pl; else ++en;
            c.step();
        }
        CHECK(pl > en * 2);
    }
}

// NEGATIVE DEFENCE. The rating is uncapped, so the counter to a wall is shred that
// subtracts from it, and a rating shredded past zero must cost the fighter more, on the
// mirrored curve, rather than bottoming out at "no defence". Armor rot is the flat shred
// that gets there; pierce only ever routes around a POSITIVE rating.
void test_negative_defense_from_armor_rot() {
    ContentRegistry r = ContentRegistry::embedded();
    // (1) The engine reads the mirrored curve: -100 DEF takes 1.5x.
    {
        Combatant p = mkCombatant(r, "P", 100, 20, {"packet_storm"});   // 12, no pierce
        Combatant e = mkCombatant(r, "E", 100, 1, {"quick_jab"});
        e.defense = -100;
        Combat c; c.begin(p, e, {Combat::Stakes::Safe, 42}); c.step();
        CHECK(c.enemy().health == 100 - 18);
        // Full pierce leaves a shredded rating exactly where it is: there is nothing
        // positive left for it to ignore.
        Combatant pp = mkCombatant(r, "P", 100, 20, {"backdoor_breach"}); // 16, pierce 100
        Combat d; d.begin(pp, e, {Combat::Stakes::Safe, 42}); d.step();
        CHECK(d.enemy().health == 100 - 24);
    }
    // (2) Rot is flat and unfloored: a sprung trap takes the attacker below zero, and the
    //     next thing to hit it lands heavier than the same hit on bare armour.
    {
        const MoveDef* trap = r.move("killswitch");
        CHECK(trap && trap->trapArmorRot > 0);
        Combatant p = mkCombatant(r, "P", 5000, 1, {"packet_storm"});
        p.trojanTraps[p.trojanTrapCount++] = trap;
        Combatant e = mkCombatant(r, "E", 5000, 20, {"packet_storm"});    // swings first
        Combat c; c.begin(p, e, {Combat::Stakes::Safe, 42});
        c.step();                                        // E hits, the trap springs
        CHECK(c.enemy().defense == -trap->trapArmorRot);
        CHECK(defendedDamage(12, c.enemy().defense) > 12);
    }
    // (3) What the trap throws back goes through the attacker's own Defense.
    {
        const auto rebound = [&](int defense) {
            Combatant p = mkCombatant(r, "P", 5000, 1, {"packet_storm"});
            p.trojanTraps[p.trojanTrapCount++] = r.move("killswitch");
            Combatant e = mkCombatant(r, "E", 5000, 20, {"packet_storm"});
            e.defense = defense;
            Combat c; c.begin(p, e, {Combat::Stakes::Safe, 42});
            c.step();
            return 5000 - c.enemy().health;
        };
        CHECK(rebound(0) > 0);
        CHECK(rebound(100) == defendedDamage(rebound(0), 100) && rebound(100) < rebound(0));
    }
}

// Minimum penetration: a real attack always lands >=1 through pure defensive mitigation
// (DEF rating + guard), so no pet is an invincible wall, but RAID Mirror's deliberate full
// negation is still exempt.
void test_min_damage_penetration() {
    ContentRegistry r = ContentRegistry::embedded();
    // Quick Jab (6) into a deep enough wall rounds to 0; the floor lands 1.
    Combatant p = mkCombatant(r, "P", 100, 20, {"quick_jab"});
    Combatant e = mkCombatant(r, "E", 100, 5, {"checksum_guard"});
    e.defense = 10000;                              // 6 * 100 / 10100 rounds to 0
    Combat c; c.begin(p, e, {Combat::Stakes::Safe, 1});
    c.step();                                            // P jabs the wall
    CHECK(c.enemy().health == 99);                       // 1 penetrated, not 0

    // RAID Mirror still negates the whole hit (its own branch, exempt from the floor).
    Combatant p2 = mkCombatant(r, "P", 100, 20, {"quick_jab"});
    Combatant e2 = mkCombatant(r, "E", 100, 5, {"checksum_guard"});
    e2.mods.arm(ModEffect::RaidMirror);
    Combat c2; c2.begin(p2, e2, {Combat::Stakes::Safe, 1});
    c2.step();
    CHECK(c2.enemy().health == 100);                     // fully mirrored, 0 damage
}

// The HARD line gate (ModDef::requiresLine, niche-flavour pass): distinct from every
// other mod's soft `line`/`affinityBonus` bonus. Driven through the real MODS UI,
// mirroring test_mod_equip_level_gate's pattern: Paypup's starting owned spares are
// exactly {packet_sniffer, raid_mirror} (ModSlots::starting()), so granting ONE more
// mod always lands it at picker row 2 (registry order, filtered to owned).
// A mod's equip gate: level a test pet to this and that mod is equippable. Derived from
// the mod's own rank rather than written as a literal, so shifting the ladder moves these
// tests' targets with it instead of stranding them under a stale level.
static int modGateCeiling(const char* id) {
    ContentRegistry r = ContentRegistry::embedded();
    return modEquipLevel(*r.mod(id));
}

void test_mod_hard_line_gate() {
    Game g{StartMode::Hatched};                             // Paypup, ransomware line
    const int deepGate = modGateCeiling("extortion_ledger");  // both spares share a rank
    while (g.petRecord().level < deepGate) g.addCombatXp(g.petRecord().xpToNextLevel());
    g.grantMod("phishing_rod");                  // requiresLine = phishing (mismatch)
    enterLoadoutTab(g, 0);
    g.onButton(press(Button::A)); g.onButton(press(Button::A));  // listRow 0->2 (empty slot)
    g.onButton(press(Button::B));                           // open slot-2 picker
    g.onButton(press(Button::A)); g.onButton(press(Button::A));  // pick row 2 = phishing_rod
    g.onButton(press(Button::B));                           // open its detail
    g.onButton(press(Button::B));                           // EQUIP -> blocked (wrong line)
    CHECK(g.petRecord().mods.equipped(2) == nullptr);
    CHECK(g.operatorRecord().modPool.owns("phishing_rod"));                // spare not consumed

    Game g2{StartMode::Hatched};
    while (g2.petRecord().level < deepGate) g2.addCombatXp(g2.petRecord().xpToNextLevel());
    g2.grantMod("extortion_ledger");             // requiresLine = ransomware (match)
    enterLoadoutTab(g2, 0);
    g2.onButton(press(Button::A)); g2.onButton(press(Button::A));
    g2.onButton(press(Button::B));
    g2.onButton(press(Button::A)); g2.onButton(press(Button::A));
    g2.onButton(press(Button::B));
    g2.onButton(press(Button::B));                          // EQUIP -> allowed (matching line)
    CHECK(g2.petRecord().mods.slotOf("extortion_ledger") == 2);
    CHECK(!g2.operatorRecord().modPool.owns("extortion_ledger"));
}

// the rolled equip-LEVEL gate: a spare above the pet's level can't be
// equipped; leveling past it unlocks the equip. Driven through the real MODS UI.
void test_mod_equip_level_gate() {
    Game g{StartMode::Hatched};                            // pet at level 0
    g.grantMod("overclock_chip");               // a mid-ladder rank: req > 0
    const int ocGate = modGateCeiling("overclock_chip");
    CHECK(ocGate > 0);                                     // a mid-ladder rank does gate
    // Navigate: MODS → slot 3 (empty) picker → select the overclock spare → EQUIP.
    enterLoadoutTab(g, 0);
    g.onButton(press(Button::A)); g.onButton(press(Button::A));  // listRow 0→2 (empty slot)
    g.onButton(press(Button::B));                          // open slot-2 picker
    // Owned spares in registry order: packet_sniffer, overclock_chip, raid_mirror.
    g.onButton(press(Button::A));                          // pick row 1 = overclock
    g.onButton(press(Button::B));                          // open its detail
    g.onButton(press(Button::B));                          // EQUIP → blocked (under-level)
    CHECK(g.petRecord().mods.equipped(2) == nullptr);             // not installed
    CHECK(g.operatorRecord().modPool.owns("overclock_chip"));             // spare not consumed
    // Level the pet above the gate, then the same equip succeeds.
    while (g.petRecord().level < ocGate) g.addCombatXp(g.petRecord().xpToNextLevel());
    enterLoadoutTab(g, 0);
    g.onButton(press(Button::A)); g.onButton(press(Button::A));
    g.onButton(press(Button::B));
    g.onButton(press(Button::A));
    g.onButton(press(Button::B));
    g.onButton(press(Button::B));                          // EQUIP → now allowed
    CHECK(g.petRecord().mods.slotOf("overclock_chip") == 2);
    CHECK(!g.operatorRecord().modPool.owns("overclock_chip"));            // consumed on equip
}

// Each reason a mod is refused, alone and together, and the one exemption: a mod already in
// the slot fits it however low the pet has fallen, so the picker marks it ON as the detail
// page says EQUIPPED HERE.
void test_mod_fit_names_every_reason() {
    ContentRegistry r = ContentRegistry::embedded();
    const ModDef& rod = *r.mod("phishing_rod");
    const int gate = modEquipLevel(rod);
    CHECK(gate > 0);
    ModSlots slots;
    CHECK(!modFit(rod, gate, "phishing", slots, 0).locked());

    ModFit f = modFit(rod, gate - 1, "worm", slots, 0);
    CHECK(f.underLevel && f.wrongLine && f.otherSlot < 0 && f.locked());
    CHECK(modFit(rod, gate, nullptr, slots, 0).wrongLine);

    slots.setEquipped(1, rod.id);
    f = modFit(rod, gate, "phishing", slots, 0);
    CHECK(f.otherSlot == 1 && !f.underLevel && !f.wrongLine && f.locked());
    CHECK(!modFit(rod, gate - 1, "phishing", slots, 1).locked());

    // The picker's order follows: worn here sorts among the mods that fit.
    ModPool pool;
    pool.grant(rod.id, 1);
    pool.grant("extortion_ledger", 1);
    const ModHoldings load{slots, pool};
    CHECK(ownedModList(r, load, gate - 1, "phishing", 1).front() == &rod);
}

// drawModPicker windowing (twin of train_screen's drawMovePicker fix): with more
// than kModPickerMaxRows owned mods, the row list must CAP at the window and
// SCROLL to follow the cursor, never overrun into the description zone at y=150.
// Grants every embedded mod (16, well past the 6-row window) as an owned spare.
void test_mod_picker_windows_large_pool() {
    ContentRegistry r = ContentRegistry::embedded();
    ModSlots slots;
    ModPool pool;
    const ModHoldings load{slots, pool};
    const auto allMods = r.allMods();
    CHECK(allMods.size() > 6);                  // the pool this test needs to overflow
    for (const ModDef* m : allMods) pool.grant(m->id, kModCopyCapBase);  // one spare each

    const auto owned = ownedModList(r, load, /*petLevel=*/99, /*petLine=*/nullptr,
                                    /*slot=*/0);
    const int lastPick = static_cast<int>(owned.size()) - 1;
    CHECK(lastPick >= 6);

    // (a) The focused row-cursor triangle for the LAST mod must still land inside
    // the windowed list band (y in [22,150)): the pre-fix math (`kRowTop +
    // pick*rowH`) would place it at 26 + 15*18 = 296, off the 224-tall panel and
    // nowhere near the visible list.
    ModPickerView pv;
    pv.petLevel = 99;
    pv.pick = lastPick;
    Framebuffer last(kActiveW, kActiveH);
    drawModPicker(last, r, load, pv);
    bool cursorInWindow = false;
    for (int y = 22; y < 150 && !cursorInWindow; ++y)
        for (int x = 6; x < 20; ++x)
            if (last.get(x, y) == palColor(Pal::ACCENT)) { cursorInWindow = true; break; }
    CHECK(cursorInWindow);

    // (b) The window actually FOLLOWS the cursor rather than just clipping: the
    // picker focused on the first mod renders differently from the one focused
    // on the last mod (different rows are on screen).
    Framebuffer first(kActiveW, kActiveH);
    pv.pick = 0;
    drawModPicker(first, r, load, pv);
    CHECK(!fbEqual(first, last));

    // (c) The invariant holds across the whole pool, not just at the last index:
    // for every pick value the row-cursor triangle stays inside the window.
    for (int pick = 0; pick <= lastPick; pick += 3) {
        Framebuffer fb(kActiveW, kActiveH);
        pv.pick = pick;
        drawModPicker(fb, r, load, pv);
        bool inWindow = false;
        for (int y = 22; y < 150 && !inWindow; ++y)
            for (int x = 6; x < 20; ++x)
                if (fb.get(x, y) == palColor(Pal::ACCENT)) { inWindow = true; break; }
        CHECK(inWindow);
    }
}

// Shared Resources (Worm), the SPEED half: a worm's speed is not its own. It is the
// opponent's, continuously. It matches at the opening bell (so the baseline the stat
// panel diffs against is already the matched value), it re-matches the moment the
// opponent's speed MOVES mid-fight, and the equal gauges it produces mean neither side
// ever takes two actions in a row.
void test_worm_shared_resources_speed() {
    ContentRegistry r = ContentRegistry::embedded();

    // Matched at the bell, from far behind: a speed-10 worm against a speed-40 enemy
    // opens the fight at 40, not at 10.
    Combatant slow = mkCombatant(r, "W", 100, 10, {"quick_jab"});
    slow.setLine(r, "worm");
    Combatant fast = mkCombatant(r, "E", 100, 40, {"quick_jab"});
    Combat c; c.begin(slow, fast, {Combat::Stakes::Safe, 1});
    CHECK(c.player().speed == 40.0f);
    CHECK(c.player().baseSpeed == 40.0f);          // baselined AFTER the match
    // ...and lockstep speed means lockstep turns: nobody ever gets a second action
    // before the other has had one.
    for (int i = 0; i < 8; ++i) { c.step(); CHECK(c.streakCount() == 1); }

    // It TRACKS: a Phishing speed siphon drags the enemy's speed up and would normally
    // leave its victim behind. The worm comes with it instead, and the pair stay equal.
    Combatant worm = mkCombatant(r, "W", 100, 50, {"quick_jab"});
    worm.setLine(r, "worm");
    Combatant thief = mkCombatant(r, "E", 100, 50, {"smish_hook"});
    thief.shieldHp = 50;                            // the bubble the siphon is gated on
    Combat c2; c2.begin(worm, thief, {Combat::Stakes::Safe, 1});
    for (int i = 0; i < 4; ++i) c2.step();
    CHECK(c2.enemy().speed > 50.0f);                // the siphon moved it
    CHECK(c2.player().speed == c2.enemy().speed);   // and the worm moved with it

    // No worm in the fight, nothing matched: an ordinary speed gap stays a speed gap.
    Combatant a = mkCombatant(r, "A", 100, 10, {"quick_jab"});
    Combatant b = mkCombatant(r, "B", 100, 40, {"quick_jab"});
    Combat c3; c3.begin(a, b, {Combat::Stakes::Safe, 1});
    CHECK(c3.player().speed == 10.0f && c3.enemy().speed == 40.0f);
}

// Shared Resources (Worm), the ARITHMETIC half: the pure functions the balance is
// actually written in (combat.h). Each kind's magnitude comes from the OTHER kind's count
// AT SPAWN, floored at kWormReplicaMultFloor so the first copy of either sort is worth its
// base rather than nothing; incoming attacks draw a victim by weight, defenders hardest.
void test_worm_replica_arithmetic() {
    Combatant w;
    w.maxHealth = 100;
    w.powerMultPct = 100;
    CHECK(wormReplicaDamage(w) == 0);                     // an empty board adds nothing

    // One attacker, no defenders: the floor pays it its base and no more.
    w.wormReplicas[w.wormReplicaCount++] = {/*defender=*/false, 1, 1, /*attack=*/5};
    CHECK(wormReplicaCount(w, ReplicaRole::Attacker) == 1);
    CHECK(wormReplicaDamage(w) == 5);
    // Cover arriving AFTERWARDS does not reach it. A copy banks what it is worth when it
    // spawns and keeps it: it has its own Health, its own damage and its own chance of
    // being hit, and a later arrival is a different thing, not a buff to this one.
    w.wormReplicas[w.wormReplicaCount++] = {/*defender=*/true, 20, 20, 0};
    w.wormReplicas[w.wormReplicaCount++] = {/*defender=*/true, 20, 20, 0};
    CHECK(wormReplicaCount(w, ReplicaRole::Defender) == 2);
    CHECK(wormReplicaDamage(w) == 5);

    // What the cover DOES buy is worth more teeth from here on, which is the same dial
    // read at the moment it matters, so spawn ORDER is the decision, not spawn count.
    Combatant uncovered;
    uncovered.maxHealth = 100;
    uncovered.powerMultPct = 100;
    const int alone = wormAttackerDamage(uncovered, /*movePower=*/10, /*pct=*/60);
    const int behindCover = wormAttackerDamage(w, /*movePower=*/10, /*pct=*/60);
    CHECK(alone == 6);                                    // 10 * 60% * 100% * floor(1)
    CHECK(behindCover == 12);                             // ...times the two defenders
    // ...and a copy is never worth nothing, however the shares round down.
    CHECK(wormAttackerDamage(uncovered, /*movePower=*/1, /*pct=*/1) >= 1);

    // A defender's Health is the mirror image: a share of the PARENT's max, times the
    // attackers already standing (and the same floor when there are none).
    Combatant q;
    q.maxHealth = 100;
    CHECK(wormDefenderHealth(q, 20) == 20);
    q.wormReplicas[q.wormReplicaCount++] = {false, 1, 1, 5};
    q.wormReplicas[q.wormReplicaCount++] = {false, 1, 1, 5};
    CHECK(wormDefenderHealth(q, 20) == 40);

    // Targeting: index 0 is the parent, 1+ the replicas, weighted by kind.
    const std::vector<int> wt = wormTargetWeights(w);
    CHECK(wt.size() == 4);
    CHECK(wt[0] == kWormTargetWeightParent);
    CHECK(wt[1] == kWormTargetWeightAttacker);
    CHECK(wt[2] == kWormTargetWeightDefender && wt[3] == kWormTargetWeightDefender);
    CHECK(kWormTargetWeightDefender > kWormTargetWeightAttacker);
    CHECK(kWormTargetWeightAttacker > kWormTargetWeightParent);

    // ...resolved by a pure roll, so a duel's two devices name the same victim. Total
    // weight is 1+2+4+4 = 11, laid out parent / attacker / defender / defender.
    CHECK(wormTargetPick(w, 0) == -1);                    // the parent itself
    CHECK(wormTargetPick(w, 1) == 0 && wormTargetPick(w, 2) == 0);
    CHECK(wormTargetPick(w, 3) == 1 && wormTargetPick(w, 6) == 1);
    CHECK(wormTargetPick(w, 7) == 2 && wormTargetPick(w, 10) == 2);
    CHECK(wormTargetPick(w, 11) == -1);                   // wraps

    // A worm with no copies out is always the target: nothing to hide behind.
    Combatant bare;
    CHECK(wormTargetPick(bare, 0) == -1 && wormTargetPick(bare, 999) == -1);
}

// Shared Resources (Worm) in a resolved fight: a Defend move puts a body on the board
// with certainty and stops at the slot cap; attacking copies pile onto the parent's own
// swings; and an attack aimed at the worm is often eaten by a copy instead, which dies
// and frees its slot.
void test_worm_replication_in_combat() {
    ContentRegistry r = ContentRegistry::embedded();
    const MoveDef* squat = r.move("host_squat");
    CHECK(squat && squat->kind == MoveDef::Kind::Defend && squat->replicaSpawnPct == 100);

    // A Defend cast is certain, and its body is sized off the parent (20% of 100, times
    // the floor with no attackers out). The enemy only braces, so nothing kills a copy.
    Combatant p = mkCombatant(r, "W", 100, 10, {"host_squat"});
    p.setLine(r, "worm");
    Combatant e = mkCombatant(r, "E", 100, 10, {"checksum_guard"});
    Combat c; c.begin(p, e, {Combat::Stakes::Safe, 1});
    c.step();                                        // equal speed, the tie goes to P
    CHECK(c.player().wormReplicaCount == 1);
    CHECK(c.player().wormReplicas[0].defender);
    CHECK(c.player().wormReplicas[0].maxHealth == 20);
    // ...and the slots are a hard ceiling: four more of the worm's own turns add three.
    for (int i = 0; i < 8; ++i) c.step();
    CHECK(c.player().wormReplicaCount == kWormReplicaSlots);

    // Attacking copies pile onto the parent's swing, each adding exactly what it banked
    // when it spawned. Built directly on the Combatant so the arithmetic is read off one
    // swing rather than through a run of spawn rolls, which is also what makes the
    // banking visible here: these copies are handed their `attack` outright, so cover
    // standing beside them at swing time is cover that arrived too late to matter.
    auto swing = [&](int attackers, int defenders) {
        Combatant w = mkCombatant(r, "W", 100, 10, {"quick_jab"});   // 6 power
        w.setLine(r, "worm");
        for (int i = 0; i < attackers; ++i)
            w.wormReplicas[w.wormReplicaCount++] = {false, 1, 1, /*attack=*/4};
        for (int i = 0; i < defenders; ++i)
            w.wormReplicas[w.wormReplicaCount++] = {true, 20, 20, 0};
        Combatant t = mkCombatant(r, "T", 100, 10, {"checksum_guard"});
        Combat f; f.begin(w, t, {Combat::Stakes::Safe, 1});
        f.step();                                    // the worm swings first
        return 100 - f.enemy().health;
    };
    CHECK(swing(0, 0) == 6);                         // the parent alone is feeble
    CHECK(swing(1, 0) == 10);                        // + one attacker's banked 4
    CHECK(swing(1, 2) == 10);                        // cover that arrived later adds none
    // What cover DOES buy is the next copy: banked behind two defenders, one attacker is
    // worth double, and it keeps that for the rest of the fight however the board moves.
    Combatant covered = mkCombatant(r, "W", 100, 10, {"quick_jab"});
    covered.powerMultPct = 100;
    for (int i = 0; i < 2; ++i)
        covered.wormReplicas[covered.wormReplicaCount++] = {true, 20, 20, 0};
    CHECK(wormAttackerDamage(covered, /*movePower=*/10, /*pct=*/20) == 4);   // 2 * floor2

    // An attack into a worm picks its victim by weight. Both outcomes are reachable, and
    // when a copy catches it the parent takes NOTHING: a copy is not armour, it is
    // somebody else standing there. A 1-Health attacker dies to it and frees its slot,
    // leaving the trace the combat screen plays the dissolve from.
    bool sawParentHit = false, sawCopyKilled = false;
    for (uint32_t seed = 1; seed <= 40; ++seed) {
        Combatant w = mkCombatant(r, "W", 100, 10, {"checksum_guard"});
        w.setLine(r, "worm");
        w.wormReplicas[w.wormReplicaCount++] = {false, 1, 1, 4};
        Combatant hitter = mkCombatant(r, "H", 100, 10, {"buffer_overflow"});  // 20 power
        Combat f; f.begin(w, hitter, {Combat::Stakes::Safe, seed,
                          Combat::Opener::Enemy});
        f.step();                                    // the enemy's opening swing
        if (f.player().wormReplicaCount == 0) {      // the copy ate it and popped
            CHECK(f.player().health == 100);         // ...and the worm is untouched
            CHECK(f.lastWormKill().happened && !f.lastWormKill().defender);
            CHECK(f.lastWormKill().onPlayer);
            sawCopyKilled = true;
        } else {                                     // the roll found the parent
            CHECK(f.player().health < 100);
            CHECK(!f.lastWormKill().happened);
            sawParentHit = true;
        }
    }
    CHECK(sawCopyKilled && sawParentHit);
}

// The panel's absorbs-and-afflictions readout is a token list the draw WRAPS: packed
// into one string in its 24-character box, a fighter carrying a shield, a brace, a
// drive, a ransom bill, traps, a rot and a stun at once would lose most of them. This
// asserts every live state is reported.
void test_combat_panel_reports_every_live_state() {
    ContentRegistry r = ContentRegistry::embedded();
    Combatant c = makeEnemyCombatant(r, simDummy(0));
    c.shieldHp = 40;
    c.itemShield = true;
    c.guard = 12;
    c.ransomPool = 30;
    c.ransomTurnsLeft = 2;
    c.trojanTrapCount = 2;
    c.wormReplicaCount = 3;
    c.dotPerTurn = 5;
    c.dotTurnsLeft = 3;
    c.lockedTurnsLeft = 1;
    c.stackPowerBonus = 8;
    c.stackDefenseBonus = 6;
    c.defense = 20;
    c.speed = 14;
    c.baseSpeed = 17;                       // a siphon took three ticks
    c.powerMultPct = 88;
    c.basePowerMultPct = 100;
    c.crewExploit.kind = CrewExploitKind::NegateNextHits;
    c.crewExploit.charges = 2;

    // The panel reports a fighter across TWO surfaces, and "the operator cannot see it
    // mid-fight" is the defect either of them can carry, so both are checked here rather
    // than only the one that happens to be a list.
    //
    // The four VITALS are the VS page's column of digits, effective: after the siphon
    // and after the stack.
    const CombatVitals v = combatVitals(c);
    CHECK(v.power == 88 + 8);                // powerMultPct + stackPowerBonus, the SUM
    CHECK(v.defense == 20 + 6);              // defense + the Cipher stack
    CHECK(v.speed == 14);
    CHECK(v.maxHealth == c.maxHealth);

    // ...and everything else reaches the operator as a ROW of the VS grid: a tag with
    // each fighter's value under its own column. This is the assertion that matters:
    // "the operator cannot see it mid-fight" is the defect, and the grid is the only
    // surface that can carry it.
    const Combatant clean = makeEnemyCombatant(r, simDummy(0));
    const CombatVsGrid g = combatVsGrid(c, clean);
    for (const char* tag : {"HP", "PWR", "DEF", "SPD", "STUN", "DOT", "SHLD", "GRD",
                            "RNSM"})
        CHECK(g.has(tag));
    CHECK(g.n <= CombatVsGrid::kCap);        // the set fits its own store, unclipped

    // ...and the rest reaches the operator on the FIGHTER, as its status strip, which is
    // why they are not grid rows. Both surfaces are swept because "the operator cannot
    // see it mid-fight" is the defect either of them can carry, and moving a fact from
    // one to the other must not be a way to lose it.
    const CombatStatusStrip st = combatStatusStrip(c, StripBrace::Shown);
    auto onStrip = [&](CombatVsKind k) {
        for (int i = 0; i < st.n; ++i) if (st.k[i] == k) return true;
        return false;
    };
    CHECK(onStrip(CombatVsKind::Backup));
    CHECK(onStrip(CombatVsKind::Trap));
    // A countable one repeats its glyph rather than printing a digit, so the count IS the
    // representation and a strip that showed one trap for a pile of two would be wrong.
    int traps = 0;
    for (int i = 0; i < st.n; ++i) if (st.k[i] == CombatVsKind::Trap) ++traps;
    CHECK(traps == c.trojanTrapCount);
    // Worm copies are on NEITHER surface on purpose: they are drawn as bodies on the
    // shelf (drawReplicaRow, ui/worm_replicas.h), which is the same fact said better, so
    // a glyph for them would be the third copy of one thing.
    CHECK(!g.has("COPY"));
    CHECK(!onStrip(CombatVsKind::Copy));
    CHECK(c.wormReplicaCount > 0);           // ...and the fixture really does have some
    CHECK(st.n <= CombatStatusStrip::kCap);
    // The deltas ride ON the vital they moved rather than as rows of their own: that
    // consolidation is what stopped a loaded fight from overrunning the box.
    for (int i = 0; i < g.n; ++i) {
        if (std::strcmp(g.r[i].tag, "PWR") == 0)
            CHECK(std::strcmp(g.r[i].local, "96-4") == 0);   // 88+8 effective, -12+8 moved
        if (std::strcmp(g.r[i].tag, "SPD") == 0)
            CHECK(std::strcmp(g.r[i].local, "14-3") == 0);   // a siphon took three ticks
    }
    // A fighter with none of it leaves the cell EMPTY rather than zero, which is what
    // lets the draw show a dash: "not in play" and "reported as nothing" must differ.
    for (int i = 0; i < g.n; ++i)
        if (std::strcmp(g.r[i].tag, "STUN") == 0) CHECK(g.r[i].rival[0] == '\0');

    // Two clean fighters produce the four vitals and nothing else: an ordinary wild
    // encounter does not open with a list of conditions that are not there.
    Combatant plain = makeEnemyCombatant(r, simDummy(0));
    plain.basePowerMultPct = plain.powerMultPct;
    plain.baseSpeed = plain.speed;
    const CombatVsGrid pg = combatVsGrid(plain, clean);
    CHECK(pg.n == 4);
    CHECK(pg.has("HP") && pg.has("PWR") && pg.has("DEF") && pg.has("SPD"));
    // ...and its vitals still report, which is the half that must never go quiet.
    const CombatVitals pv = combatVitals(plain);
    CHECK(pv.power == plain.powerMultPct);
    CHECK(pv.maxHealth > 0);
}

// B CYCLES the panel rather than toggling it (closed, VS, KIT, closed), and paging
// it never pauses the fight, which is what makes reading it a real decision.
void test_combat_panel_pages_cycle() {
    Game g{StartMode::Hatched, "paypup"};
    g.startDummyFight(Combat::Stakes::Safe);
    CHECK(g.nav() == Game::Nav::Combat);
    CHECK(g.fightScreen().statsPage() == 0);
    for (int expect = 1; expect <= kCombatStatPages; ++expect) {
        g.onButton(press(Button::B));
        CHECK(g.fightScreen().statsPage() == expect);
    }
    g.onButton(press(Button::B));
    CHECK(g.fightScreen().statsPage() == 0);          // wraps closed rather than sticking open
    // The next fight opens closed, whatever the last one was left on.
    g.onButton(press(Button::B));
    CHECK(g.fightScreen().statsPage() == 1);
    while (g.combat().outcome() == Combat::Outcome::Ongoing) g.onButton(press(Button::A));
    g.onButton(press(Button::B));
    g.startDummyFight(Combat::Stakes::Safe);
    CHECK(g.fightScreen().statsPage() == 0);
}

// POLYMORPH: the distinct rule, and what one absorption pays. Asserted against a
// hand-built Combatant rather than a resolved fight: the passive's whole question is
// "have I cast this before", which is a property of the fighter and not of a battle.
void test_polymorph_pays_once_per_distinct_move() {
    const MoveDef atk{"t_atk", "T Atk", MoveDef::Kind::Attack, 10, 1, "", Stage::BootSector};
    const MoveDef def{"t_def", "T Def", MoveDef::Kind::Defend, 10, 1, "", Stage::BootSector};
    Combatant c;
    c.polymorphic = true;
    c.powerMultPct = 100;
    c.speed = 10;
    c.maxHealth = 40;
    c.health = 40;

    CHECK(!polymorphHasAbsorbed(c, &atk));
    CHECK(polymorphAbsorb(c, &atk));                    // new: pays
    CHECK(polymorphHasAbsorbed(c, &atk));
    CHECK(c.powerMultPct == 100 + kLevelPowerPctPerPoint);
    CHECK(c.speed == 10 + kLevelSpeedPerPoint);

    CHECK(!polymorphAbsorb(c, &atk));                   // a repeat pays NOTHING
    CHECK(c.powerMultPct == 100 + kLevelPowerPctPerPoint);
    CHECK(c.absorbedCount == 1);

    // A Defend pays the other pair, and raises the pool it is standing in as well as the
    // ceiling: a fighter must never be left owing Health it was just granted.
    CHECK(polymorphAbsorb(c, &def));
    CHECK(c.maxHealth == 40 + 40 * kLevelHealthPctPerPoint / 100);   // % of its body
    CHECK(c.health == c.maxHealth);
    CHECK(c.defenseMultPct == 100 + kLevelDefenseBracePctPerPoint);

    // A fighter that is not running the passive never absorbs, which is every pet off the
    // line: the gate is the equipped wildcard row, not a line id.
    Combatant plain;
    CHECK(!polymorphAbsorb(plain, &atk));
    CHECK(plain.absorbedCount == 0);
}

// The brace ceiling holds against absorb, not only against levelling: an absorbing pet is
// the case kLevelDefenseBraceCapPct exists for, and the payment it refuses still lands.
void test_polymorph_brace_answers_to_the_cap() {
    Combatant c;
    c.maxHealth = 40;
    c.health = 40;

    // Enough Defend-side points to clear the ceiling outright. Called directly rather than
    // through an absorb: what is under test is the payment, and the absorbed-set bound
    // (kPolymorphAbsorbCap) is not the thing that keeps the brace in range. A Mutation
    // Engine multiplier pays many points for one cast.
    const int points = (kLevelDefenseBraceCapPct / kLevelDefenseBracePctPerPoint) + 10;
    polymorphPay(c, MoveKind::Defend, points);

    CHECK(c.defenseMultPct == 100 + kLevelDefenseBraceCapPct);   // held at the ceiling
    CHECK(c.defense == points * kLevelDefensePerPoint);          // the rating is uncapped

    // What the ceiling refused was paid in Health, at the brace's own rate, so the
    // absorption is still worth something past the cap instead of silently evaporating.
    const int paid = c.maxHealth - 40;
    CHECK(paid > 40 * kLevelHealthPctPerPoint * points / 100);
    CHECK(c.health == c.maxHealth);                              // room under the ceiling

    // A second payment onto a full wall adds no brace and still pays.
    const int before = c.maxHealth;
    polymorphPay(c, MoveKind::Defend, 4);
    CHECK(c.defenseMultPct == 100 + kLevelDefenseBraceCapPct);
    CHECK(c.maxHealth > before);
}

// The wildcard roll: every band is reachable, the weighting favours generic, and a band
// with no rows hands its share back instead of being drawn into and found empty.
void test_wild_pick_weights_its_bands() {
    const MoveDef g1{"g1", "G1", MoveDef::Kind::Attack, 8, 1, "", Stage::BootSector};
    const MoveDef g2{"g2", "G2", MoveDef::Kind::Attack, 9, 1, "", Stage::BootSector};
    MoveDef a1{"a1", "A1", MoveDef::Kind::Attack, 8, 1, "", Stage::BootSector};
    a1.line = "lineA";
    MoveDef b1{"b1", "B1", MoveDef::Kind::Attack, 8, 1, "", Stage::BootSector};
    b1.line = "lineB";

    WildPool pool;
    pool.rows = {&g1, &g2, &a1, &b1};
    pool.genericEnd = 2;
    pool.lineAEnd = 3;
    pool.passivesA = linePassives(LinePassive::Replication);
    pool.passivesB = linePassives(LinePassive::ExecOverride);

    int generic = 0, lineA = 0, lineB = 0;
    for (uint32_t r = 0; r < 4000; ++r) {
        const MoveDef* m = wildPick(pool, r);
        CHECK(m != nullptr);
        if (m == &a1) ++lineA;
        else if (m == &b1) ++lineB;
        else ++generic;
    }
    CHECK(generic > 0 && lineA > 0 && lineB > 0);        // every band is reachable
    CHECK(generic > lineA && generic > lineB);           // ...and generic is the common one
    CHECK(lineA + lineB > generic / 2);                  // a line run is not a rarity

    // A borrowed row carries its own line's flags, and a generic one carries none, which
    // is what stops the shared roster from handing out passives nobody's line owns.
    CHECK(wildBorrowedPassives(pool, &a1) == pool.passivesA);
    CHECK(wildBorrowedPassives(pool, &b1) == pool.passivesB);
    CHECK(wildBorrowedPassives(pool, &g1) == 0);

    // An empty B band: its weight falls back to generic rather than rolling into nothing.
    WildPool noB = pool;
    noB.rows = {&g1, &g2, &a1};
    noB.lineAEnd = 3;
    for (uint32_t r = 0; r < 500; ++r) CHECK(wildPick(noB, r) != nullptr);
    CHECK(wildPick(WildPool{}, 7) == nullptr);           // no pool: the row casts itself
}

// The substitution, end to end: a wildcard row never casts ITSELF while its pool has
// anything in it, the fighter absorbs what it rolls, and the stats it swings with move as
// it does. Built by hand rather than off content rows: Combat::begin takes Combatants, so
// the mechanic is assertable before the metamorphic track exists to author it onto.
void test_wildcard_slot_casts_the_pool_not_itself() {
    static const MoveDef p1{"p1", "Pool One", MoveDef::Kind::Attack, 6, 1, "", Stage::BootSector};
    static const MoveDef p2{"p2", "Pool Two", MoveDef::Kind::Attack, 7, 1, "", Stage::BootSector};
    static const MoveDef p3{"p3", "Pool Three", MoveDef::Kind::Attack, 5, 1, "", Stage::BootSector};
    static MoveDef wild{"wild", "Wildcard", MoveDef::Kind::Attack, 4, 1, "", Stage::BootSector};
    wild.drawLineA = "lineA";                       // marks the row a wildcard

    Combatant pet;
    pet.name = "Pet";
    pet.maxHealth = pet.health = 400;               // long enough to roll many times
    pet.speed = 10;
    pet.powerMultPct = 100;
    pet.moves = {&wild};
    pet.polymorphic = true;
    pet.wildPools.assign(1, WildPool{});
    pet.wildPools[0].rows = {&p1, &p2, &p3};
    pet.wildPools[0].genericEnd = 3;                // all generic: no borrowed passives here
    pet.wildPools[0].lineAEnd = 3;

    Combatant foe;
    foe.name = "Foe";
    foe.maxHealth = foe.health = 400;
    foe.speed = 10;
    foe.moves = {&p1};

    Combat c;
    c.begin(pet, foe, {Combat::Stakes::Safe, /*seed=*/12345u});
    bool sawWildItself = false;
    for (int i = 0; i < 60 && c.outcome() == Combat::Outcome::Ongoing; ++i) {
        c.step();
        if (c.lastByPlayer() && c.lastMoveName() &&
            std::strcmp(c.lastMoveName(), wild.displayName) == 0)
            sawWildItself = true;
    }
    CHECK(!sawWildItself);                          // the row is a roll, never a cast
    // It reached more than one row of its pool, and paid for each new one exactly once.
    CHECK(c.player().absorbedCount >= 2);
    CHECK(c.player().absorbedCount <= 3);           // ...and never more than the pool holds
    CHECK(c.player().powerMultPct ==
          100 + c.player().absorbedCount * kLevelPowerPctPerPoint);
    CHECK(c.player().speed == 10.0f + c.player().absorbedCount * kLevelSpeedPerPoint);

    // Determinism survives it: the same seed replays the same fight, which is what a
    // linked duel rebuilds independently on two devices.
    Combat again;
    again.begin(pet, foe, {Combat::Stakes::Safe, /*seed=*/12345u});
    for (int i = 0; i < 60 && again.outcome() == Combat::Outcome::Ongoing; ++i) again.step();
    CHECK(again.player().absorbedCount == c.player().absorbedCount);
    CHECK(again.player().health == c.player().health);
    CHECK(again.enemy().health == c.enemy().health);
}

// Mutation Engine's axis is NOT Polymorph's. Two plain swings are two absorbed moves and
// zero effect kinds; one loaded row is one absorbed move and several kinds, which is the
// whole reason the mod is worth a slot beside the passive rather than doubling it.
void test_mutation_engine_counts_effects_not_moves() {
    MoveDef plainA{"ma", "Plain A", MoveDef::Kind::Attack, 10, 1, "", Stage::BootSector};
    MoveDef plainB{"mb", "Plain B", MoveDef::Kind::Attack, 11, 1, "", Stage::BootSector};
    CHECK(moveEffectMask(plainA) == 0);                 // damage is not an "effect"
    CHECK(moveEffectMask(plainB) == 0);

    MoveDef loaded{"ml", "Loaded", MoveDef::Kind::Attack, 9, 1, "", Stage::BootSector};
    loaded.armorPiercePct = 30;
    loaded.lockTurns = 1;
    loaded.dotDamage = 4;
    loaded.dotTurns = 2;
    const uint32_t mask = moveEffectMask(loaded);
    CHECK(mask != 0);
    CHECK((mask & moveEffectMask(plainA)) == 0);

    Combatant c;
    c.polymorphic = true;
    c.effectsSeen |= moveEffectMask(plainA);
    c.effectsSeen |= moveEffectMask(plainB);
    CHECK(effectKindCount(c.effectsSeen) == 0);                // two moves, no effects
    c.effectsSeen |= mask;
    CHECK(effectKindCount(c.effectsSeen) == 3);                // pierce + stun + DoT
    c.effectsSeen |= mask;                              // the same row again adds nothing
    CHECK(effectKindCount(c.effectsSeen) == 3);

    // A steal that moves Speed and one that moves max-Health are two kinds, not one:
    // the track spends a bit per stat, which is the reading the mod is named for.
    MoveDef s1{"s1", "Steal Spd", MoveDef::Kind::Attack, 5, 1, "", Stage::BootSector};
    s1.stealSpeedPct = 10;
    MoveDef s2{"s2", "Steal Max", MoveDef::Kind::Attack, 5, 1, "", Stage::BootSector};
    s2.stealMaxHpPct = 10;
    CHECK(moveEffectMask(s1) != moveEffectMask(s2));
    c.effectsSeen |= moveEffectMask(s1) | moveEffectMask(s2);
    CHECK(effectKindCount(c.effectsSeen) == 5);
}

// A new effect kind pays its points the once, on the cast that first reaches for it.
void test_mutation_engine_pays_for_a_new_effect_once() {
    MoveDef dot{"md", "Dot", MoveDef::Kind::Attack, 1, 1, "", Stage::BootSector};
    dot.dotDamage = 1;
    dot.dotTurns = 1;
    const auto powerAfter = [&dot](int mag, int casts) {
        Combatant pet;
        pet.maxHealth = pet.health = 400;
        pet.speed = 10;
        pet.powerMultPct = 100;
        pet.moves = {&dot};
        pet.polymorphic = true;
        if (mag) pet.mods.arm(ModEffect::PolymorphEffectPct, mag);
        Combatant foe = pet;
        foe.polymorphic = false;
        Combat c;
        c.begin(pet, foe, {Combat::Stakes::Safe, 1});
        for (int cast = 0; cast < casts; c.step()) cast += c.playerTurnNext();
        return c.player().powerMultPct;
    };
    CHECK(powerAfter(2, 1) - powerAfter(0, 1) == 2 * kLevelPowerPctPerPoint);
    CHECK(powerAfter(2, 4) == powerAfter(2, 1));
}

// The content actually wires up: a real metamorphic pet, built through the real factory,
// fields a wildcard row whose pool is banded exactly as authored. The unit tests above
// hand-build a pool; this one proves the authored rows produce one.
void test_metamorphic_content_builds_a_real_pool() {
    ContentRegistry r = ContentRegistry::embedded();

    // The line owns its own track at hatch, stage-gated like every other line's.
    MoveLoadout ml = MoveLoadout::startingForLine(r, "metamorphic");
    CHECK(ml.owns("instruction_swap"));
    CHECK(ml.owns("signature_drift"));

    const CreatureDef* pet = r.creature("morphopus");        // Script: three slots unlocked
    CHECK(pet != nullptr);
    CHECK(pet->line && std::strcmp(pet->line, "metamorphic") == 0);
    ml.equip(0, "instruction_swap");                       // Attack wildcard: ransomware+trojan
    ml.equip(1, "signature_drift");                        // Defend wildcard: ransomware+trojan
    ModSlots mods;
    Combatant c = makePlayerCombatant(r, *pet, ml, mods);

    CHECK(c.polymorphic);                                  // the passive is live
    CHECK(c.wildPools.size() == c.moves.size());
    const WildPool& atk = c.wildPools[0];
    CHECK(!atk.empty());
    CHECK(atk.genericEnd > 0);                             // the shared roster is in there
    CHECK(atk.lineAEnd > atk.genericEnd);                  // ...and both named lines
    CHECK(static_cast<int>(atk.rows.size()) > atk.lineAEnd);
    // Every row matches the wildcard's own KIND and is legal at this pet's stage, which is
    // what makes an equipped slot's typing still mean what it says.
    for (const MoveDef* m : atk.rows) {
        CHECK(m->kind == MoveDef::Kind::Attack);
        CHECK(moveUnlockedAtStage(*m, pet->stage));
        CHECK(!moveIsWildcard(*m));                        // never draws another of its own
    }
    // A borrowed Trojan row hands over the Trojan passive; a generic one hands over nothing.
    const MoveDef* trojanRow = nullptr;
    for (int i = atk.genericEnd; i < static_cast<int>(atk.rows.size()); ++i)
        if (atk.rows[i]->line && std::strcmp(atk.rows[i]->line, "trojan") == 0)
            trojanRow = atk.rows[i];
    CHECK(trojanRow != nullptr);
    CHECK(wildBorrowedPassives(atk, trojanRow) != 0);
    CHECK(wildBorrowedPassives(atk, atk.rows[0]) == 0);

    // The Defend wildcard draws the defend half, which is the thinner one: it must still
    // have found rows, or the line's whole defensive side would silently be Quick Jab.
    const WildPool& def = c.wildPools[1];
    CHECK(!def.empty());
    for (const MoveDef* m : def.rows) CHECK(m->kind == MoveDef::Kind::Defend);

    // A pet on any OTHER line never runs the passive, however its kit is built.
    const CreatureDef* other = r.creature("paypup");
    if (other) {
        MoveLoadout pl = MoveLoadout::startingForLine(r, other->line);
        Combatant pc = makePlayerCombatant(r, *other, pl, mods);
        CHECK(!pc.polymorphic);
        CHECK(pc.wildPools.empty());                       // and allocates nothing for it
    }
}

// The Exploit picker's two levels. The bands present in the fight are the top level, so
// the box is at most four rows however deep the bag is, and the rows of one band are the
// second. One band means no choice, so the picker opens straight on its rows and C there
// cancels outright: the walk an early-game pet has always had.
void test_override_bands_are_the_top_level() {
    ContentRegistry r = ContentRegistry::embedded();
    Combatant p = mkCombatant(r, "P", 100, 10, {"quick_jab", "packet_storm"});
    Combatant e = mkCombatant(r, "E", 300, 5, {"quick_jab"});
    Combat cb;

    // Moves only: one band, so there is no band level to stand on and nothing to back
    // out to. The cursor is on a row from the first frame.
    cb.begin(p, e, {Combat::Stakes::Safe, 42});
    cb.openPicker();
    CHECK(cb.picker().bandCount() == 1 && !cb.picker().atBands());
    CHECK(!cb.picker().enterBand() && !cb.picker().leaveBand());
    cb.picker().next();
    CHECK(cb.picker().cursor() == 1);                 // walks the moves, as it always did

    // Add an item and a crew Exploit and there are three bands to choose between, so the
    // picker opens on THEM and a commit is inert until one is entered.
    cb.begin(p, e, {Combat::Stakes::Safe, 42});
    cb.openPicker({{"dyno_nuggets", "Dyno Nuggets", 30}},
                    CrewExploit{"DENIAL OF SERVICE", CrewExploitKind::NegateNextHits, 3});
    CHECK(cb.picker().bandCount() == 3 && cb.picker().atBands());
    CHECK(cb.picker().bandAt(0) == ExploitBand::Move &&
          cb.picker().bandAt(1) == ExploitBand::Item &&
          cb.picker().bandAt(2) == ExploitBand::Crew);
    cb.commitPick();
    CHECK(cb.picker().isOpen() && cb.exploitReady());  // nothing spent at the band level

    // The band cursor carries the flat cursor with it, so descending never has to invent
    // a row: two steps reach CREW, which is the last flat row.
    cb.picker().next(); cb.picker().next();
    const int crewRow = cb.picker().bandFirst(ExploitBand::Crew);
    CHECK(cb.picker().cursor() == crewRow);
    CHECK(cb.picker().enterBand() && !cb.picker().atBands());

    // Inside a band the walk wraps WITHIN it: a one-row band is a fixed point, and the
    // header naming it never stops being true.
    cb.picker().next();
    CHECK(cb.picker().cursor() == crewRow);
    CHECK(cb.picker().leaveBand() && cb.picker().atBands());
    CHECK(cb.picker().bandPick() == 2);             // back onto the band just left

    // The move band wraps across its own rows and no further.
    cb.picker().next();                            // CREW → MOVES, wrapping the bands
    CHECK(cb.picker().bandPick() == 0);
    cb.picker().enterBand();
    for (int i = 0; i < cb.picker().bandRows(ExploitBand::Move); ++i) cb.picker().next();
    CHECK(cb.picker().cursor() == 0);                 // a full lap of MOVES, not into ITEMS
}

// The LOCK: an operator spends their one Exploit to stop a wildcard slot rolling and keep
// what it last threw. The slot becomes ORDINARY (it casts that move and nothing else),
// and the trade is that a locked slot stops feeding Polymorph, because only unlearned
// casts pay.
void test_wildcard_lock_freezes_a_slot() {
    static const MoveDef q1{"q1", "Pool One", MoveDef::Kind::Attack, 6, 1, "", Stage::BootSector};
    static const MoveDef q2{"q2", "Pool Two", MoveDef::Kind::Attack, 7, 1, "", Stage::BootSector};
    static MoveDef wild{"wl", "Wildcard", MoveDef::Kind::Attack, 0, 1, "", Stage::BootSector};
    wild.drawLineA = "lineA";

    Combatant pet;
    pet.name = "Pet";
    pet.maxHealth = pet.health = 400;
    pet.speed = 10;
    pet.powerMultPct = 100;
    pet.moves = {&q1, &wild};     // the slot that rolls is not the first
    pet.chainFollow = {nullptr, &q2};
    pet.polymorphic = true;
    pet.wildPools.assign(2, WildPool{});
    pet.wildPools[1].rows = {&q1, &q2};
    pet.wildPools[1].genericEnd = 2;
    pet.wildPools[1].lineAEnd = 2;

    Combatant foe;
    foe.name = "Foe";
    foe.maxHealth = foe.health = 400;
    foe.speed = 10;
    foe.moves = {&q1};

    Combat c;
    c.begin(pet, foe, {Combat::Stakes::Safe, /*seed=*/999u, Combat::Opener::BySpeed,
            /*carryPlayerHealth=*/-1, /*exploitUses=*/1});
    CHECK(lockRows(c) == 0);          // nothing has rolled yet: no row to offer
    while (c.outcome() == Combat::Outcome::Ongoing && lockRows(c) == 0) c.step();
    CHECK(lockRows(c) == 1);          // the slot fired, so it can be committed
    const MoveDef* offered = c.player().wildPools[1].lastRolled;
    CHECK(offered == &q1 || offered == &q2);

    // Commit it: the picker's LOCK band sits after the moves and items, before the crew.
    c.openPicker();
    CHECK(c.picker().bandRows(ExploitBand::Move) == 2);
    while (c.picker().bandAt(c.picker().bandPick()) != ExploitBand::Lock) c.picker().next();
    c.picker().enterBand();                             // onto the band's one row
    c.commitPick();
    CHECK(!c.exploitReady());                  // it cost the one Exploit use

    CHECK(c.player().moves[1] == offered);      // the slot IS that move now
    CHECK(c.player().wildPools[1].empty());     // ...and has nothing left to draw
    CHECK(!c.player().chainFollow[1]);          // ...nor a next step to hand on
    CHECK(lockRows(c) == 0);          // so it can never be locked twice
    const int paidBefore = c.player().absorbedCount;
    for (int i = 0; i < 30 && c.outcome() == Combat::Outcome::Ongoing; ++i) {
        c.step();
        if (c.lastByPlayer() && c.lastMoveName())
            CHECK(std::strcmp(c.lastMoveName(), wild.displayName) != 0);
    }
    // A locked slot pays Polymorph nothing further: it has one move and already cast it.
    CHECK(c.player().absorbedCount == paidBefore);
}

// EVERY mod must actually reach the fight. Wiring one up takes THREE edits that no
// compiler ties together. A ModEffect value, the case in makePlayerCombatant that stores
// or applies it, and a ModRule row without which ModStateSet::apply silently returns,
// so a mod can ship looking complete, read as 0 at its hook, and cost a slot for nothing.
// Walked over every row rather than a list, so the next mod is covered by arriving.
void test_every_mod_reaches_the_fight() {
    ContentRegistry r = ContentRegistry::embedded();
    const CreatureDef* pet = r.creature("morphopus");
    CHECK(pet != nullptr);
    // The fixture kit carries BOTH kinds and a wildcard row, because several mods are
    // conditional on what the kit holds rather than unconditional: Air-Gap Ward scales off
    // the Defend count, Botnet Swarm off the Attack count, and Mutation Engine is inert
    // without Polymorph running. A single-kind kit reads those as wired nowhere.
    MoveLoadout ml = MoveLoadout::startingForLine(r, "metamorphic");
    ml.equip(0, "instruction_swap");            // ATK wildcard: also sets `polymorphic`
    ml.equip(1, "signature_drift");             // DEF, so the count-based mods register
    ModSlots none;
    const Combatant base = makePlayerCombatant(r, *pet, ml, none);

    for (const ModDef* m : r.allMods()) {
        // The two kinds combat never reads: one is paid by the Game after the fight, the
        // other against the fatigue tax. Both are legitimately invisible here.
        if (m->effectKind == ModEffect::PostBattleBits ||
            m->effectKind == ModEffect::FatigueFragCut ||
            m->effectKind == ModEffect::None)
            continue;
        ModSlots one;
        one.setEquipped(0, m->id);
        const Combatant with = makePlayerCombatant(r, *pet, ml, one);
        // Either it moved a base stat at build time, or it parked a live magnitude for a
        // hook to read. A mod that does neither is wired nowhere.
        const bool movedStat = with.powerMultPct != base.powerMultPct ||
                               with.defense != base.defense ||
                               with.maxHealth != base.maxHealth ||
                               with.speed != base.speed ||
                               with.defenseMultPct != base.defenseMultPct;
        const bool parkedLive = with.mods.find(m->effectKind) != nullptr;
        if (!movedStat && !parkedLive)
            std::printf("  MOD %s is wired nowhere\n", m->id);
        CHECK(movedStat || parkedLive);
    }

    // ...and the one that just failed this, pinned by name so the regression is legible:
    // Mutation Engine parks the stat-points-per-effect-kind the turn engine reads.
    ModSlots me;
    me.setEquipped(0, "mutation_engine");
    const Combatant c = makePlayerCombatant(r, *pet, ml, me);
    const ModDef* def = r.mod("mutation_engine");
    CHECK(def != nullptr);
    CHECK(c.mods.mag(ModEffect::PolymorphEffectPct) == def->magnitude);
}

// The grudge curve: Extortion Ledger's power bonus scales with what the pet is holding
// unsettled, and the scale is a property of the FIGHTER rather than of the mod, so it is
// assertable without resolving a fight, and the combat screen can draw the number the
// engine is multiplying by rather than a lookalike.
void test_ledger_grudge_scales_with_the_pool() {
    Combatant c;
    c.stage = Stage::Process;                       // body of kMaxHealthByStage[1]
    const int body = kMaxHealthByStage[stageIndex(c.stage)];

    CHECK(ledgerGrudgePct(c) == 0);                 // nothing owed, nothing owing
    c.ransomPool = body / 4;
    const int quarter = ledgerGrudgePct(c);
    CHECK(quarter > 0 && quarter < kLedgerGrudgeMaxPct);
    c.ransomPool = body / 2;
    CHECK(ledgerGrudgePct(c) > quarter);            // deeper pool, bigger grudge
    c.ransomPool = body;
    CHECK(ledgerGrudgePct(c) == kLedgerGrudgeFullPct);   // a pool its own size doubles it
    c.ransomPool = body * 10;
    CHECK(ledgerGrudgePct(c) == kLedgerGrudgeMaxPct);    // ...and it stops there

    // Measured against the STAGE's body, not a levelled maxHealth: the same denominator
    // the Obfuscation siphon uses, so a Health-steered pet never gets worse at its own
    // line's mechanic for having raised a different stat.
    Combatant levelled = c;
    levelled.ransomPool = body / 2;
    levelled.maxHealth = body * 8;
    Combatant plain = c;
    plain.ransomPool = body / 2;
    plain.maxHealth = body;
    CHECK(ledgerGrudgePct(levelled) == ledgerGrudgePct(plain));

    // Off the line it is inert: no pool, no grudge, whoever is carrying the mod.
    Combatant other;
    other.stage = Stage::Process;
    CHECK(ledgerGrudgePct(other) == 0);
}

// ===========================================================================
// THE INVESTMENT LADDER, INSIDE A FIGHT. The tier resolvers are gated as pure
// functions in test_progression.cpp; these are the other half: that the field
// each one sets actually changes what happens at the table. Every gate here is
// an A/B on ONE field of an otherwise identical fight: the seed, the kit and
// the speeds are held fixed so the RNG stream and the turn order cannot move,
// and the only difference between the two runs is the rung under test.
// ===========================================================================

// Speed T1 (first strike): the fight's opening blow, doubled for whoever lands it.
// Once, and once only. Also the thing that is easy to get wrong: the multiplier belongs
// to the FIGHT's first hit, not to each fighter's own, so a defender who ate the opening
// must not still be holding one.
void test_first_strike_doubles_only_the_opening_hit() {
    ContentRegistry r = ContentRegistry::embedded();
    auto play = [&r](int mult, std::vector<int>* hits) {
        // Fast player, slow fat enemy: the player opens and lands a run of hits, so the
        // first and the second are both observable in one run.
        Combatant p = mkCombatant(r, "P", 400, 40, {"quick_jab"});
        Combatant e = mkCombatant(r, "E", 4000, 1, {"quick_jab"});
        p.firstStrikeMult = mult;
        Combat cb;
        cb.begin(p, e, {Combat::Stakes::Safe, 90210});
        for (int i = 0; i < 12 && cb.outcome() == Combat::Outcome::Ongoing &&
                        static_cast<int>(hits->size()) < 3; ++i) {
            const bool pturn = cb.playerTurnNext();
            cb.step();
            if (pturn && cb.lastDamage() > 0) hits->push_back(cb.lastDamage());
        }
    };
    std::vector<int> plain, struck;
    play(1, &plain);
    play(kLevelSpeedFirstStrikeMult, &struck);
    CHECK(plain.size() >= 2 && struck.size() == plain.size());
    CHECK(plain[0] > 0);
    // The opening is multiplied...
    CHECK(struck[0] == plain[0] * kLevelSpeedFirstStrikeMult);
    // ...and nothing after it is. The rung is spent by the fight, not by the turn.
    for (std::size_t i = 1; i < plain.size(); ++i) CHECK(struck[i] == plain[i]);
}

// Defence T3 (backscatter): a share of what the WALL absorbed is dealt back. Measured on
// the attacker's Health, and only paid out of damage that was actually mitigated, which
// is what separates it from a flat thorns.
void test_backscatter_pays_out_of_what_the_wall_absorbed() {
    ContentRegistry r = ContentRegistry::embedded();
    auto play = [&r](int backscatterPct, int cutPct) {
        Combatant p = mkCombatant(r, "P", 4000, 1, {"quick_jab"});
        Combatant e = mkCombatant(r, "E", 4000, 40, {"quick_jab"});
        // A HEAVY swing on purpose. Every rung on the ladder is a percentage of a
        // percentage, and the engine's arithmetic is integer throughout: at Quick Jab's
        // own 6-point hit a 40% cut and a 40% cut with 20% pierce through it both floor to
        // the same number, and the gate would read as "the tier does nothing". The lean is
        // the standard combat magnitude knob (powerMultPct), so this is a bigger fighter
        // rather than a special case.
        e.powerMultPct = 2000;
        p.defense = cutPct;              // the wall the enemy's hits land on
        p.backscatterPct = backscatterPct;
        Combat cb;
        cb.begin(p, e, {Combat::Stakes::Safe, 5150});
        for (int i = 0; i < 6 && cb.outcome() == Combat::Outcome::Ongoing; ++i) {
            const bool pturn = cb.playerTurnNext();
            cb.step();
            if (!pturn && cb.lastDamage() > 0) break;   // one enemy hit resolved
        }
        return cb.enemy().health;
    };
    const int cut = 40;
    const int plain = play(0, cut);
    const int reflected = play(kLevelDefenseBackscatterPct, cut);
    CHECK(reflected < plain);                  // the attacker took something back
    // ...and it came out of the ABSORBED half, not out of the attack: with no wall to
    // absorb into, the same rung pays nothing at all.
    CHECK(play(kLevelDefenseBackscatterPct, 0) == play(0, 0));
}

// Health T3 (scrubbing) heals a share of BASE Health at this fighter's turn start, and
// Health T2 (mass) adds a share of the fighter's own max Health to every damaging hit.
// Gated together because they are the two ways the stat spends the pool it buys.
void test_health_tiers_scrub_and_mass() {
    ContentRegistry r = ContentRegistry::embedded();
    // SCRUBBING. A fighter taking chip damage from a weak attacker: with the rung it
    // ends a run of turns healthier than without it, same seed and same turn order.
    auto scrubbed = [&r](int scrubPct) {
        Combatant p = mkCombatant(r, "P", 400, 20, {"quick_jab"});
        Combatant e = mkCombatant(r, "E", 4000, 20, {"quick_jab"});
        p.scrubPct = scrubPct;
        Combat cb;
        cb.begin(p, e, {Combat::Stakes::Safe, 1234});
        for (int i = 0; i < 20 && cb.outcome() == Combat::Outcome::Ongoing; ++i) cb.step();
        return cb.player().health;
    };
    CHECK(scrubbed(kLevelHealthScrubPct) > scrubbed(0));
    // ...and it heals off the BODY, not the pool: two fighters on the same body heal the
    // same amount whatever their max Health, so Health points never compound the heal.
    {
        auto healOf = [&r](int maxHp) {
            Combatant p = mkCombatant(r, "P", maxHp, 20, {"quick_jab"});
            p.bodyHealth = 100;
            p.health = 10;
            p.scrubPct = kLevelHealthScrubPct;
            Combatant e = mkCombatant(r, "E", 4000, 1, {"checksum_guard"});
            Combat cb;
            cb.begin(p, e, {Combat::Stakes::Safe, 5, Combat::Opener::BySpeed,
                     /*carryPlayerHealth=*/10});
            cb.step();                                   // the player's turn: heal, then act
            return cb.player().health - 10;
        };
        CHECK(healOf(400) == healOf(1000));
        CHECK(healOf(400) == 100 * kLevelHealthScrubPct / 100);
    }

    // MASS. The same swing lands harder by exactly the share of the attacker's own max
    // Health, and a heavier body adds more.
    auto hit = [&r](int maxHp, int pct) {
        Combatant p = mkCombatant(r, "P", maxHp, 40, {"packet_storm"});
        p.ownHealthDamagePct = pct;
        Combatant e = mkCombatant(r, "E", 40000, 1, {"quick_jab"});
        Combat cb;
        cb.begin(p, e, {Combat::Stakes::Safe, 9});
        cb.step();
        return 40000 - cb.enemy().health;
    };
    CHECK(hit(1000, kLevelHealthOwnDamagePct) ==
          hit(1000, 0) + 1000 * kLevelHealthOwnDamagePct / 100);
    CHECK(hit(2000, kLevelHealthOwnDamagePct) > hit(1000, kLevelHealthOwnDamagePct));
    CHECK(levelHealthOwnDamagePct(kStatTier2Points - 1) == 0);
    CHECK(levelHealthOwnDamagePct(kStatTier2Points) == kLevelHealthOwnDamagePct);
}

// THE TURN LIMIT. Two fighters that cannot hurt each other do not fight forever: at
// kCombatTurnCap the fight is called on each side's share of its own max Health, and a
// dead level is a Draw. A fight that ends on its own before the cap is untouched.
void test_combat_turn_limit_calls_the_fight() {
    ContentRegistry r = ContentRegistry::embedded();
    // Braces only, so nothing ever lands and only the clock can end it. The two knobs
    // move each side off full: a carried player Health, and one tick of damage-over-time
    // on the enemy (begin() refills Health but leaves a planted DoT standing).
    auto stalemate = [&r](int playerHealth, int enemyDot) {
        Combatant p = mkCombatant(r, "P", 100, 10, {"checksum_guard"});
        Combatant e = mkCombatant(r, "E", 200, 10, {"checksum_guard"});
        e.dotPerTurn = enemyDot;
        e.dotTurnsLeft = enemyDot > 0 ? 1 : 0;
        Combat cb;
        cb.begin(p, e, {Combat::Stakes::Safe, 3, Combat::Opener::BySpeed, playerHealth});
        int steps = 0;
        while (cb.outcome() == Combat::Outcome::Ongoing && steps < kCombatTurnCap * 2)
            if (cb.step()) ++steps;
        CHECK(steps == kCombatTurnCap);                  // called exactly on the limit
        // Whatever it was called, only a Win is not a loss.
        CHECK(cb.lostOrDrawn() == (cb.outcome() != Combat::Outcome::Win));
        return cb.outcome();
    };
    CHECK(stalemate(-1, 0) == Combat::Outcome::Draw);    // both untouched: dead level
    CHECK(stalemate(-1, 2) == Combat::Outcome::Win);     // 100% vs 99%
    CHECK(stalemate(50, 0) == Combat::Outcome::Lose);    // 50% vs 100%
}

// Power T2 (ring zero) and T3 (guard smash): the two ways committed Power gets PAST a
// defence rather than over it. One lands on the % cut, the other on a one-shot brace, and
// each is checked against the thing it is supposed to move.
void test_power_tiers_get_past_a_defence() {
    ContentRegistry r = ContentRegistry::embedded();
    // RING ZERO, against a wall. Innate pierce is dealt into the same chain as a move's
    // and a mod's, so a walled target takes more from the same swing.
    auto throughWall = [&r](int piercePct) {
        Combatant p = mkCombatant(r, "P", 400, 40, {"quick_jab"});
        Combatant e = mkCombatant(r, "E", 40000, 1, {"quick_jab"});
        p.powerMultPct = 2000;                // heavy enough for integer maths to show it
        p.piercePct = piercePct;
        e.defense = 50;
        Combat cb;
        cb.begin(p, e, {Combat::Stakes::Safe, 24680});
        for (int i = 0; i < 8 && cb.outcome() == Combat::Outcome::Ongoing; ++i) {
            const bool pturn = cb.playerTurnNext();
            cb.step();
            if (pturn && cb.lastDamage() > 0) return cb.lastDamage();
        }
        return 0;
    };
    const int blunt = throughWall(0);
    CHECK(blunt > 0);
    CHECK(throughWall(kLevelPowerPiercePct) > blunt);
    // ...and Defence T1 is the answer to it: the same pierce against a hardened target
    // buys less than against a bare one.
    auto throughHardenedWall = [&r](int piercePct, int resistPct) {
        Combatant p = mkCombatant(r, "P", 400, 40, {"quick_jab"});
        Combatant e = mkCombatant(r, "E", 40000, 1, {"quick_jab"});
        p.powerMultPct = 2000;                // heavy enough for integer maths to show it
        p.piercePct = piercePct;
        e.defense = 50;
        e.pierceResistPct = resistPct;
        Combat cb;
        cb.begin(p, e, {Combat::Stakes::Safe, 24680});
        for (int i = 0; i < 8 && cb.outcome() == Combat::Outcome::Ongoing; ++i) {
            const bool pturn = cb.playerTurnNext();
            cb.step();
            if (pturn && cb.lastDamage() > 0) return cb.lastDamage();
        }
        return 0;
    };
    CHECK(throughHardenedWall(kLevelPowerPiercePct, kLevelDefensePierceResistPct) <
          throughHardenedWall(kLevelPowerPiercePct, 0));

    // GUARD SMASH, against a real brace. The enemy's kit is brace-ONLY, so it puts a
    // guard up on every turn it gets whatever its Health is doing, which is what makes
    // the two runs comparable without steering either of them.
    auto throughBrace = [&r](int smashPct) {
        Combatant p = mkCombatant(r, "P", 400, 40, {"quick_jab"});
        Combatant e = mkCombatant(r, "E", 40000, 10, {"checksum_guard"});
        p.powerMultPct = 2000;                // ...and heavy enough to outweigh the brace
        p.guardSmashPct = smashPct;
        Combat cb;
        cb.begin(p, e, {Combat::Stakes::Safe, 13579});
        for (int i = 0; i < 40 && cb.outcome() == Combat::Outcome::Ongoing; ++i) {
            const bool pturn = cb.playerTurnNext();
            const bool braced = cb.enemy().guard > 0;
            cb.step();
            // The first player swing that actually met a standing brace.
            if (pturn && braced && cb.lastDamage() > 0) return cb.lastDamage();
        }
        return 0;
    };
    const int intoBrace = throughBrace(0);
    CHECK(intoBrace > 0);                       // the fight really did reach a braced swing
    CHECK(throughBrace(kLevelPowerGuardSmashPct) > intoBrace);
}

// Under a scramble the picker opens on a row the pet can read whenever there is one, at
// the row level of a one-band picker and on descending into a band of a deeper one. The
// pet here reads exactly one of its three moves, so wherever the shuffle puts that row is
// where the cursor has to be, and B there spends the Exploit on that move.
void test_scrambled_picker_opens_on_a_readable_row() {
    ContentRegistry r = ContentRegistry::embedded();
    const char* readable = r.move("packet_storm")->displayName;
    SigilSet sigils = 0;
    for (const char* p = readable; *p; ++p)
        if (asciiUpper(*p) >= 'A' && asciiUpper(*p) <= 'Z') sigils |= 1u << (asciiUpper(*p) - 'A');
    Combatant pet = mkCombatant(r, "P", 100, 10, {"quick_jab", "packet_storm", "fork_bomb"});
    pet.scrambleTurns = 3;
    const Combatant foe = mkCombatant(r, "E", 300, 5, {"quick_jab"});
    for (uint32_t seed = 1; seed <= 12; ++seed)
        for (const bool banded : {false, true}) {
            Combat cb;
            cb.begin(pet, foe, {Combat::Stakes::Safe, seed});
            std::vector<ExploitItem> bag;
            if (banded) bag.push_back({"disk_scrubber", "Disk Scrubber", 20});
            cb.openPicker(bag, {}, sigils);
            CHECK(cb.picker().atBands() == banded);
            if (banded) CHECK(cb.picker().enterBand());
            CHECK(cb.picker().row(cb.picker().cursor()).index == 1);
            const int uses = cb.exploitsLeft();
            cb.commitPick();
            CHECK(!cb.picker().isOpen() && cb.exploitsLeft() == uses - 1);
        }
}

// The swing a failed escape hands over is a whole turn of the enemy's: it starts the
// enemy's own run of hits, so a run the pet had going is never lent to it.
void test_failed_escape_is_the_enemys_own_turn() {
    ContentRegistry r = ContentRegistry::embedded();
    const Combatant pet = mkCombatant(r, "P", 5000, 40, {"quick_jab"});
    const Combatant foe = mkCombatant(r, "E", 5000, 4, {"quick_jab"});
    int failed = 0;
    for (uint32_t seed = 1; seed <= 20; ++seed) {
        Combat cb;
        cb.begin(pet, foe, {Combat::Stakes::Live, seed, Combat::Opener::BySpeed});
        while (cb.streakCount() < 3) cb.step();
        CHECK(cb.lastByPlayer());
        cb.flee();
        if (cb.outcome() != Combat::Outcome::Ongoing) continue;
        ++failed;
        CHECK(!cb.lastByPlayer());
        CHECK(cb.streakCount() == 1);
    }
    CHECK(failed > 0);
}

// B on a picker row the pet cannot read does nothing at all: the use stays, the picker
// stays open, and the Exploit cue is not played for a press that fired no Exploit.
void test_unreadable_exploit_row_stays_silent() {
    FightScreenProbe host;
    host.run = Fight::started(FightCaller::Sim);
    Combatant pet = mkCombatant(host.reg, "A", 40, 10, {"packet_storm"});
    pet.scrambleTurns = 3;
    host.run.combat.begin(pet, mkCombatant(host.reg, "B", 40, 10, {"packet_storm"}),
                          {Combat::Stakes::Safe, 7, Combat::Opener::BySpeed, -1, 1});
    FightScreen screen;
    host.run.combat.openPicker({}, {}, /*sigils=*/0);
    screen.onButton(host, press(Button::B));
    CHECK(host.run.combat.picker().isOpen() && host.run.combat.exploitReady());
    CHECK(host.sounds == 0);

    // The chord asks for the picker, except in a duel, which stops for nobody.
    screen.onButton(host, {Button::A, true, true});
    CHECK(host.pickerAsks == 1);
    host.run.caller = FightCaller::Duel;
    screen.onButton(host, {Button::A, true, true});
    CHECK(host.pickerAsks == 1);
    host.run.caller = FightCaller::Sim;

    host.run.combat.picker().close();
    host.run.combat.openPicker({}, {}, ~SigilSet{0});
    screen.onButton(host, press(Button::B));
    CHECK(!host.run.combat.picker().isOpen() && host.sounds == 1);
}
