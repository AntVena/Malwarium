// test_crew_peers.cpp: native gates for the Hacker CREW and the PEERS ledger.
#include "test_gates.h"

#include "core/content/effect_text.h"   // effectText: a crew Exploit's page prose
#include "core/ui/layout.h"             // kMargin: the width that prose is wrapped to
#include "core/ui/peer_block.h"
#include "core/ui/theme.h"

// --- Hacker CREW: membership, the home-network gate, and the crew Exploit -------

// The crew Exploit's negation charges absorb whole attacks, exactly `magnitude` of
// them, and are spent BEFORE a passive one-shot (RAID Mirror) so the passive stays
// held for afterwards.
void test_crew_exploit_negates_next_hits() {
    ContentRegistry r = ContentRegistry::embedded();
    Combatant p = mkCombatant(r, "P", 100, 5, {"quick_jab"});
    p.mods.arm(ModEffect::RaidMirror);          // a passive one-shot armed alongside
    Combatant e = mkCombatant(r, "E", 5000, 10, {"quick_jab"});   // enemy acts first/often
    Combat cb;
    cb.begin(p, e, {Combat::Stakes::Safe, 42, Combat::Opener::Enemy,
             /*carryPlayerHealth=*/-1, /*exploitUses=*/1});

    cb.openPicker({}, CrewExploit{"DENIAL OF SERVICE",
                                    CrewExploitKind::NegateNextHits, 3});
    CHECK(cb.picker().bandRows(ExploitBand::Crew) == 1);
    const int crewRow = cb.picker().bandRows(ExploitBand::Move);          // no items in this picker
    while (cb.picker().bandAt(cb.picker().bandPick()) != ExploitBand::Crew)
        cb.picker().next();
    cb.picker().enterBand();
    CHECK(cb.picker().cursor() == crewRow);
    cb.commitPick();
    CHECK(cb.player().crewExploit.charges == 3);
    CHECK(!cb.exploitReady());                          // firing it spends a use

    const int hp0 = cb.player().health;
    int guard = 0;
    while (cb.player().crewExploit.charges > 0 && guard++ < 400) cb.step();
    CHECK(cb.player().health == hp0);                    // all three bounced
    CHECK(cb.player().mods.armed(ModEffect::RaidMirror));  // ...without burning the passive

    // With the charges gone the mirror takes the NEXT hit, and only after that does
    // damage finally reach Health.
    while (cb.player().mods.armed(ModEffect::RaidMirror) && guard++ < 400) cb.step();
    CHECK(cb.player().health == hp0);
    while (cb.player().health == hp0 && guard++ < 400) cb.step();
    CHECK(cb.player().health < hp0);
}

// Every crew row is a well-formed use of the effect vocabulary: a kind that has a tag
// to print, and a magnitude that agrees with how that kind meters itself. A STICKY kind
// counts nothing, so a number on its row would be one the readout has to drop.
void test_crew_roster_exploits_are_well_formed() {
    CHECK(kCrewCount > 0);
    for (int i = 0; i < kCrewCount; ++i) {
        const CrewExploitDef& x = kCrews[i].exploit;
        CHECK(x.kind != CrewExploitKind::None);
        CHECK(crewExploitTag(x.kind)[0] != '\0');
        if (crewExploitIsSticky(x.kind)) CHECK(x.magnitude == 0);
        else                             CHECK(x.magnitude > 0);
        // ...and the label the three surfaces share says exactly one of the two things.
        char label[16];
        crewExploitLabel(label, sizeof(label), x.kind, x.magnitude);
        CHECK(std::strstr(label, crewExploitTag(x.kind)) == label);
        CHECK((std::strchr(label, 'x') != nullptr) == (x.magnitude > 0));
    }
}

// Escalation banks each landed hit's FINAL damage as Power, for exactly `magnitude`
// hits, and compounds: every charge is worth more than the one before it because it is
// banking a swing the previous charge paid for.
void test_crew_escalation_banks_damage_as_power() {
    ContentRegistry r = ContentRegistry::embedded();
    // One move each, so chooseMove is deterministic and every player turn is the same
    // 24-power swing scaled by whatever Power has been banked so far.
    Combatant p = mkCombatant(r, "P", 100, 100, {"rootkit_strike"});
    Combatant e = mkCombatant(r, "E", 5000, 1, {"checksum_guard"});
    Combat cb;
    cb.begin(p, e, {Combat::Stakes::Safe, 7});

    cb.openPicker({}, CrewExploit{"ESCALATION",
                                    CrewExploitKind::PowerByDamageDealt, 3});
    while (cb.picker().bandAt(cb.picker().bandPick()) != ExploitBand::Crew)
        cb.picker().next();
    cb.picker().enterBand();
    cb.commitPick();
    CHECK(cb.player().crewExploit.charges == 3);
    CHECK(cb.player().stackPowerBonus == 0);   // arming alone banks nothing

    int guard = 0;
    while (cb.player().crewExploit.charges > 0 && guard++ < 400) cb.step();
    // 24 at 100% -> +24; 24 at 124% = 29 -> +29; 24 at 153% = 36 -> +36.
    CHECK(cb.player().stackPowerBonus == 24 + 29 + 36);

    // Spent: the fourth swing lands harder than any of the three, and banks nothing.
    const int banked = cb.player().stackPowerBonus;
    for (int i = 0; i < 6 && guard++ < 400; ++i) cb.step();
    CHECK(cb.player().stackPowerBonus == banked);
}

// Net Neutrality snaps the live stat leans back to what the pet walked in with, and
// then holds them there: a siphon that lands afterwards takes nothing, and, because a
// steal is a transfer, pays the thief nothing either.
void test_crew_net_neutrality_resets_then_floors_the_leans() {
    ContentRegistry r = ContentRegistry::embedded();
    Combatant p = mkCombatant(r, "P", 5000, 5, {"checksum_guard"});
    p.defense = 40;
    Combatant e = mkCombatant(r, "E", 5000, 50, {"spear_strike", "stale_read"});
    e.shieldHp = 500;   // the bubble the volatile half of the steal track is gated on
    Combat cb;
    cb.begin(p, e, {Combat::Stakes::Safe, 11, Combat::Opener::Enemy});
    const int pow0 = cb.player().powerMultPct;
    const float spd0 = cb.player().speed;
    const int def0 = cb.player().defense;

    int guard = 0;
    while ((cb.player().powerMultPct == pow0 || cb.player().defense == def0) && guard++ < 400)
        cb.step();
    CHECK(cb.player().defense < def0);
    CHECK(cb.player().powerMultPct < pow0);      // Power siphoned...
    CHECK(cb.player().speed < spd0);             // ...and speed with it
    const int thiefPow = cb.enemy().powerMultPct;

    cb.openPicker({}, CrewExploit{"NET NEUTRALITY",
                                    CrewExploitKind::ResetStatsAndFloor, 0});
    while (cb.picker().bandAt(cb.picker().bandPick()) != ExploitBand::Crew)
        cb.picker().next();
    cb.picker().enterBand();
    cb.commitPick();
    CHECK(cb.player().powerMultPct == pow0);     // snapped back to the fight-start lean
    CHECK(cb.player().defense == def0);
    CHECK(cb.player().speed == spd0);

    CHECK(cb.player().crewExploit.live());       // it shows, though it has no count to run down

    // ...and it stays there through every hit that follows, with nothing crossing over.
    for (int i = 0; i < 40 && guard++ < 400; ++i) cb.step();
    CHECK(cb.player().powerMultPct == pow0);
    CHECK(cb.player().speed == spd0);
    CHECK(cb.enemy().powerMultPct == thiefPow);  // the siphon comes back empty
}

// Malbeast In The Middle copies the enemy's own self-buffs onto the player as they
// land, and only once it has been fired.
void test_crew_mitm_copies_enemy_buffs() {
    ContentRegistry r = ContentRegistry::embedded();
    Combatant p = mkCombatant(r, "P", 5000, 1, {"quick_jab"});
    // RSA Vault: a brace, and what is left of it hardens at the caster's next turn.
    const int kBrace = r.move("rsa_vault")->power;
    Combatant e = mkCombatant(r, "E", 5000, 20, {"rsa_vault"});
    Combat cb;
    cb.begin(p, e, {Combat::Stakes::Safe, 5, Combat::Opener::Enemy});

    cb.step();                                   // an enemy cast before the Exploit
    CHECK(cb.enemy().guard == kBrace && cb.enemy().stackDefenseBonus == 0);
    CHECK(cb.player().guard == 0 && cb.player().stackDefenseBonus == 0);

    cb.openPicker({}, CrewExploit{"MALBEAST IN THE MIDDLE",
                                    CrewExploitKind::MirrorEnemyBuffs, 0});
    while (cb.picker().bandAt(cb.picker().bandPick()) != ExploitBand::Crew)
        cb.picker().next();
    cb.picker().enterBand();
    cb.commitPick();
    CHECK(cb.player().guard == 0);               // firing copies nothing already cast
    CHECK(cb.lastByPlayer() && cb.lastMoveName()[0]);   // and it is named, as any turn is

    int guard = 0;
    while (cb.player().guard == 0 && guard++ < 400) cb.step();
    CHECK(cb.player().guard == kBrace);          // the next brace is copied whole...
    const int hardened = cb.enemy().stackDefenseBonus;
    while (cb.enemy().stackDefenseBonus == hardened && guard++ < 400) cb.step();
    CHECK(cb.player().stackDefenseBonus > 0);    // ...and so is what is left of it, hardening
}

// Backup Plan B catches the blow that would have ended the fight: half of max back,
// the overkill paid out as Power scaled by the turns still on the clock, one shot.
void test_crew_backup_plan_b_saves_and_rallies() {
    ContentRegistry r = ContentRegistry::embedded();
    Combatant p = mkCombatant(r, "P", 100, 1, {"quick_jab"});
    Combatant e = mkCombatant(r, "E", 5000, 50, {"rootkit_strike"});   // 24 a swing
    Combat cb;
    // Carried in at 10 Health, so the first swing buries the pet 14 past 0.
    cb.begin(p, e, {Combat::Stakes::Safe, 3, Combat::Opener::Enemy,
             /*carryPlayerHealth=*/10});
    cb.openPicker({}, CrewExploit{"BACKUP PLAN B",
                                    CrewExploitKind::DeathSaveRally, 3});
    while (cb.picker().bandAt(cb.picker().bandPick()) != ExploitBand::Crew)
        cb.picker().next();
    cb.picker().enterBand();
    cb.commitPick();
    CHECK(cb.player().crewExploit.turns == 3);

    cb.step();
    CHECK(cb.outcome() == Combat::Outcome::Ongoing);
    CHECK(cb.player().health == 50);                  // restored TO half of max...
    CHECK(cb.player().stackPowerBonus == 14 * 3);     // ...and paid the overkill back
    CHECK(cb.player().crewExploit.kind == CrewExploitKind::None);   // consumed
    CHECK(!cb.player().crewExploit.live());
}

// ...and the clock is the incoming turns it covers. Three of the malbeast's turns pass
// without it being needed, and the blow that comes after is simply fatal.
void test_crew_backup_plan_b_clock_runs_out() {
    ContentRegistry r = ContentRegistry::embedded();
    Combatant p = mkCombatant(r, "P", 200, 1, {"quick_jab"});
    Combatant e = mkCombatant(r, "E", 5000, 50, {"rootkit_strike"});   // 9 swings to KO
    Combat cb;
    cb.begin(p, e, {Combat::Stakes::Safe, 3, Combat::Opener::Enemy});
    cb.openPicker({}, CrewExploit{"BACKUP PLAN B",
                                    CrewExploitKind::DeathSaveRally, 3});
    while (cb.picker().bandAt(cb.picker().bandPick()) != ExploitBand::Crew)
        cb.picker().next();
    cb.picker().enterBand();
    cb.commitPick();

    cb.step();
    CHECK(cb.player().crewExploit.turns == 2);   // one enemy turn, one off the clock
    CHECK(cb.player().crewExploit.live());
    int guard = 0;
    while (cb.player().crewExploit.turns > 0 && guard++ < 400) cb.step();
    CHECK(!cb.player().crewExploit.live());      // expired, unfired
    CHECK(cb.player().health > 0 && cb.outcome() == Combat::Outcome::Ongoing);

    while (cb.outcome() == Combat::Outcome::Ongoing && guard++ < 400) cb.step();
    CHECK(cb.outcome() == Combat::Outcome::Lose);
    CHECK(cb.player().stackPowerBonus == 0);     // it never got to rally
}

// Enlisting is gated on holding a home network, and membership cannot outlive it.
void test_crew_requires_home_network() {
    Game g{StartMode::Hatched};
    CHECK(g.operatorRecord().crewIndex == -1 && !g.operatorRecord().hasHomeNetwork() &&
          g.activeCrew() == nullptr);

    CHECK(!g.joinCrew(0));                        // no home network -> refused
    CHECK(g.operatorRecord().crewIndex == -1);

    g.setHomeNetwork(0x001122334455ull, "HOME_AP");
    CHECK(g.operatorRecord().hasHomeNetwork() && std::strcmp(g.operatorRecord().homeNetworkName,
                                                             "HOME_AP") == 0);
    CHECK(g.joinCrew(0));
    const int told = g.log().size();
    CHECK(newestLogIs(g, LogEventType::ItemGained, g.activeCrew()->displayName));
    CHECK(earned(g, ach::kCrewEnlisted));
    CHECK(g.joinCrew(0) && g.log().size() == told);   // already in: nothing to say twice
    CHECK(g.operatorRecord().crewIndex == 0);
    CHECK(std::strcmp(g.activeCrew()->id, "deniers_of_service") == 0);
    CHECK(!g.joinCrew(kCrewCount));               // out of range -> refused, no change
    CHECK(g.operatorRecord().crewIndex == 0);

    // Clearing the home network drops the crew with it: a member is always somebody's
    // defender.
    g.setHomeNetwork(0, "");
    CHECK(!g.operatorRecord().hasHomeNetwork() && g.operatorRecord().crewIndex == -1);
    g.setHomeNetwork(0, "NOWHERE");
    CHECK(g.operatorRecord().homeNetworkName[0] == '\0');

    // A name longer than the record keeps is cut and still ends.
    const std::string lengthy(80, 'N');
    g.setHomeNetwork(1, lengthy.c_str());
    CHECK(std::strlen(g.operatorRecord().homeNetworkName) ==
          sizeof(g.operatorRecord().homeNetworkName) - 1);
}

// The CREW screen end-to-end on buttons, all four views: claim a home network from the
// ledger the pet built by walking, browse a SIDE, open a crew's page, and enlist from
// it. Every view renders, and C walks back up them one at a time rather than dropping
// out of the screen from wherever it is pressed.
void test_crew_screen_pick_home_then_enlist() {
    Game g{StartMode::Hatched};
    const uint8_t bssid[6] = {0x11, 0x22, 0x33, 0x44, 0x55, 0x66};
    walkAndCreditNetwork(g, bssid, "Neighbour");   // one known network in the ledger

    // Explore-mode claims A+C for its control overlay, so stop exploring first:
    // the Hacker face is only reachable from a quiet habitat.
    while (g.nav() != Game::Nav::Idle) tapC(g);
    // A running walk claims the A+C chord for its control overlay, so the Hacker face
    // below is unreachable until the walk is put down.
    if (g.exploreWalk().active) stopExplore(g);
    CHECK(!g.exploreWalk().active && g.nav() == Game::Nav::Idle);
    g.onButton({Button::A, true, true});           // A+C -> hacker face
    CHECK(g.face() == Game::Face::Hacker);
    g.onButton(press(Button::A));
    while (hackerCarouselSlots()[g.cursor()].id != HackerSlotId::Crew)
        g.onButton(press(Button::A));
    CHECK(hackerCarouselSlots()[g.cursor()].accessible);
    g.onButton(press(Button::B));
    CHECK(g.nav() == Game::Nav::Submenu);

    Framebuffer fb(kActiveW, kActiveH);
    CHECK(g.crewScreen().view() == CrewView::Hub);    // entry is always the top view
    g.render(fb);
    CHECK(hasDarkInk(fb, 0, 0, kActiveW, kActiveH));

    // Hub row 0 is HOME NET: B opens the picker over it, B again takes the focused
    // network and drops back to the Hub.
    g.onButton(press(Button::B));
    CHECK(g.crewScreen().view() == CrewView::Picker);
    g.render(fb);
    CHECK(hasDarkInk(fb, 0, 0, kActiveW, kActiveH));
    g.onButton(press(Button::B));
    CHECK(g.crewScreen().view() == CrewView::Hub);
    CHECK(g.operatorRecord().hasHomeNetwork());
    CHECK(std::strcmp(g.operatorRecord().homeNetworkName, "Neighbour") == 0);

    // Hub rows 1 and 2 are the two sides. Crew 0 is Blue, so step past RED to it.
    CHECK(kCrews[0].team == CrewTeam::Blue);
    g.onButton(press(Button::A));
    g.onButton(press(Button::A));
    g.onButton(press(Button::B));
    CHECK(g.crewScreen().view() == CrewView::Team);
    g.render(fb);
    CHECK(hasDarkInk(fb, 0, 0, kActiveW, kActiveH));
    CHECK(!finds(fb, "JOINED", palColor(Pal::ACCENT)));

    // The side's first row is its first crew in table order, and B opens its page.
    g.onButton(press(Button::B));
    CHECK(g.crewScreen().view() == CrewView::Detail);
    g.render(fb);
    CHECK(hasDarkInk(fb, 0, 0, kActiveW, kActiveH));

    // B is the page's one verb: enlist, then resign.
    g.onButton(press(Button::A));
    CHECK(g.operatorRecord().crewIndex == -1 && g.crewScreen().view() == CrewView::Detail);
    g.onButton(press(Button::B));
    CHECK(g.operatorRecord().crewIndex == 0);
    g.render(fb);                                  // ...and the page redraws as JOINED
    CHECK(hasDarkInk(fb, 0, 0, kActiveW, kActiveH));
    g.onButton(press(Button::B));
    CHECK(g.operatorRecord().crewIndex == -1);

    // C steps back up one view at a time, and only leaves the screen from the Hub.
    tapC(g);
    CHECK(g.crewScreen().view() == CrewView::Team && g.nav() == Game::Nav::Submenu);
    tapC(g);
    CHECK(g.crewScreen().view() == CrewView::Hub && g.nav() == Game::Nav::Submenu);
    tapC(g);
    CHECK(g.nav() == Game::Nav::Cursor);
}

// The Hub's two side rows are the fixed Red/Blue pair, and each opens its OWN side:
// the roster is filtered, not reordered, so a crew is found wherever it sits in the
// table. Enlisting from the Red screen cannot land you in a Blue crew.
void test_crew_sides_filter_the_roster() {
    // The filter is a pure function of the table, so assert it there first: the two
    // sides partition kCrews exactly, with nothing counted twice or dropped.
    CHECK(crewTeamCount(CrewTeam::Red) + crewTeamCount(CrewTeam::Blue) == kCrewCount);
    for (int t = 0; t < 2; ++t) {
        const CrewTeam team = t == 0 ? CrewTeam::Red : CrewTeam::Blue;
        const int n = crewTeamCount(team);
        CHECK(crewByTeam(team, n) == -1);            // one past the end is nothing
        int last = -1;
        for (int i = 0; i < n; ++i) {
            const int idx = crewByTeam(team, i);
            CHECK(idx > last);                       // table order, no repeats
            CHECK(kCrews[idx].team == team);
            last = idx;
        }
    }

    // ...and end to end: the Red row opens Red, and every crew it can reach is Red.
    Game g{StartMode::Hatched};
    g.setHomeNetwork(0x001122334455ull, "HOME_AP");
    while (g.nav() != Game::Nav::Idle) tapC(g);
    g.onButton({Button::A, true, true});
    g.onButton(press(Button::A));
    while (hackerCarouselSlots()[g.cursor()].id != HackerSlotId::Crew)
        g.onButton(press(Button::A));
    g.onButton(press(Button::B));

    g.onButton(press(Button::A));                    // Hub row 1 = RED
    g.onButton(press(Button::B));
    CHECK(g.crewScreen().view() == CrewView::Team);
    Framebuffer fb(kActiveW, kActiveH);
    for (int i = 0; i < crewTeamCount(CrewTeam::Red); ++i) {
        g.onButton(press(Button::B));                // open row i's page
        CHECK(g.crewScreen().view() == CrewView::Detail);
        g.render(fb);
        CHECK(hasDarkInk(fb, 0, 0, kActiveW, kActiveH));
        g.onButton(press(Button::B));                // enlist from it
        CHECK(g.activeCrew() && g.activeCrew()->team == CrewTeam::Red);
        g.onButton(press(Button::B));                // resign
        CHECK(g.operatorRecord().crewIndex == -1);
        tapC(g);                // back to the side
        g.onButton(press(Button::A));                // next row
    }
}

// A crew page can't offer a button that would silently do nothing: without a home
// network the verb is the precondition, and B changes nothing.
void test_crew_detail_gates_enlist_on_the_home_net() {
    Game g{StartMode::Hatched};
    while (g.nav() != Game::Nav::Idle) tapC(g);
    g.onButton({Button::A, true, true});
    g.onButton(press(Button::A));
    while (hackerCarouselSlots()[g.cursor()].id != HackerSlotId::Crew)
        g.onButton(press(Button::A));
    g.onButton(press(Button::B));
    CHECK(!g.operatorRecord().hasHomeNetwork());

    g.onButton(press(Button::A));                    // past HOME NET to a side
    g.onButton(press(Button::B));
    g.onButton(press(Button::B));                    // ...and into a crew's page
    CHECK(g.crewScreen().view() == CrewView::Detail);
    Framebuffer fb(kActiveW, kActiveH);
    g.render(fb);                                    // renders the gated verb
    CHECK(hasDarkInk(fb, 0, 0, kActiveW, kActiveH));

    g.onButton(press(Button::B));                    // the verb is inert
    CHECK(g.operatorRecord().crewIndex == -1);
    CHECK(g.crewScreen().view() == CrewView::Detail);   // ...and doesn't bounce you out
}

// Every crew's page has a description that resolves its template and fits: the page draws the whole
// of it at once, so a row past its lines would be cut.
void test_crew_exploit_descriptions_resolve_and_fit() {
    for (int i = 0; i < kCrewCount; ++i) {
        const EffectText prose = effectText(kCrews[i].exploit);
        CHECK(!prose.empty());
        CHECK(!prose.atCap());
        CHECK(std::strchr(prose.c_str(), '{') == nullptr);
        CHECK(std::strchr(prose.c_str(), '}') == nullptr);
        CHECK(textWrapLines(prose.c_str(), kActiveW - 2 * kMargin) <= kCrewProseLines);
        // ...and the motto, which the page WRAPS beside the team glyph rather than
        // marqueeing. Three lines is what it reserves; a fourth would be cut, and nobody
        // notices a motto losing its end.
        CHECK(textWrapLines(kCrews[i].tagline,
                            kActiveW - kMargin - (kMargin + 16 + 8)) <= 3);
    }
}

// The picker answers one question ("which of the networks I can hear RIGHT NOW am I
// claiming?"), so every row is a live in-range sighting. History alone is never an
// offer; the ledger only supplies the walked-in tally that tells the familiar network
// apart from its neighbours' APs.
void test_crew_picker_offers_networks_in_range() {
    Game g{StartMode::Hatched};
    g.airwaves().rememberNetwork(0x00AAAAAAAAAAull, "WALKED_PAST", 7);   // history only

    CrewNetRow rows[kNetVisibleCap];
    CHECK(g.crewNetworkRows(rows, kNetVisibleCap) == 0);   // walked past != in range now

    const uint8_t fresh[6] = {0x00, 0xBB, 0xBB, 0xBB, 0xBB, 0xBB};   // in range, unwalked
    CHECK(g.registerNetwork(fresh, "IN_RANGE"));
    const uint8_t both[6] = {0x00, 0xAA, 0xAA, 0xAA, 0xAA, 0xAA};    // in range AND walked
    CHECK(g.registerNetwork(both, "WALKED_PAST"));

    const int n = g.crewNetworkRows(rows, kNetVisibleCap);
    CHECK(n == 2);                                   // one row per in-range network
    // Most-walked first: the tally is evidence for the choice, not a source of rows.
    CHECK(std::strcmp(rows[0].name, "WALKED_PAST") == 0 && rows[0].count == 7);
    CHECK(std::strcmp(rows[1].name, "IN_RANGE") == 0 && rows[1].count == 0);

    // A network in range is a real, claimable offer: no walk required first.
    g.setHomeNetwork(rows[1].key, rows[1].name);
    CHECK(g.operatorRecord().hasHomeNetwork() && std::strcmp(g.operatorRecord().homeNetworkName,
                                                             "IN_RANGE") == 0);
}

// The picker claims the row under the cursor, not the top one.
void test_home_net_picker_claims_the_row_it_is_on() {
    Game g{StartMode::Hatched};
    const uint8_t a[6] = {0x02, 0, 0, 0, 0, 0x0A};
    const uint8_t b[6] = {0x02, 0, 0, 0, 0, 0x0B};
    g.registerNetwork(a, "ONE");
    g.registerNetwork(b, "TWO");
    enterCfgTarget(g, CfgScreen::Link);
    for (int i = 0; i < 3; ++i) tapA(g);   // past the three modes
    tapB(g);
    CHECK(g.cfgScreen() == CfgScreen::HomeNet);
    CrewNetRow rows[kNetVisibleCap];
    CHECK(g.crewNetworkRows(rows, kNetVisibleCap) == 2);
    CHECK(focused(g, rows[0].name) && !focused(g, rows[1].name));
    CHECK(says(g, "NEW", Pal::INK_DIM) && !says(g, "HOME", Pal::ACCENT));
    tapA(g);
    CHECK(says(g, rows[0].name, Pal::INK) && focused(g, rows[1].name));
    tapB(g);
    CHECK(g.operatorRecord().homeNetworkKey == rows[1].key);
    tapB(g);                               // back in, the claimed one says so
    CHECK(g.cfgScreen() == CfgScreen::HomeNet && says(g, "HOME", Pal::ACCENT));
}

// A pending queue full of networks the player never walked off must not hide the one they are
// standing in front of.
void test_crew_picker_unaffected_by_saturated_reward_queue() {
    Game g{StartMode::Hatched};
    for (int i = 0; i < kPendingNetworkQueueCap; ++i) {
        const uint8_t m[6] = {0x02, 0x03, 0x04, 0x05,
                              static_cast<uint8_t>(i >> 8), static_cast<uint8_t>(i)};
        g.registerNetwork(m, "BACKLOG");
    }
    // full, nothing resolved
    CHECK(g.airwaves().networks().pendingCount() == kPendingNetworkQueueCap);

    const uint8_t home[6] = {0x10, 0x20, 0x30, 0x40, 0x50, 0x60};
    g.registerNetwork(home, "HOME_WIFI");

    CrewNetRow rows[kNetVisibleCap];
    const int n = g.crewNetworkRows(rows, kNetVisibleCap);
    bool offered = false;
    for (int i = 0; i < n; ++i)
        if (std::strcmp(rows[i].name, "HOME_WIFI") == 0) offered = true;
    CHECK(offered);
}

// The snapshot is a freshness window, not a lifetime list: a network the radio stops
// hearing ages out of the picker on its own, and is offered again when it comes back.
void test_crew_picker_drops_networks_out_of_range() {
    Game g{StartMode::Hatched};
    uint32_t t = 1000;
    g.tick(t);
    const uint8_t ap[6] = {0x11, 0x22, 0x33, 0x44, 0x55, 0x66};
    g.registerNetwork(ap, "NEIGHBOUR");
    CrewNetRow rows[kNetVisibleCap];
    CHECK(g.crewNetworkRows(rows, kNetVisibleCap) == 1);

    g.tick(t += kNetVisibleFreshMs + 1);                    // stopped hearing it
    CHECK(g.crewNetworkRows(rows, kNetVisibleCap) == 0);

    g.registerNetwork(ap, "NEIGHBOUR");                     // back in range
    CHECK(g.crewNetworkRows(rows, kNetVisibleCap) == 1);
}

// Build a wire frame for `hello`, the way another device's beacon would arrive.
static size_t makePeerFrame(const PeerHello& hello, uint8_t* frame) {
    return encodePeerHello(hello, frame, kPeerHelloSize);
}

// A beacon repeats about once a second for as long as two devices sit next to each
// other, so the roster's tally would be meaningless if every frame counted. Only
// the ARRIVAL edge is a meeting: a peer that keeps beaconing stays one encounter,
// and only aging out of the snapshot and coming back counts as meeting them again.
void test_register_peer_counts_encounters_not_frames() {
    Game g{StartMode::Hatched};
    uint32_t t = 0;
    const uint8_t mac[6] = {0x02, 0x11, 0x22, 0x33, 0x44, 0x55};

    PeerHello hello;
    std::strncpy(hello.tag, "GHOSTBYTE", sizeof(hello.tag) - 1);
    std::strncpy(hello.petName, "Paypup", sizeof(hello.petName) - 1);
    hello.stage = static_cast<uint8_t>(Stage::Process);
    uint8_t frame[kPeerHelloSize];
    CHECK(makePeerFrame(hello, frame) == kPeerHelloSize);

    CHECK(g.registerPeer(mac, frame, kPeerHelloSize));      // true == a new operator
    CHECK(liveKeys(g, nullptr, 0) == 1);
    PeerLedger::Entry e;
    CHECK(g.airwaves().roster().lookup(packPeerKey(mac), &e));
    CHECK(e.timesMet == 1);

    // Ten more beacons across the encounter: still one meeting, still one row.
    for (int i = 0; i < 10; ++i) {
        g.tick(t += 1000);
        CHECK(!g.registerPeer(mac, frame, kPeerHelloSize));  // false == already known
    }
    CHECK(g.airwaves().roster().lookup(packPeerKey(mac), &e));
    CHECK(e.timesMet == 1);                                  // ...one encounter
    CHECK(g.airwaves().roster().size() == 1);

    // They walk away: the snapshot ages them out, so the room is empty again.
    g.tick(t += kPeerVisibleFreshMs + 1);
    CHECK(liveKeys(g, nullptr, 0) == 0);

    // ...and come back later. THAT is meeting them a second time.
    CHECK(!g.registerPeer(mac, frame, kPeerHelloSize));      // known, but a new meeting
    CHECK(g.airwaves().roster().lookup(packPeerKey(mac), &e));
    CHECK(e.timesMet == 2);
    CHECK(liveKeys(g, nullptr, 0) == 1);
}

// Anything in range can transmit, so a frame that doesn't decode is background
// noise rather than an error: dropped without touching the snapshot or the roster.
void test_register_peer_ignores_foreign_traffic() {
    Game g{StartMode::Hatched};
    const uint8_t mac[6] = {0x02, 0x11, 0x22, 0x33, 0x44, 0x55};

    uint8_t junk[kPeerHelloSize] = {0};
    CHECK(!g.registerPeer(mac, junk, kPeerHelloSize));      // right length, wrong magic
    CHECK(liveKeys(g, nullptr, 0) == 0);
    CHECK(g.airwaves().roster().size() == 0);

    PeerHello hello;
    std::strncpy(hello.tag, "REAL", sizeof(hello.tag) - 1);
    uint8_t frame[kPeerHelloSize];
    makePeerFrame(hello, frame);
    CHECK(!g.registerPeer(mac, frame, kPeerHelloSize - 2)); // truncated
    CHECK(!g.registerPeer(nullptr, frame, kPeerHelloSize));
    CHECK(g.airwaves().roster().size() == 0);

    CHECK(g.registerPeer(mac, frame, kPeerHelloSize));      // a real one still lands
    CHECK(g.airwaves().roster().size() == 1);
}

// An operator in range appears ONCE, from the fresh snapshot, and not again from the roster's older
// copy.
void test_peer_rows_live_first_and_deduped() {
    Game g{StartMode::Hatched};
    uint32_t t = 0;

    // Someone met before, not here now.
    PeerHello old;
    std::strncpy(old.tag, "ABSENT", sizeof(old.tag) - 1);
    std::strncpy(old.petName, "Pingcub", sizeof(old.petName) - 1);
    g.meetPeer(0xAAAAAAAAAAAAull, old);

    // Someone met then too, whose pet has evolved by the time they are back in range.
    const uint8_t mac[6] = {0x02, 0, 0, 0, 0, 0x01};
    PeerHello then;
    std::strncpy(then.tag, "PRESENT", sizeof(then.tag) - 1);
    std::strncpy(then.petName, "Paypup", sizeof(then.petName) - 1);
    then.stage = static_cast<uint8_t>(Stage::Process);
    g.meetPeer(packPeerKey(mac), then);
    g.tick(t += kPeerVisibleFreshMs + 1000);            // both walk out of range

    PeerHello now;
    std::strncpy(now.tag, "PRESENT", sizeof(now.tag) - 1);
    std::strncpy(now.petName, "Malbear", sizeof(now.petName) - 1);
    now.stage = static_cast<uint8_t>(Stage::Script);
    uint8_t frame[kPeerHelloSize];
    makePeerFrame(now, frame);
    g.tick(t += 1000);
    g.registerPeer(mac, frame, kPeerHelloSize);

    PeerRow rows[8];
    const int n = g.peerRows(rows, 8);
    CHECK(n == 2);                                       // two operators, not three
    CHECK(rows[0].live);                                 // the live one leads
    CHECK(std::strcmp(rows[0].tag, "PRESENT") == 0);
    // ...and reads from the fresh beacon, not the roster's last-meeting copy.
    CHECK(std::strcmp(rows[0].petName, "Malbear") == 0);
    CHECK(rows[0].stage == static_cast<uint8_t>(Stage::Script));
    CHECK(!rows[1].live);
    CHECK(std::strcmp(rows[1].tag, "ABSENT") == 0);
}

// PEERS stays readable in grayscale. Whether an operator is here now is carried by a WORD (LIVE)
// against a count (x2), so the two rows differ in lit pixels with the hue thrown away.
void test_peers_screen_grayscale_live_vs_remembered() {
    Game g{StartMode::Hatched};
    uint32_t t = 0;
    const uint8_t mac[6] = {0x02, 0, 0, 0, 0, 0x01};

    PeerHello hello;
    std::strncpy(hello.tag, "GHOSTBYTE", sizeof(hello.tag) - 1);
    std::strncpy(hello.petName, "Malbear", sizeof(hello.petName) - 1);
    std::strncpy(hello.crewName, "Deniers of Service", sizeof(hello.crewName) - 1);
    hello.stage = static_cast<uint8_t>(Stage::Script);
    hello.rank = 4;
    uint8_t frame[kPeerHelloSize];
    encodePeerHello(hello, frame, sizeof(frame));

    while (g.nav() != Game::Nav::Idle) tapC(g);
    g.onButton({Button::A, true, true});                  // A+C -> hacker face
    g.onButton(press(Button::A));
    while (hackerCarouselSlots()[g.cursor()].id != HackerSlotId::Peers)
        g.onButton(press(Button::A));
    g.onButton(press(Button::B));                         // enter PEERS

    g.tick(t += 1000);
    g.registerPeer(mac, frame, kPeerHelloSize);
    Framebuffer live(kActiveW, kActiveH);
    g.render(live);
    // The row itself reads without colour at all: tag, pet and crew are lit glyphs.
    CHECK(anyLitGray(live, 0, 46, kActiveW, 110));

    // Same operator, no longer in range: the roster row survives, the LIVE tag
    // must not. Compare the right-hand state column between the two renders.
    g.tick(t += kPeerVisibleFreshMs + 1);
    CHECK(liveKeys(g, nullptr, 0) == 0);
    Framebuffer remembered(kActiveW, kActiveH);
    g.render(remembered);
    CHECK(anyLitGray(remembered, 0, 46, kActiveW, 110));   // still listed

    int diff = 0;
    for (int y = 46; y < 70; ++y)
        for (int x = kActiveW - 60; x < kActiveW; ++x)
            if (luminance(live.get(x, y)) != luminance(remembered.get(x, y))) ++diff;
    CHECK(diff > 0);   // LIVE vs. the meeting count differ in LUMINANCE, not just hue
}

// Opening PEERS arms the LINK radio on its own (two people holding devices
// together shouldn't wait on a duty cycle), and closing it hands the radio back.
// LINK stays independent of the AUDIT ladder in both directions: announcing is a
// separate consent from listening, so neither toggle may imply the other.
void test_peers_screen_raises_link_without_touching_config() {
    Game g{StartMode::Hatched};
    CHECK(g.settingsRecord().link == LinkMode::Off && !g.linkWanted());  // CFG default: LINK off

    while (g.nav() != Game::Nav::Idle) tapC(g);
    g.onButton({Button::A, true, true});                  // A+C -> hacker face
    g.onButton(press(Button::A));
    while (hackerCarouselSlots()[g.cursor()].id != HackerSlotId::Peers)
        g.onButton(press(Button::A));
    CHECK(!g.linkWanted());                               // still just the carousel
    g.onButton(press(Button::B));                         // enter PEERS

    CHECK(g.hackerPageUp(HackerSlotId::Peers));
    CHECK(g.linkWanted());                                // the screen wants the radio
    CHECK(g.settingsRecord().link == LinkMode::Off);  // ...but the opt-in is untouched
    CHECK(!g.radioScanWanted());                          // ...and the audit scan is NOT
    CHECK(g.settingsRecord().audit == AuditMode::Off);   //     dragged along with it

    tapC(g);                         // leave PEERS
    CHECK(!g.linkWanted());                               // config-dictated mode restored

    // The reverse, too: arming the audit scan must never start announcing.
    g.setAuditMode(AuditMode::Scan);
    CHECK(g.radioScanWanted());
    CHECK(!g.linkWanted());
}

// A home network's name is as long as whoever owns the network made it. The row still says what
// it is, and the name opens on its first letter.
void test_a_long_home_network_name_keeps_its_row() {
    const auto names = [](HackerSlotId page, Pal label) {
        Game g{StartMode::Hatched};
        g.setHomeNetwork(0x001122334455ull, "THIRTY-TWO LETTERS OF WI-FI NAME");
        enterHackerSlot(g, page);
        return beside(rendered(g), "HOME NET", label, "THIRTY-TWO", Pal::INK);
    };
    CHECK(names(HackerSlotId::Crew, Pal::INK));
    CHECK(names(HackerSlotId::Profile, Pal::INK_DIM));
}

// What CREW says about where the player stands: the step that comes first, the side and the
// crew they belong to, and a verb that is offered only when it will do something.
void test_crew_screen_says_where_you_stand() {
    Game g{StartMode::Hatched};
    enterHackerSlot(g, HackerSlotId::Crew);
    CHECK(says(g, "SET A HOME NET FIRST", Pal::WARN) && says(g, "NOT SET", Pal::WARN));
    tapA(g);                                              // RED
    tapB(g);
    tapB(g);                                              // its first crew
    CHECK(says(g, "NEEDS A HOME NET", Pal::WARN) && !hints(g, "B ENLIST", Pal::INK));

    g.setHomeNetwork(0x001122334455ull, "HOME_AP");
    CHECK(hints(g, "B ENLIST  C BACK", Pal::INK));
    CHECK(!says(g, "NEEDS A HOME NET", Pal::WARN));
    tapB(g);
    CHECK(hints(g, "B LEAVE  C BACK", Pal::INK));
    tapC(g);
    CHECK(says(g, "JOINED", Pal::ACCENT));
    tapA(g);                                              // off the first row, then out
    tapC(g);

    // YOURS is on the side joined, and on that side alone.
    CHECK(kCrews[g.operatorRecord().crewIndex].team == CrewTeam::Red);
    Framebuffer hub(kActiveW, kActiveH);
    g.render(hub);
    CHECK(finds(hub, "YOURS", teamColor(CrewTeam::Red)));
    CHECK(!finds(hub, "YOURS", teamColor(CrewTeam::Blue)));
    tapB(g);                                              // a side reopens on its first crew
    tapB(g);
    CHECK(hints(g, "B LEAVE  C BACK", Pal::INK));
}

// A side longer than its page: every crew on it can be brought into view.
void test_crew_side_scrolls_to_its_last_crew() {
    const int n = crewTeamCount(CrewTeam::Blue);
    CHECK(n > 3);
    Game g{StartMode::Hatched};
    enterHackerSlot(g, HackerSlotId::Crew);
    tapA(g);
    tapA(g);
    tapB(g);
    const char* const motto = kCrews[crewByTeam(CrewTeam::Blue, n - 1)].tagline;
    const char* const first = kCrews[crewByTeam(CrewTeam::Blue, 0)].displayName;
    tapA(g);
    CHECK(says(g, first, Pal::INK) && !says(g, motto, Pal::INK_DIM));
    for (int i = 0; i < n - 2; ++i) tapA(g);
    CHECK(says(g, motto, Pal::INK_DIM) && !says(g, first, Pal::INK));
}

// A PEERS row in words: here now or how often met, the rank, and a stand-in for each thing
// the other device did not say. A list longer than the page follows the cursor.
void test_peers_rows_say_what_is_known() {
    uint32_t t = 0;
    Game g{StartMode::Hatched};
    enterHackerSlot(g, HackerSlotId::Peers);
    g.tick(t += 1000);
    const auto hear = [&](uint8_t id, const char* tag) {
        const uint8_t mac[6] = {0x02, 0, 0, 0, 2, id};
        PeerHello h;
        std::snprintf(h.tag, sizeof(h.tag), "%s", tag);
        h.rank = 7;
        uint8_t frame[kPeerHelloSize];
        encodePeerHello(h, frame, sizeof(frame));
        g.registerPeer(mac, frame, kPeerHelloSize);
    };
    hear(1, "");
    CHECK(says(g, "UNKNOWN OP", Pal::INK) && says(g, "NO PET", Pal::INK_DIM));
    CHECK(says(g, "NO CREW", Pal::INK_DIM) && says(g, "R7", Pal::INK_DIM));
    CHECK(says(g, "LIVE", Pal::ACCENT));
    g.tick(t += kPeerVisibleFreshMs + 1);
    CHECK(!says(g, "LIVE", Pal::ACCENT) && says(g, "x1", Pal::INK_DIM));

    for (uint8_t i = 2; i <= 4; ++i) hear(i, "SOMEBODY");
    CHECK(!says(g, "UNKNOWN OP", Pal::INK) && !says(g, "UNKNOWN OP", Pal::INK_DIM));
    CHECK(focused(g, "SOMEBODY"));
    for (int i = 0; i < 3; ++i) tapA(g);                  // the one met before is last
    CHECK(focused(g, "UNKNOWN OP"));

    PeerRow row;
    row.crewName = "DENIERS";
    row.team = CrewTeam::Red;
    CHECK(finds(drawn([&](Framebuffer& f) { drawPeerBlock(f, row, 40, RowFocus::Resting); }),
                row.crewName, teamColor(row.team)));

    CHECK(!says(g, "AMBIENT NEEDS AUDIT SCAN", Pal::WARN));
    g.setLinkMode(LinkMode::On);
    CHECK(says(g, "AMBIENT NEEDS AUDIT SCAN", Pal::WARN));
}

// LINK preempts an armed capture (RadioArbiter), so LINK and PEERS read the same with one
// armed as without. The AP is what keeps them off the air, and they say so.
void test_link_lists_are_blocked_by_the_ap_alone() {
    const auto frame = [](HackerSlotId slot, bool capture, bool ap) {
        Game g{StartMode::Hatched};
        g.setAuditMode(capture ? AuditMode::ScanCapture : AuditMode::Off);
        g.setApEnabled(ap);
        while (g.nav() != Game::Nav::Idle) tapC(g);
        g.onButton({Button::A, true, true});              // A+C -> hacker face
        g.onButton(press(Button::A));
        while (hackerCarouselSlots()[g.cursor()].id != slot) g.onButton(press(Button::A));
        g.onButton(press(Button::B));
        CHECK(g.linkWanted() && g.airwaves().capture().armed() == capture);
        Framebuffer fb(kActiveW, kActiveH);
        g.render(fb);
        return std::vector<Rgb565>(fb.data(), fb.data() + kActiveW * kActiveH);
    };
    for (HackerSlotId slot : {HackerSlotId::Link, HackerSlotId::Peers}) {
        const auto clear = frame(slot, false, false);
        CHECK(frame(slot, true, false) == clear);
        CHECK(frame(slot, false, true) != clear);
    }
}

// Opening the CREW screen arms the passive scan on its own so the picker has live
// results, and closing it hands the radio straight back to the config-dictated mode:
// without ever touching the persisted CFG opt-in, and without arming capture.
void test_crew_screen_raises_scan_without_touching_config() {
    Game g{StartMode::Hatched};
    CHECK(!g.radioScanWanted());   // CFG default: AUDIT off

    while (g.nav() != Game::Nav::Idle) tapC(g);
    g.onButton({Button::A, true, true});                  // A+C -> hacker face
    g.onButton(press(Button::A));
    while (hackerCarouselSlots()[g.cursor()].id != HackerSlotId::Crew)
        g.onButton(press(Button::A));
    CHECK(!g.radioScanWanted());                          // still just the carousel
    g.onButton(press(Button::B));                         // enter CREW

    CHECK(g.radioScanWanted());                           // the screen wants the radio
    CHECK(g.settingsRecord().audit == AuditMode::Off);   // ...but the opt-in is untouched

    tapC(g);                         // leave CREW
    CHECK(!g.radioScanWanted());                          // config-dictated mode restored

    // With AUDIT already on, the screen changes nothing: it only ever raises.
    g.setAuditMode(AuditMode::Scan);
    CHECK(g.radioScanWanted());
    g.onButton(press(Button::B));
    CHECK(g.radioScanWanted() && g.settingsRecord().audit != AuditMode::Off);
    tapC(g);
    CHECK(g.radioScanWanted() && g.settingsRecord().audit != AuditMode::Off);
}

// The CREW screen outlives the menu's 5s budget, since holding it open is what arms the scan and a
// sweep takes longer than that. It still collapses on kRadioScreenDefocusMs.
void test_crew_screen_outlives_the_menu_idle_timer() {
    Game g{StartMode::Hatched};
    uint32_t t = 0;
    while (g.nav() != Game::Nav::Idle) tapC(g);
    g.onButton({Button::A, true, true});                  // A+C -> hacker face
    g.onButton(press(Button::A));
    while (hackerCarouselSlots()[g.cursor()].id != HackerSlotId::Crew)
        g.onButton(press(Button::A));
    g.onButton(press(Button::B));                         // enter CREW
    CHECK(g.hackerPageUp(HackerSlotId::Crew) && g.radioScanWanted());

    // Well past the point any other submenu would have collapsed, with no input.
    for (int i = 0; i < 8; ++i) g.tick(t += kAutoDefocusMs);
    CHECK(g.hackerPageUp(HackerSlotId::Crew));                            // still open
    CHECK(g.radioScanWanted());                           // ...so the radio stays armed

    // But not forever: the longer budget still expires.
    g.tick(t += kRadioScreenDefocusMs);
    CHECK(!g.hackerPageUp(HackerSlotId::Crew));
    CHECK(!g.radioScanWanted());                          // radio handed back on collapse
}

// CFG's LINK MODE chooses the home network itself: RESPONSIVE with none asks for one, and is
// switched on by the choice and not by backing out. HOME NET changes it later.
void test_link_mode_picks_its_own_home_network() {
    const uint8_t ap[6] = {0x00, 0x11, 0x22, 0x33, 0x44, 0x55};
    Game g{StartMode::Hatched};
    g.tick(1000);
    enterCfgTarget(g, CfgScreen::Link);
    g.onButton(press(Button::A));                         // RESPONSIVE
    CHECK(!g.radioScanWanted());
    g.onButton(press(Button::B));
    CHECK(g.cfgScreen() == CfgScreen::HomeNet && g.settingsRecord().link == LinkMode::Off);
    CHECK(g.radioScanWanted() && g.radioScreenOpen());
    uint32_t t = 1000;
    for (int i = 0; i < 8; ++i) g.tick(t += kAutoDefocusMs);
    CHECK(g.cfgScreen() == CfgScreen::HomeNet && g.radioScanWanted());   // outlives a sweep

    g.onButton(press(Button::B));                         // nothing in range yet
    CHECK(g.cfgScreen() == CfgScreen::HomeNet);
    tapC(g);
    CHECK(g.cfgScreen() == CfgScreen::Link && g.settingsRecord().link == LinkMode::Off);

    g.onButton(press(Button::B));
    g.registerNetwork(ap, "HOME_AP");
    g.onButton(press(Button::B));
    CHECK(g.cfgScreen() == CfgScreen::Link && g.settingsRecord().link == LinkMode::Responsive);
    CHECK(std::strcmp(g.operatorRecord().homeNetworkName, "HOME_AP") == 0);

    g.onButton(press(Button::A));                         // ON
    g.onButton(press(Button::A));                         // HOME NET
    g.onButton(press(Button::B));
    CHECK(g.cfgScreen() == CfgScreen::HomeNet);
    g.onButton(press(Button::B));
    CHECK(g.settingsRecord().link == LinkMode::Responsive);          // the mode is left alone
    CHECK(g.cfgScreen() == CfgScreen::Link);
}

// The picker opens on its first row however it was left.
void test_home_net_picker_opens_at_the_top() {
    const uint8_t a[6] = {2, 0, 0, 0, 0, 1}, b[6] = {2, 0, 0, 0, 0, 2};
    Game g{StartMode::Hatched};
    g.tick(1000);
    enterCfgTarget(g, CfgScreen::Link);
    for (int i = 0; i < 3; ++i) g.onButton(press(Button::A));   // HOME NET
    tapB(g);
    g.registerNetwork(a, "ONE");
    g.registerNetwork(b, "TWO");
    CHECK(g.cfgScreen() == CfgScreen::HomeNet && says(g, "ONE", Pal::INK));
    const Framebuffer top = rendered(g);
    g.onButton(press(Button::A));
    CHECK(!sameFrame(rendered(g), top));
    tapC(g);
    tapB(g);
    CHECK(g.cfgScreen() == CfgScreen::HomeNet && sameFrame(rendered(g), top));
}

// OFF and ON need no network, so with none stored they are taken as picked.
void test_link_modes_without_a_home_network() {
    for (const auto& [presses, want] : {std::pair{0, LinkMode::Off}, {2, LinkMode::On}}) {
        Game g{StartMode::Hatched};
        enterCfgTarget(g, CfgScreen::Link);
        for (int i = 0; i < presses; ++i) g.onButton(press(Button::A));
        tapB(g);
        CHECK(g.cfgScreen() == CfgScreen::Radio && g.settingsRecord().link == want);
    }
}

// The RADIO rows and the LINK page read the live settings, and LINK names the network it guards.
void test_radio_pages_read_the_live_settings() {
    Game g{StartMode::Hatched};
    enterCfgTarget(g, CfgScreen::Link);
    CHECK(says(g, "PICK ONE", Pal::WARN) && !says(g, "SCAN OFF: MEETS ON PEERS", Pal::WARN));
    g.setHomeNetwork(0x0102030405ull, "A NETWORK WITH A LONG NAME");
    g.setLinkMode(LinkMode::On);
    CHECK(!says(g, "PICK ONE", Pal::WARN) && says(g, "SCAN OFF: MEETS ON PEERS", Pal::WARN));

    // Its name scrolls while its row is under the cursor.
    for (int i = 0; i < 3; ++i) g.onButton(press(Button::A));
    const Framebuffer still = rendered(g);
    bool moved = false;
    uint32_t t = 0;
    for (int i = 0; i < 40; ++i) {
        g.tick(t += kHeartbeatMs);
        moved |= !sameFrame(rendered(g), still);
    }
    CHECK(moved);

    tapC(g);
    g.setRadioOwner(RadioOwner::Link);
    CHECK(g.cfgScreen() == CfgScreen::Radio);
    CHECK(says(g, fmt("ON AIR: %s", radioOwnerName(RadioOwner::Link)).c_str(), Pal::ACCENT));
    CHECK(beside(rendered(g), "LINK", Pal::INK, "ON", Pal::INK));
}

// With a network to guard, a pick on the LINK page is the choice.
void test_link_page_sets_the_mode_it_shows() {
    for (int row = 0; row < 3; ++row) {
        const LinkMode want[] = {LinkMode::Off, LinkMode::Responsive, LinkMode::On};
        Game g{StartMode::Hatched};
        g.setHomeNetwork(0x0102030405ull, "LAN");
        g.setLinkMode(want[(row + 1) % 3]);
        enterCfgTarget(g, CfgScreen::Link);              // opens on the mode in force
        const int rows = 4;                              // the three modes, then HOME NET
        for (int i = (row + 1) % 3; i % rows != row; ++i) g.onButton(press(Button::A));
        g.onButton(press(Button::B));
        CHECK(g.settingsRecord().link == want[row]);
    }
}

// PEERS outlives the menu's 5s budget: two devices only discover each other while BOTH radios are
// up. The device keeps the panel awake off the same answer (radioScreenOpen).
void test_peers_screen_outlives_the_menu_idle_timer() {
    Game g{StartMode::Hatched};
    uint32_t t = 0;
    while (g.nav() != Game::Nav::Idle) tapC(g);
    g.onButton({Button::A, true, true});                  // A+C -> hacker face
    g.onButton(press(Button::A));
    while (hackerCarouselSlots()[g.cursor()].id != HackerSlotId::Peers)
        g.onButton(press(Button::A));
    g.onButton(press(Button::B));                         // enter PEERS
    CHECK(g.hackerPageUp(HackerSlotId::Peers) && g.linkWanted());
    CHECK(g.radioScreenOpen());                           // ...and holds the panel awake

    // Well past the point any other submenu would have collapsed, with no input.
    // This is the case that bit on hardware: reading a peer's row takes longer than
    // five seconds.
    for (int i = 0; i < 8; ++i) g.tick(t += kAutoDefocusMs);
    CHECK(g.hackerPageUp(HackerSlotId::Peers));                           // still open
    CHECK(g.linkWanted());                                // ...so the radio stays armed

    // But not forever: the longer budget still expires and hands the radio back.
    g.tick(t += kRadioScreenDefocusMs);
    CHECK(!g.hackerPageUp(HackerSlotId::Peers));
    CHECK(!g.linkWanted());
    CHECK(!g.radioScreenOpen());                          // panel sleep resumes too
}

// PROTECTION RACKET (Shakedown Artists): while it is ticking, every hit the holder LANDS
// hands kCrewRakePct of its own final damage straight back as Health, and the clock is
// the holder's OWN turns, not the opponent's, which is what separates it from the
// death-save sharing the same counter.
void test_crew_rake_returns_a_cut_of_every_hit() {
    ContentRegistry r = ContentRegistry::embedded();
    // The player swings often and the enemy is a wall, so the turns that pass are the
    // player's own and the fight cannot end underneath the measurement.
    Combatant p = mkCombatant(r, "P", 100, 100, {"quick_jab"});
    Combatant e = mkCombatant(r, "E", 5000, 1, {"quick_jab"});
    Combat cb;
    cb.begin(p, e, {Combat::Stakes::Safe, 42, Combat::Opener::BySpeed,
             /*carryPlayerHealth=*/40, /*exploitUses=*/1});
    CHECK(cb.player().health == 40);

    cb.openPicker({}, CrewExploit{"PROTECTION RACKET", CrewExploitKind::LeechOnHit, 3});
    while (cb.picker().bandAt(cb.picker().bandPick()) != ExploitBand::Crew)
        cb.picker().next();
    cb.picker().enterBand();
    cb.commitPick();
    CHECK(cb.player().crewExploit.turns == 3);       // turn-metered, not charge-metered
    CHECK(cb.player().crewExploit.count() == 3);     // ...so the readout counts turns

    // One swing: the cut is of the damage that actually landed, so the two move together
    // rather than by a flat number.
    const int hp0 = cb.player().health;
    int guard = 0;
    while (cb.lastDamage() <= 0 && guard++ < 200) cb.step();
    const int dealt = cb.lastDamage();
    CHECK(dealt > 0);
    const int expected = dealt * kCrewRakePct / 100;
    CHECK(cb.player().health == hp0 + (expected > 0 ? expected : 1));

    // The clock burns on the HOLDER's turns. Three of them and the arrangement is over,
    // whatever the opponent was doing in between.
    while (cb.player().crewExploit.turns > 0 && guard++ < 400) cb.step();
    CHECK(!cb.player().crewExploit.ticking(CrewExploitKind::LeechOnHit));
    const int hpEnd = cb.player().health;
    for (int i = 0; i < 6 && guard++ < 600; ++i) cb.step();
    CHECK(cb.player().health <= hpEnd);              // spent: no hit pays again

    // The cut never overheals.
    cb.begin(p, e, {Combat::Stakes::Safe, 42, Combat::Opener::BySpeed, /*carryPlayerHealth=*/-1, 1});
    cb.openPicker({}, CrewExploit{"PROTECTION RACKET", CrewExploitKind::LeechOnHit, 3});
    while (cb.picker().bandAt(cb.picker().bandPick()) != ExploitBand::Crew)
        cb.picker().next();
    cb.picker().enterBand();
    cb.commitPick();
    guard = 0;
    while (cb.player().crewExploit.turns > 0 && guard++ < 400) cb.step();
    CHECK(cb.player().health <= cb.player().maxHealth);
}

// FAILOVER (Hot Spares): a charge runs the CAST a second time, not the turn. The swing
// and the rolls hanging off it repeat; the turn-start ticks the turn already paid for do
// not, so holding a spare never costs the holder its own DoT twice.
void test_crew_failover_repeats_the_cast_not_the_turn() {
    ContentRegistry r = ContentRegistry::embedded();
    Combatant p = mkCombatant(r, "P", 100, 100, {"quick_jab"});
    Combatant e = mkCombatant(r, "E", 5000, 1, {"quick_jab"});

    // The same fight and seed, run twice: once plain, once holding a spare. The second
    // run's first turn must take exactly two casts' worth out of the enemy.
    Combat plain;
    plain.begin(p, e, {Combat::Stakes::Safe, 42, Combat::Opener::BySpeed, -1, 1});
    int guard = 0;
    while (plain.lastDamage() <= 0 && guard++ < 200) plain.step();
    const int oneCast = plain.enemy().maxHealth - plain.enemy().health;
    CHECK(oneCast > 0);

    Combat spared;
    spared.begin(p, e, {Combat::Stakes::Safe, 42, Combat::Opener::BySpeed, -1, 1});
    spared.openPicker({}, CrewExploit{"FAILOVER", CrewExploitKind::SpareFailover, 2});
    while (spared.picker().bandAt(spared.picker().bandPick()) != ExploitBand::Crew)
        spared.picker().next();
    spared.picker().enterBand();
    spared.commitPick();
    CHECK(spared.player().crewExploit.charges == 2);   // charge-metered: two spares
    guard = 0;
    while (spared.lastDamage() <= 0 && guard++ < 200) spared.step();
    CHECK(spared.enemy().maxHealth - spared.enemy().health == oneCast * 2);
    CHECK(spared.player().crewExploit.charges == 1);   // one cast, one charge

    // The second spare goes on the next cast, and then the crew is out.
    guard = 0;
    while (spared.player().crewExploit.charges > 0 && guard++ < 400) spared.step();
    CHECK(spared.player().crewExploit.charges == 0);
    const int spentAt = spared.enemy().health;
    guard = 0;
    while (spared.lastDamage() <= 0 && guard++ < 200) spared.step();
    // Past the charges the turn is worth one cast again, so the fight resumes the plain
    // fight's arithmetic rather than staying doubled.
    CHECK(spentAt - spared.enemy().health <= oneCast);
}

// A turn that never CAST leaves the spare unspent: there was no swing for it to stand in
// for. A stun is the reachable version of that, and the charge must still be there when
// the fighter comes round.
void test_crew_failover_survives_a_turn_with_no_cast() {
    ContentRegistry r = ContentRegistry::embedded();
    Combatant p = mkCombatant(r, "P", 100, 100, {"quick_jab"});
    p.lockedTurnsLeft = 1;                       // stunned before it can swing
    Combatant e = mkCombatant(r, "E", 5000, 1, {"quick_jab"});
    Combat cb;
    cb.begin(p, e, {Combat::Stakes::Safe, 42, Combat::Opener::BySpeed, -1, 1});
    cb.openPicker({}, CrewExploit{"FAILOVER", CrewExploitKind::SpareFailover, 2});
    while (cb.picker().bandAt(cb.picker().bandPick()) != ExploitBand::Crew)
        cb.picker().next();
    cb.picker().enterBand();
    cb.commitPick();
    CHECK(cb.player().crewExploit.charges == 2);
    // The stun burns the turn and resolveTurn returns before any cast. Nothing was
    // duplicated, so nothing was spent: the spare is still in the bag afterwards.
    cb.step();
    CHECK(cb.player().lockedTurnsLeft == 0);     // the turn was spent on the lock
    CHECK(cb.player().crewExploit.charges == 2);
}

// --- The operator PROFILE's own layout budget ----------------------------------

// Every line of PROFILE is content that grows. A value too wide for its line costs the LABEL its
// letters, which no frame reports, so the budget is stated here: a label/value ROW leaves the label
// kActiveW - 3*kMargin - valueWidth, and an identity LINE runs the full width between the margins.
void test_operator_profile_rows_pack() {
    constexpr int kPairRoom = kActiveW - 3 * kMargin;   // label + value, gap included
    constexpr int kLineRoom = kActiveW - 2 * kMargin;   // one line, margin to margin
    auto pairFits = [&](const char* label, const char* value) {
        return textWidth(label) + textWidth(value) <= kPairRoom;
    };

    // RANK carries the widest value on the screen: "R{n} {title}". Swept over every
    // named tier, over the ranks between them, and past the end of the ladder: the
    // rank is unbounded and the title caps, so the worst case is somewhere in the
    // middle rather than at either end.
    char rankVal[24];
    auto rankRow = [&](int rank) {
        std::snprintf(rankVal, sizeof(rankVal), "R%d %s", rank, hackerRankTitle(rank));
        return pairFits("RANK", rankVal);
    };
    for (int rank = 0; rank <= 200; ++rank) CHECK(rankRow(rank));
    for (int t = 0; t < hackerRankTierCount(); ++t) CHECK(rankRow(hackerRankTierUnlock(t)));
    CHECK(rankRow(9999));

    // The same row on SYSTEM INFO, which packs differently: the value starts at a fixed
    // column instead of yielding, so its room is what is left of the line from there.
    constexpr int kInfoValX = kMargin + 48;             // cfg_screen's infoLine
    for (int t = 0; t < hackerRankTierCount(); ++t) {
        std::snprintf(rankVal, sizeof(rankVal), "R%d %s", hackerRankTierUnlock(t),
                      hackerRankTitle(hackerRankTierUnlock(t)));
        CHECK(textWidth(rankVal) <= kActiveW - kMargin - kInfoValX);
    }

    // The counted rows. Their values are numbers, so the ceiling is how many digits a
    // lifetime tally can reach rather than any string in a table.
    CHECK(pairFits("NETS", "999999"));
    CHECK(pairFits("SHAKES", "999999"));
    CHECK(pairFits("SPECIES", "999"));
    CHECK(pairFits("QUEUED", "999/999"));
    CHECK(pairFits("BANDWIDTH", "999/999"));

    // The identity lines: crew and Title each own a line, because the widest pair of
    // them does not share one. Each still has to fit the line it was given.
    char titleTag[24];
    for (int i = 0; i < kCrewCount; ++i) CHECK(textWidth(kCrews[i].displayName) <= kLineRoom);
    for (int s = 0; s < kExplSectors; ++s) {
        std::snprintf(titleTag, sizeof(titleTag), "* %s", sectorTitle(s));
        CHECK(textWidth(titleTag) <= kLineRoom);
    }
    CHECK(textWidth("* NO TITLE") <= kLineRoom);
}

// The radio's inbox keeps frames in order, gives up its oldest when it overflows, and
// refuses what it could not hold whole.
void test_frame_inbox_keeps_the_newest() {
    FrameInbox<4, 3> in;
    FrameInbox<4, 3>::Frame f;
    const uint8_t mac[6] = {1, 2, 3, 4, 5, 6};
    CHECK(!in.take(&f));
    const uint8_t big[5] = {0};
    in.push(mac, big, sizeof(big));
    CHECK(!in.take(&f));
    for (uint8_t i = 1; i <= 5; ++i) in.push(mac, &i, 1);
    for (uint8_t want = 3; want <= 5; ++want) {
        CHECK(in.take(&f));
        CHECK(f.len == 1 && f.buf[0] == want && f.mac[5] == 6);
    }
    CHECK(!in.take(&f));
}

// The stalest network is the one evicted, on either side of the clock wrapping.
void test_network_sightings_evict_across_a_clock_wrap() {
    NetworkSightings s;
    const uint32_t before = 0xFFFFFFFFu - 1000;
    for (int i = 0; i < kNetVisibleCap; ++i)
        s.noteInRange(i + 1, "n", i == 0 ? 50u : before);   // the first was just heard
    s.noteInRange(999, "new", 60);
    const NetworkSightings::Sighting* seen[kNetVisibleCap];
    const int n = s.inRange(seen, kNetVisibleCap, 60);
    bool first = false;
    for (int i = 0; i < n; ++i) first |= seen[i]->key == 1;
    CHECK(first);
}

// The same for operators: the one gone longest makes room, and whoever is here stays.
void test_peer_sightings_evict_the_one_gone_longest() {
    PeerSightings s;
    uint32_t t = 0xFFFFFFFFu - 50;                            // the clock wraps part-way
    for (int i = 0; i < kPeerVisibleCap; ++i) s.note(i + 1, PeerHello{}, t + i);
    t += kPeerVisibleCap;
    CHECK(s.inRangeCount(t) == kPeerVisibleCap);
    CHECK(!s.note(1, PeerHello{}, t));                        // heard again, not met again
    CHECK(s.note(999, PeerHello{}, t));
    CHECK(s.find(1, t) && !s.find(2, t) && s.find(3, t) && s.find(999, t));
    CHECK(s.inRangeCount(t) == kPeerVisibleCap);

    t += kPeerVisibleFreshMs + 1;
    CHECK(s.inRangeCount(t) == 0 && !s.find(1, t));
    CHECK(s.note(1, PeerHello{}, t) && s.inRangeCount(t) == 1);   // back again
}

// A dry walk is counted until something is found.
void test_a_find_ends_the_dry_streak() {
    NetworkSightings s;
    NetworkSightings::Sighting got;
    CHECK(!s.popPending(&got) && !s.popPending(&got) && s.emptyStreak() == 2);
    s.queue(1, "HOME");
    CHECK(s.popPending(&got) && s.emptyStreak() == 0);
}

// The sleep between RESPONSIVE listens ends in time for the next one.
void test_link_watch_says_when_it_listens_next() {
    LinkWatch w;
    CHECK(w.msUntilListen(5) == UINT32_MAX);
    uint32_t t = 0xFFFFFFFFu - 100;                           // the clock wraps part-way
    w.tick(t);
    CHECK(w.listening() && w.msUntilListen(t) == 0);
    w.tick(t + kLinkWatchListenMs);
    CHECK(!w.listening());
    CHECK(w.msUntilListen(t + kLinkWatchListenMs) == kLinkWatchPeriodMs - kLinkWatchListenMs);
    CHECK(w.msUntilListen(t + kLinkWatchPeriodMs) == 0);

    w.notePlay(t += kLinkWatchListenMs);
    w.tick(t + kLinkWatchAwakeMs - 1);
    CHECK(w.awake());
    w.tick(t + kLinkWatchAwakeMs);
    CHECK(!w.awake());
}

// What the radio knows stands on its own: a network goes from heard, to owed, to known, and
// an operator is met once per arrival.
void test_airwaves_remembers_what_it_hears() {
    Airwaves air;
    const uint8_t ap[6] = {1, 2, 3, 4, 5, 6};
    NetworkHeard heard = air.hearNetwork(ap, "HOME", 1000);
    CHECK(heard.arrived && heard.queued);
    heard = air.hearNetwork(ap, "HOME", 2000);
    CHECK(!heard.arrived && !heard.queued);

    CrewNetRow nets[2];
    CHECK(air.networkRows(nets, 2, 2000) == 1 && nets[0].count == 0);   // no walk has met it
    NetworkFound found = air.takeNextNetwork();
    CHECK(found.kind == NetDiscovery::New && std::strcmp(found.network.name, "HOME") == 0);
    CHECK(air.networkRows(nets, 2, 2000) == 1 && nets[0].count == 1);
    CHECK(air.takeNextNetwork().kind == NetDiscovery::None);
    air.hearNetwork(ap, "HOME", 3000);
    CHECK(air.takeNextNetwork().kind == NetDiscovery::HomeTurf);        // the only one it knows

    const uint8_t hidden[6] = {1, 2, 3, 0xAB, 0xCD, 0xEF};
    air.hearNetwork(hidden, "", 3000);
    CHECK(std::strcmp(air.takeNextNetwork().network.name, "NET-ABCDEF") == 0);

    PeerHello hello;
    std::strcpy(hello.tag, "NEO");
    CHECK(air.meetPeer(7, hello, 1000));
    CHECK(!air.meetPeer(7, hello, 1000 + 2 * kPeerVisibleFreshMs));     // met before
    PeerRow rows[3];
    CHECK(air.peerRows(rows, 3, 1000 + 2 * kPeerVisibleFreshMs) == 1);
    CHECK(rows[0].live && rows[0].timesMet == 2);
    CHECK(air.peerRows(rows, 3, 1000 + 4 * kPeerVisibleFreshMs) == 1 && !rows[0].live);

    // More people met than a list holds: the one left off is whoever was met longest ago.
    const uint32_t later = 1000 + 4 * kPeerVisibleFreshMs;
    for (uint64_t key = 8; key <= 10; ++key) air.meetPeer(key, hello, later);
    const uint32_t gone = later + 2 * kPeerVisibleFreshMs;
    CHECK(air.peerRows(rows, 3, gone) == 3);
    CHECK(rows[0].key == 10 && rows[1].key == 9 && rows[2].key == 8);
    PeerHello junk;
    CHECK(air.hearPeer(ap, reinterpret_cast<const uint8_t*>("junk"), 4, 0, &junk) ==
          PeerHeard::NotAPeer);
}

// --- Gate: the hacker face and PROFILE print the operator's own record ---
void test_operator_screens_print_the_record() {
    Game g{StartMode::Hatched, "paypup"};
    Operator& op = g.liveOperator();
    enterHackerSlot(g, HackerSlotId::Profile);
    CHECK(says(g, "NO CREW", Pal::INK_DIM) && says(g, "NO TITLE", Pal::INK_DIM));
    CHECK(says(g, "NOT SET", Pal::INK_DIM));

    // A different number in every tally, so a row printing its neighbour's shows.
    op.hackerRank = 7;
    op.networksSeen = 431;
    op.cant.handshakesSeen = 29;
    op.cant.shakesSpent = 12;
    op.lifetimeSteps = 8642;
    op.world.titlesUnlocked = 1;
    op.world.equippedTitle = 0;
    g.setHomeNetwork(0x001122334455ull, "HOME_AP");
    CHECK(g.joinCrew(0));
    const uint8_t seen[3][6] = {{2, 1}, {2, 2}, {2, 3}};
    for (const auto& mac : seen) CHECK(g.registerNetwork(mac, "N"));
    const std::string rank = fmt("%d %s", 7, hackerRankTitle(7));
    CHECK(says(g, ("R" + rank).c_str(), Pal::ACCENT) && says(g, "431", Pal::INK));
    CHECK(says(g, "17/29", Pal::INK) && says(g, "8642", Pal::INK) && says(g, "HOME_AP", Pal::INK));
    CHECK(says(g, fmt("3/%d", kPendingNetworkQueueCap).c_str(), Pal::INK));
    CHECK(says(g, kCrews[0].displayName, Pal::INK) && says(g, g.equippedTitleName(), Pal::ACCENT));
    CHECK(says(g, fmt("%d/%d", g.bandwidth(), g.rig().bandwidthMax()).c_str(), Pal::INK));

    // The whole Cant lights up.
    const std::string whole = fmt("%d/%d", kCantSigils, kCantSigils);
    op.cant.sigils = static_cast<decltype(op.cant.sigils)>((1u << kCantSigils) - 1);
    CHECK(says(g, whole.c_str(), Pal::ACCENT));

    tapC(g);
    CHECK(says(g, ("RANK " + rank).c_str(), Pal::INK) && says(g, "NETS 431", Pal::INK_DIM));
    CHECK(says(g, "SHAKES 29", Pal::INK_DIM));
    CHECK(says(g, kCrews[0].displayName, Pal::INK) && says(g, g.equippedTitleName(), Pal::ACCENT));
    CHECK(says(g, fmt("QUEUED 3/%d", kPendingNetworkQueueCap).c_str(), Pal::INK_DIM));

    // A full queue pushes sightings out unrewarded, so both screens warn.
    for (int i = 3; i < kPendingNetworkQueueCap; ++i) {
        const uint8_t mac[6] = {4, 0, 0, 0, static_cast<uint8_t>(i >> 8), static_cast<uint8_t>(i)};
        g.registerNetwork(mac, "N");
    }
    const std::string full = fmt("%d/%d", kPendingNetworkQueueCap, kPendingNetworkQueueCap);
    CHECK(says(g, ("QUEUED " + full).c_str(), Pal::WARN));
    tapB(g);
    CHECK(says(g, full.c_str(), Pal::WARN));
}

// --- Gate: the hacker face warns of a low pack until it is on charge ---
void test_hacker_face_battery_words() {
    const auto face = [](int percent, bool charging, const char* words, Pal ink) {
        Game g{StartMode::Hatched, "paypup"};
        PowerStatus p;
        p.present = true;
        p.percent = percent;
        p.charging = charging;
        g.setPowerStatus(p);
        enterHackerSlot(g, HackerSlotId::Profile);
        tapC(g);
        return says(g, words, ink);
    };
    CHECK(face(80, false, "80%", Pal::INK));
    CHECK(face(kBatteryLowPct, false, fmt("%d%%", kBatteryLowPct).c_str(), Pal::HOT));
    CHECK(face(kBatteryLowPct, true, fmt("CHG %d%%", kBatteryLowPct).c_str(), Pal::INK));
}

// Leaving any Hacker slot and coming back opens it at the top, and so does a flip of the face.
void test_a_hacker_slot_reopens_at_the_top() {
    Game g{StartMode::Hatched};
    uint32_t t = 0;
    const auto home = [&] {                              // the icon row lets go when left alone
        for (int i = 0; i < 4 && g.nav() == Game::Nav::Submenu; ++i) tapC(g);
        g.tick(t += kAutoDefocusMs + kHeartbeatMs);
        CHECK(g.nav() == Game::Nav::Idle);
    };
    g.tick(t);
    enterHackerSlot(g, HackerSlotId::Crew);
    g.onButton(press(Button::A));                        // off the Hub's first row
    home();
    g.onButton({Button::A, true, true});                 // back to the pet, on its first slot
    CHECK(g.cursor() == 0);
    enterHackerSlot(g, HackerSlotId::Crew);
    g.onButton(press(Button::B));                        // the first row is the network picker
    CHECK(g.crewScreen().view() == CrewView::Picker);
}

bool inkIn(const Framebuffer& fb, Rgb565 ink, int x0, int y0, int x1, int y1) {
    for (int y = y0; y < y1; ++y)
        for (int x = x0; x < x1; ++x)
            if (fb.get(x, y) == ink) return true;
    return false;
}

// The Hub's card wears your side's badge, ahead of the crew's name.
void test_the_crew_card_wears_its_badge() {
    Game g{StartMode::Hatched};
    g.liveOperator().crewIndex = 0;
    enterHackerSlot(g, HackerSlotId::Crew);
    const Framebuffer fb = rendered(g);
    const Rgb565 side = teamColor(kCrews[0].team);
    int x = 0, y = 0;
    CHECK(finds(fb, crewTeamName(kCrews[0].team), side, &x, &y));
    CHECK(x > kMargin && inkIn(fb, side, 0, y - kLineH, x - 2, y + kLineH));
}

// The roster marks the one crew you are in, beside what each one's Exploit meters.
void test_the_roster_marks_your_own_crew() {
    Game g{StartMode::Hatched};
    g.liveOperator().crewIndex = 0;
    enterHackerSlot(g, HackerSlotId::Crew);
    const Rgb565 joined = palColor(Pal::ACCENT);
    const int side = kCrews[0].team == CrewTeam::Red ? 1 : 2;
    Framebuffer fb(kActiveW, kActiveH);
    for (int row = 1; row <= 2; ++row) {
        g.onButton(press(Button::A));
        g.onButton(press(Button::B));
        g.render(fb);
        CHECK(inkIn(fb, joined, 0, kRowTop, kMargin, 60));   // the cursor, on the first row
        CHECK(hints(fb, "A NEXT  B OPEN  C BACK", Pal::INK));
        int x = 0, y = 0;
        CHECK(finds(fb, "JOINED", joined, &x, &y) == (row == side));
        if (row == side) {
            char tag[16];
            crewExploitLabel(tag, sizeof(tag), kCrews[0].exploit.kind, kCrews[0].exploit.magnitude);
            int tagX = 0, tagY = 0;
            CHECK(finds(fb, tag, palColor(Pal::INK), &tagX, &tagY) && tagY == y);
        }
        tapC(g);
    }
}

// A list left halfway down opens at its top the next time, on every page of the hacker face.
void test_every_hacker_list_opens_at_its_top() {
    for (const HackerSlotId slot : {HackerSlotId::Vault, HackerSlotId::Merge, HackerSlotId::Peers,
                                    HackerSlotId::Link}) {
        Game g{StartMode::Hatched};
        g.liveOperator().bits = 100000;
        g.buyRigUpgrade(kRigRowMergeHub);
        g.inventory().add("decryptogram", 1);
        g.inventory().add("sealed_cache_common", 1);
        g.tick(1000);
        for (uint8_t id : {1, 2}) {
            const uint8_t mac[6] = {0x02, 0, 0, 0, 3, id};
            PeerHello h;
            std::snprintf(h.tag, sizeof(h.tag), "OP_%d", id);
            uint8_t frame[kPeerHelloSize];
            encodePeerHello(h, frame, sizeof(frame));
            g.registerPeer(mac, frame, kPeerHelloSize);
        }
        enterHackerSlot(g, slot);
        const Framebuffer top = rendered(g);
        tapA(g);
        CHECK(regionDiffers(top, rendered(g), 0, 0, kActiveW, kActiveH));
        tapC(g);
        tapB(g);
        CHECK(!regionDiffers(top, rendered(g), 0, 0, kActiveW, kActiveH));
    }
}
