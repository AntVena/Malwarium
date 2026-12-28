// test_creature_lines.cpp: native gates for the creature lines, the Trojan divert and the Clutch Pick.
//
// One slice of the native suite; see test_gates.h for the shared fixtures and
// test_main.cpp for the roster that runs these. A save-vNN gate sits with the
// feature whose field it migrates, not in a migrations pile of its own.
#include "test_gates.h"
#include "core/model/combat_factory.h"

// --- New lines: cat (Ransomware) + frog (Phishing) -------------------------

// The CryptoShell (Ransomware) egg's random hatch pool holds Paypup, Conkittenate
// AND Pingcub: every Process creature on the ransomware line is a
// candidate, so the same egg can hatch any of the three species. None of them is
// deep-dive gated the way Phishlet is, so all three are in the pool from a fresh save.
void test_hatch_pool_ransomware() {
    ContentRegistry r = ContentRegistry::embedded();
    Game g;                                     // fresh save, no achievements
    bool paypup = false, conk = false, pingcub = false;
    for (const CreatureDef* c : r.allCreatures())
        if (c->stage == Stage::Process && c->line &&
            std::strcmp(c->line, "ransomware") == 0) {
            CHECK(g.hatchProcessUnlocked(c));   // ungated: in the pool from the start
            if (std::strcmp(c->id, "paypup") == 0) paypup = true;
            else if (std::strcmp(c->id, "conkittenate") == 0) conk = true;
            else if (std::strcmp(c->id, "pingcub") == 0) pingcub = true;
        }
    CHECK(paypup && conk && pingcub);
}

// Canine chain (Ransomware): Paypup (Process) -> Barkmail (Script) -> a Good/Bad
// Daemon branch (Wire Heir | Extorgi), care-gated like Malbear's pair. Paypup routes
// Paypup has no Daemon pool, so every hop here is read straight off the creature row.
void test_canine_line_evolution_branch() {
    { // Good care (0-2): Paypup -> Barkmail -> Wire Heir.
        Game g{StartMode::Hatched, "paypup"};
        uint32_t t = 0;
        g.forceEvolution(); advanceToReveal(g, t); g.onButton(press(Button::B));
        CHECK(g.pet() && std::strcmp(g.pet()->id, "barkmail") == 0);
        CHECK(g.pet()->stage == Stage::Script);
        CHECK(g.model().careBranch() == CareBranch::Good);
        g.forceEvolution(); advanceToReveal(g, t); g.onButton(press(Button::B));
        CHECK(g.pet() && std::strcmp(g.pet()->id, "wire_heir") == 0);
        CHECK(g.pet()->stage == Stage::Daemon);
    }
    { // Bad care (3-4): Barkmail -> Extorgi (the glass-cannon branch).
        Game g{StartMode::Hatched, "barkmail"};
        g.model().setCareMistakes(3);
        CHECK(g.model().careBranch() == CareBranch::Bad);
        uint32_t t = 0;
        g.forceEvolution(); advanceToReveal(g, t); g.onButton(press(Button::B));
        CHECK(g.pet() && std::strcmp(g.pet()->id, "extorgi") == 0);
        CHECK(g.pet()->stage == Stage::Daemon);
    }
}

// Pingcub is the ursine chain's own head: Malbear and its Daemon pair are reached
// only through it, now that Paypup heads the canine chain instead.
void test_pingcub_rejoins_the_bear_line() {
    ContentRegistry r = ContentRegistry::embedded();
    const CreatureDef* pingcub = r.creature("pingcub");
    CHECK(pingcub);
    CHECK(pingcub->stage == Stage::Process);
    CHECK(r.creatureSprite(*pingcub) == &ASSET_SPR_PET_PINGCUB);   // its own cub art
    Game g{StartMode::Hatched, "pingcub"};
    uint32_t t = 0;
    g.forceEvolution(); advanceToReveal(g, t); g.onButton(press(Button::B));
    CHECK(g.pet() && std::strcmp(g.pet()->id, "malbear") == 0);
    CHECK(g.pet()->stage == Stage::Script);
}

// Cat line (Ransomware): Conkittenate (Process) -> Kalico (Script) -> a Good/Bad
// Daemon branch (Pwnther | Breecheetah), care-gated like Malbear's pair.
void test_cat_line_evolution_branch() {
    { // Good care (0-2): Conkittenate -> Kalico -> Pwnther.
        Game g{StartMode::Hatched, "conkittenate"};
        uint32_t t = 0;
        g.forceEvolution(); advanceToReveal(g, t); g.onButton(press(Button::B));
        CHECK(g.pet() && std::strcmp(g.pet()->id, "kalico") == 0);
        CHECK(g.pet()->stage == Stage::Script);
        CHECK(g.model().careBranch() == CareBranch::Good);
        g.forceEvolution(); advanceToReveal(g, t); g.onButton(press(Button::B));
        CHECK(g.pet() && std::strcmp(g.pet()->id, "pwnther") == 0);
        CHECK(g.pet()->stage == Stage::Daemon);
    }
    { // Bad care (3-4): Kalico -> Breecheetah (the glass-cannon branch).
        Game g{StartMode::Hatched, "kalico"};
        g.model().setCareMistakes(3);
        CHECK(g.model().careBranch() == CareBranch::Bad);
        uint32_t t = 0;
        g.forceEvolution(); advanceToReveal(g, t); g.onButton(press(Button::B));
        CHECK(g.pet() && std::strcmp(g.pet()->id, "breecheetah") == 0);
        CHECK(g.pet()->stage == Stage::Daemon);
    }
}

// Frog line (Phishing) is LINEAR: Tadpoll -> Croaken -> Goliauth, and BOTH care
// branches land on Goliauth (no Good/Bad split).
void test_frog_line_linear() {
    for (int mistakes : {0, 4}) {   // Good and Bad care both -> Goliauth
        Game g{StartMode::Hatched, "tadpoll"};
        g.model().setCareMistakes(mistakes);
        uint32_t t = 0;
        g.forceEvolution(); advanceToReveal(g, t); g.onButton(press(Button::B));
        CHECK(g.pet() && std::strcmp(g.pet()->id, "croaken") == 0);
        CHECK(g.pet()->stage == Stage::Script);
        g.forceEvolution(); advanceToReveal(g, t); g.onButton(press(Button::B));
        CHECK(g.pet() && std::strcmp(g.pet()->id, "goliauth") == 0);
        CHECK(g.pet()->stage == Stage::Daemon);
    }
}

// Anglerfish line (Phishing) is the DEEP-DIVE catch: Phishlet only joins the Phrogspawn
// egg's hatch pool once DEEPWEB_DEPTH_64 (the 2nd DeepWeb-depth milestone) is earned;
// Tadpoll is always in the pool. hatchProcessUnlocked is the granular gate the pool loop
// consults, so assert it directly (an rng-driven full hatch would be flaky on the 50/50).
void test_anglerfish_deepdive_hatch_gate() {
    ContentRegistry r = ContentRegistry::embedded();
    const CreatureDef* phishlet = r.creature("phishlet");
    const CreatureDef* tadpoll  = r.creature("tadpoll");
    CHECK(phishlet && tadpoll);
    CHECK(phishlet->stage == Stage::Process);
    CHECK(std::strcmp(phishlet->line, "phishing") == 0);
    CHECK(r.creatureSprite(*phishlet) == &ASSET_SPR_PET_PHISHLET);  // the anglerfish art
    Game g;                                                 // no achievements yet
    CHECK(!g.hasAchievement(ach::kDeepWebDepth64));
    CHECK(!g.hatchProcessUnlocked(phishlet));               // gated out of the pool
    CHECK(g.hatchProcessUnlocked(tadpoll));                 // always in the pool
    g.unlockAchievement(ach::kDeepWebDepth64);
    CHECK(g.hatchProcessUnlocked(phishlet));                // now a 50/50 pool member
}

// Anglerfish line (Phishing): Phishlet (Process) -> ClickBait (Script) -> a Good/Bad
// Daemon branch (Spamwhale | Baitracuda), care-gated like Kalico's pair.
void test_anglerfish_line_evolution_branch() {
    { // Good care (0-2): Phishlet -> ClickBait -> Spamwhale.
        Game g{StartMode::Hatched, "phishlet"};
        g.seedRng(1);   // no-divert seed: Phishlet keeps the Phishing chain
        uint32_t t = 0;
        g.forceEvolution(); advanceToReveal(g, t); g.onButton(press(Button::B));
        CHECK(g.pet() && std::strcmp(g.pet()->id, "clickbait") == 0);
        CHECK(g.pet()->stage == Stage::Script);
        CHECK(g.model().careBranch() == CareBranch::Good);
        g.forceEvolution(); advanceToReveal(g, t); g.onButton(press(Button::B));
        CHECK(g.pet() && std::strcmp(g.pet()->id, "spamwhale") == 0);
        CHECK(g.pet()->stage == Stage::Daemon);
    }
    { // Bad care (3-4): ClickBait -> Baitracuda (the glass-cannon branch).
        Game g{StartMode::Hatched, "clickbait"};
        g.model().setCareMistakes(3);
        CHECK(g.model().careBranch() == CareBranch::Bad);
        uint32_t t = 0;
        g.forceEvolution(); advanceToReveal(g, t); g.onButton(press(Button::B));
        CHECK(g.pet() && std::strcmp(g.pet()->id, "baitracuda") == 0);
        CHECK(g.pet()->stage == Stage::Daemon);
    }
}

// Trojan family. Content wiring: pierce attacks (armorPiercePct 100), trap defends,
// the two creatures on line "trojan", and Phishlet's cross-line divert hook.
void test_trojan_content() {
    ContentRegistry r = ContentRegistry::embedded();
    for (const char* id : {"backdoor_breach", "payload_puncture", "rootkit_rupture"}) {
        const MoveDef* m = r.move(id);
        CHECK(m && m->kind == MoveDef::Kind::Attack &&
              std::strcmp(m->line, "trojan") == 0 && m->armorPiercePct == 100);
    }
    for (const char* id : {"logic_bomb", "sandbox_snare", "killswitch"}) {
        const MoveDef* m = r.move(id);
        CHECK(m && m->kind == MoveDef::Kind::Defend && m->trapArm > 0 &&
              m->trapEvasionPct > 0 && m->trapReboundPct > 0 && m->trapArmorRot > 0 &&
              m->trapPassiveBonusPct > 0);
    }
    const CreatureDef* kl = r.creature("keyloggerhead");
    const CreatureDef* dae = r.creature("leatherbackdoor");
    CHECK(kl && kl->stage == Stage::Script && std::strcmp(kl->line, "trojan") == 0);
    CHECK(dae && dae->stage == Stage::Daemon && std::strcmp(dae->line, "trojan") == 0);
    const CreatureDef* ph = r.creature("phishlet");
    CHECK(ph && ph->evolvesToTrojanId &&
          std::strcmp(ph->evolvesToTrojanId, "keyloggerhead") == 0);
    // Phishlet's divert replaces a LINEAR hop, so it names one target and no Bad half.
    CHECK(!ph->evolvesToTrojanBadId);
    // Rootgrub's replaces a care BRANCH, so it names both: that pairing is the whole
    // reason evolvesToTrojanBadId exists, and a row with a Bad half but no Good one
    // would silently never divert.
    const CreatureDef* rg = r.creature("rootgrub");
    CHECK(rg && rg->stage == Stage::Script);
    CHECK(rg->evolvesToTrojanId && std::strcmp(rg->evolvesToTrojanId, "coaxeel") == 0);
    CHECK(rg->evolvesToTrojanBadId &&
          std::strcmp(rg->evolvesToTrojanBadId, "usbasilisk") == 0);
    for (const char* id : {"coaxeel", "usbasilisk"}) {
        const CreatureDef* d = r.creature(id);
        CHECK(d && d->stage == Stage::Daemon && std::strcmp(d->line, "trojan") == 0);
        // Both crawl: the divert costs the Worm line its one payoff, which is that both
        // of its real Daemons leave the floor (creatures/trojan/line.h).
        CHECK(d->locomotion == Locomotion::Ground);
    }
}

// The Worm line's divert, which is the SAME hook one boundary later: Rootgrub trades its
// Daemon rather than its Script, and the pair it lands on is care-branched exactly like
// the Shenloop/Threadbore pair it replaced. Guards the two things that would break
// quietly: the stage gate in Game::fireEvolution having been dropped, and the Bad half
// being read from the care budget rather than the divert always taking the Good one.
void test_worm_script_divert_branch() {
    {   // Good care + divert seed: Rootgrub -> Coaxeel, NOT Shenloop.
        Game g{StartMode::Hatched, "rootgrub"};
        CHECK(g.model().careBranch() == CareBranch::Good);
        g.seedRng(13);                                  // rolls < kTrojanDivertPct
        uint32_t t = 0;
        g.forceEvolution(); advanceToReveal(g, t); g.onButton(press(Button::B));
        CHECK(g.pet() && std::strcmp(g.pet()->id, "coaxeel") == 0);
        CHECK(std::strcmp(g.pet()->line, "trojan") == 0);
        CHECK(g.petRecord().moves.owns("backdoor_breach"));      // re-seeded to the Trojan kit
        CHECK(g.hasAchievement(ach::kTrojanUnleashed));
    }
    {   // Bad care + the same divert seed: the branch still resolves off the raise.
        Game g{StartMode::Hatched, "rootgrub"};
        g.model().setCareMistakes(3);
        CHECK(g.model().careBranch() == CareBranch::Bad);
        g.seedRng(13);
        uint32_t t = 0;
        g.forceEvolution(); advanceToReveal(g, t); g.onButton(press(Button::B));
        CHECK(g.pet() && std::strcmp(g.pet()->id, "usbasilisk") == 0);
    }
    {   // No-divert seed: the Worm line's own branch is untouched.
        Game g{StartMode::Hatched, "rootgrub"};
        g.seedRng(1);                                   // rolls >= kTrojanDivertPct
        uint32_t t = 0;
        g.forceEvolution(); advanceToReveal(g, t); g.onButton(press(Button::B));
        CHECK(g.pet() && std::strcmp(g.pet()->id, "shenloop") == 0);
        CHECK(!g.hasAchievement(ach::kTrojanUnleashed));
    }
}

// The cross-line infiltration divert (the headline mechanic): a Phishlet that rolls the
// divert becomes Keyloggerhead (a Trojan) instead of ClickBait. Dropping its Phishing
// moves for the Trojan kit and unlocking the family. Seeded so the roll is deterministic.
void test_trojan_cross_line_divert() {
    {   // divert seed: Phishlet -> Keyloggerhead, loadout re-seeded, family unlocked
        Game g{StartMode::Hatched, "phishlet"};
        CHECK(g.petRecord().moves.owns("smish_hook"));            // starts with Phishing moves
        CHECK(!g.hasAchievement(ach::kTrojanUnleashed));
        g.seedRng(13);                                  // rolls < kTrojanDivertPct
        uint32_t t = 0;
        g.forceEvolution(); advanceToReveal(g, t); g.onButton(press(Button::B));
        CHECK(g.pet() && std::strcmp(g.pet()->id, "keyloggerhead") == 0);
        CHECK(std::strcmp(g.pet()->line, "trojan") == 0);
        CHECK(g.petRecord().moves.owns("backdoor_breach"));      // gained the Trojan kit
        CHECK(!g.petRecord().moves.owns("smish_hook"));          // dropped the Phishing kit
        CHECK(g.hasAchievement(ach::kTrojanUnleashed));
    }
    {   // no-divert seed: the normal Phishing chain is unaffected
        Game g{StartMode::Hatched, "phishlet"};
        g.seedRng(1);                                   // rolls >= kTrojanDivertPct
        uint32_t t = 0;
        g.forceEvolution(); advanceToReveal(g, t); g.onButton(press(Button::B));
        CHECK(g.pet() && std::strcmp(g.pet()->id, "clickbait") == 0);
        CHECK(!g.hasAchievement(ach::kTrojanUnleashed));
    }
}

// Trojan combat: (1) a pierce attack ignores a defended enemy's damage cut; (2) an armed
// trap springs on an incoming hit. Evasion cuts the damage taken, rebound chips the
// attacker, and the trap is consumed; (3) Execution-Override chance gates off-line and
// scales with armed traps.
void test_trojan_combat() {
    ContentRegistry r = ContentRegistry::embedded();

    // (1) Pierce: backdoor_breach (power 16, pierce 100) vs a 100-DEF enemy lands full 16;
    //     packet_storm (power 12, no pierce) lands 6. Player faster -> acts first.
    {
        Combatant e = mkCombatant(r, "E", 100, 1, {"quick_jab"});
        e.defense = 100;                           // half, on the Defence curve
        Combatant pPierce = mkCombatant(r, "P", 100, 20, {"backdoor_breach"});
        Combatant pPlain  = mkCombatant(r, "P", 100, 20, {"packet_storm"});
        Combat a; a.begin(pPierce, e, {Combat::Stakes::Safe, 42}); a.step();
        Combat b; b.begin(pPlain,  e, {Combat::Stakes::Safe, 42}); b.step();
        CHECK(a.enemy().health == 100 - 16);      // pierce ignored the whole rating
        CHECK(b.enemy().health == 100 - 6);        // plain hit was halved
    }

    // (2) Trap trigger. Player NOT on line "trojan" (nullptr) so the Execution-Override
    //     passive can't interfere: the trap mechanic itself is not line-gated. Equal
    //     speed -> strict alternation, player first: step1 arms logic_bomb, step2 the
    //     enemy's packet_storm springs it.
    {
        Combatant p = mkCombatant(r, "P", 100, 10, {"logic_bomb"});
        Combatant e = mkCombatant(r, "E", 100, 10, {"packet_storm"});  // power 12
        Combat cb; cb.begin(p, e, {Combat::Stakes::Safe, 42});
        cb.step();                                 // player arms the trap
        CHECK(cb.player().trojanTrapCount == 1);
        cb.step();                                 // enemy hits -> trap springs
        CHECK(cb.player().trojanTrapCount == 0);   // consumed
        CHECK(cb.player().health == 100 - 9);      // 12 - 20% evasion = 9 taken
        CHECK(cb.enemy().health < 100);            // rebound chipped the attacker
    }

    // (3) Execution-Override chance: 0 off-line; base on-line with no traps; base + the
    //     armed trap bonuses with traps held.
    {
        Combatant nonTrojan = mkCombatant(r, "P", 100, 10, {"quick_jab"});
        Combatant trojan = mkCombatant(r, "P", 100, 10, {"quick_jab"});
        trojan.setLine(r, "trojan");
        Combat cb; cb.begin(nonTrojan, nonTrojan, {Combat::Stakes::Safe, 1});
        CHECK(cb.execOverrideChance(nonTrojan) == 0);
        CHECK(cb.execOverrideChance(trojan) == kExecOverrideBasePct);
        trojan.trojanTraps[trojan.trojanTrapCount++] = r.move("logic_bomb");   // +10
        trojan.trojanTraps[trojan.trojanTrapCount++] = r.move("killswitch");   // +20
        CHECK(cb.execOverrideChance(trojan) ==
              kExecOverrideBasePct + r.move("logic_bomb")->trapPassiveBonusPct +
                  r.move("killswitch")->trapPassiveBonusPct);
    }

    // (4) A hijacked move lands on whoever picked it, and costs them the turn.
    {
        Combatant trojan = mkCombatant(r, "P", 100, 10, {"checksum_guard"});
        trojan.setLine(r, "trojan");
        trojan.mods.arm(ModEffect::ExecOverridePct, 100);
        Combatant e = mkCombatant(r, "E", 100, 10, {"buffer_overflow"});
        Combat cb;
        cb.begin(trojan, e, {Combat::Stakes::Safe, 42, Combat::Opener::Enemy});
        cb.step();
        CHECK(cb.player().health == 100 && cb.enemy().health < 100);
    }
}

// --- Clutch Pick (the Phishing hatch minigame, game_eggpick.cpp) -----------

// Lay a Phishing egg, which drops straight into the Clutch Pick.
static Game phishingEgg() {
    Game g;
    g.unlockAchievement(ach::kDeepWebDepth8);   // unlocks the Phishing line
    g.resetToHatch();
    g.onButton(press(Button::A));               // cycle to Phishing
    g.onButton(press(Button::B));               // lay it
    skipHatchBrief(g);                           // straight onto the board
    return g;
}

// Aim at whichever half actually holds the live egg, every round. Mirrors the cut
// game_eggpick.cpp documents (alternating columns/rows over the 8x4 clutch), so it
// also pins that order: a change to the split axis or count fails here.
static void eggPickPlayPerfect(Game& g) {
    const int col = g.eggPickTargetSlot() % kEggPickCols;
    const int row = g.eggPickTargetSlot() / kEggPickCols;
    int c0 = 0, cw = kEggPickCols, r0 = 0, rh = kEggPickRows;
    for (int i = 0; i < kEggPickRounds; ++i) {
        bool second;
        if (i % 2 == 0) { cw /= 2; second = col >= c0 + cw; if (second) c0 += cw; }
        else            { rh /= 2; second = row >= r0 + rh; if (second) r0 += rh; }
        g.onButton(press(second ? Button::C : Button::A));   // aim
        g.onButton(press(Button::B));                        // commit the half
    }
}

// A clean run halves what's left of the incubation clock as the reveal goes up, and the
// reveal waits for B.
void test_eggpick_win_halves_incubation() {
    Game g = phishingEgg();
    CHECK(g.inEggPick());
    CHECK(g.eggPickRound() == 0 && !g.eggPickResolved());
    CHECK(g.petRecord().bootHatchRemainMs == kBootHatchMs);
    eggPickPlayPerfect(g);
    CHECK(g.eggPickRound() == kEggPickRounds);
    CHECK(g.eggPickResolved() && g.eggPickWon());
    CHECK(g.petRecord().bootHatchRemainMs == kBootHatchMs / 2);
    g.onButton(press(Button::B));
    CHECK(g.nav() == Game::Nav::Idle);
    CHECK(g.petRecord().bootHatchRemainMs == kBootHatchMs / 2);
    CHECK(g.petRecord().inEggPhase());                          // still an egg, just a faster one
}

// Picking the wrong half loses the egg for good: the run resolves on THAT turn rather
// than playing out the rounds it has left, and the incubation clock is left at full
// length.
void test_eggpick_miss_keeps_full_incubation() {
    Game g = phishingEgg();
    const int col = g.eggPickTargetSlot() % kEggPickCols;
    const bool correct = col >= kEggPickCols / 2;
    g.onButton(press(correct ? Button::A : Button::C));   // aim at the half it ISN'T in
    g.onButton(press(Button::B));
    CHECK(!g.eggPickTargetInSpan());                      // already lost
    CHECK(g.eggPickResolved() && !g.eggPickWon());         // and the run knows it, now
    CHECK(g.eggPickRound() == 1);                          // resolved on the turn it lost it
    g.onButton(press(Button::B));
    CHECK(g.nav() == Game::Nav::Idle);
    CHECK(g.petRecord().bootHatchRemainMs == kBootHatchMs);         // no bonus, no penalty
}

// Cut down to one egg, a raft has one winning run for each egg on it, and that run ends
// on the egg: nothing beside the span counts as in it.
void test_egg_pick_has_one_winning_run_per_egg() {
    for (int egg = 0; egg < kEggPickCols * kEggPickRows; ++egg) {
        int wins = 0;
        for (int run = 0; run < 1 << kEggPickMaxRounds; ++run) {
            EggPick p = EggPick::started(egg, kEggPickMaxRounds);
            while (!p.resolved) {
                p.aim((run >> p.round) & 1 ? EggHalf::Second : EggHalf::First);
                p.commit();
            }
            if (!p.won) continue;
            ++wins;
            CHECK(p.colSpan == 1 && p.rowSpan == 1);
            CHECK(p.row * kEggPickCols + p.col == egg);
        }
        CHECK(wins == 1);
    }
}

// The pick's rules, off any screen: the first cut halves the columns and the next the
// rows, aiming at the half already aimed at is no change, a cut that loses the live egg
// resolves on that turn, and a dismissed reveal leaves no pick behind.
void test_eggpick_rules_live_on_the_run() {
    EggPick p = EggPick::started(/*target=*/5, /*rounds=*/1);
    CHECK(p.rounds == 1 && p.colSpan == kEggPickCols && p.rowSpan == kEggPickRows);
    CHECK(p.targetInSpan() && p.splitsColumns());
    CHECK(!p.aim(EggHalf::First) && p.aim(EggHalf::Second));          // the A half is where it starts
    p.commit();                                   // keep columns 4..7: slot 5 is column 5
    CHECK(p.col == 4 && p.colSpan == kEggPickCols / 2 && p.rowSpan == kEggPickRows);
    CHECK(p.resolved && p.won && !p.aim(EggHalf::First));  // the one round, survived

    EggPick q = EggPick::started(5, kEggPickRounds);
    q.commit();                                   // keeps columns 0..3: the egg is gone
    CHECK(q.resolved && !q.won && q.round == 1);

    EggPick r = EggPick::started(0, kEggPickRounds);
    r.commit();
    CHECK(!r.resolved && !r.splitsColumns());     // round two cuts the rows
    r.commit();
    CHECK(r.rowSpan == kEggPickRows / 2 && !r.resolved);

    Game g = phishingEgg();
    eggPickPlayPerfect(g);
    CHECK(g.eggPickResolved());
    g.onButton(press(Button::B));
    CHECK(!g.eggPickResolved() && g.eggPickRound() == 0 && !g.eggPickTargetInSpan());
}

// A and C AIM here rather than step/cancel: C can't back out of the modal, and
// re-aiming before B is free.
void test_eggpick_aim_is_not_cancel() {
    Game g = phishingEgg();
    tapC(g);
    CHECK(g.inEggPick() && g.eggPickRound() == 0);   // C aimed, it didn't exit or commit
    g.onButton(press(Button::A));
    CHECK(g.inEggPick() && g.eggPickRound() == 0);
    g.onButton(press(Button::B));
    CHECK(g.eggPickRound() == 1);                    // only B advances a round
}

// The live egg never hides in a wrapped cell: the odd-row shift puts the last cell of
// those rows half off each edge of the clutch, which has no honest left/right answer.
void test_eggpick_target_never_wraps() {
    for (uint32_t seed = 1; seed <= 64; ++seed) {
        Game g;
        g.unlockAchievement(ach::kDeepWebDepth8);
        g.seedRng(seed);
        g.resetToHatch();
        g.onButton(press(Button::A));
        g.onButton(press(Button::B));
        const int slot = g.eggPickTargetSlot();
        const int col = slot % kEggPickCols, row = slot / kEggPickCols;
        CHECK(!(row % 2 == 1 && col == kEggPickCols - 1));
    }
}

// Take a laid Phishing egg through its Clutch Pick and back out to idle.
static void settleEggPick(Game& g) {
    for (int i = 0; i < kEggPickRounds; ++i) {
        g.onButton(press(Button::A));
        g.onButton(press(Button::B));
    }
    g.onButton(press(Button::B));                 // dismiss the reveal -> idle
}

// A settled Phishing egg has nothing left to play: its hatch game was the Clutch Pick,
// already spent at lay-time, and the shell is not crackable until the home stretch. So
// idle's B does nothing at all through the middle of the clock.
void test_eggpick_line_has_nothing_mid_clock() {
    Game g = phishingEgg();
    settleEggPick(g);
    uint32_t t = 0;
    g.tick(t += 1000);
    g.tick(t += kBootHatchMs / 2);                // halfway down the clock
    CHECK(!g.hatchRevealReady());                     // nothing is advertised out here
    g.onButton(press(Button::B));
    CHECK(g.nav() == Game::Nav::Idle);
    CHECK(g.petRecord().inEggPhase());                        // still incubating
}

// A network heard in the last minute of an incubation cuts the clock to nothing, and the
// egg hatches on the next tick rather than being left as neither egg nor pet.
void test_a_network_heard_at_the_end_still_hatches_the_egg() {
    Game g = phishingEgg();
    settleEggPick(g);
    uint32_t t = 0;
    g.tick(t += 1000);
    g.tick(t += g.petRecord().bootHatchRemainMs - kBootHatchNetworkAccelMs / 2);
    const uint8_t ap[6] = {2, 4, 6, 8, 10, 12};
    g.registerNetwork(ap, "NEW");
    CHECK(g.petRecord().bootHatchRemainMs == 0);
    CHECK(g.petRecord().inEggPhase());                        // an egg until it hatches
    g.tick(t += 1000);
    CHECK(g.petRecord().hatched());
    CHECK(g.pet()->stage == Stage::Process);
}

// The home stretch of ANY incubation is crackable on demand: in the last kHatchRevealMs
// the Exploit chord plays the shell's full hatch one-shot and hatches off the end, so a
// line with no decrypt still gets to SHOW its animation. Non-interactive throughout.
void test_hatch_reveal_plays_the_animation() {
    Game g = phishingEgg();
    settleEggPick(g);
    uint32_t t = 0;
    g.tick(t += 1000);
    g.tick(t += kBootHatchMs / 2);
    CHECK(!g.hatchRevealReady());                     // still short of the reveal window
    g.onButton(chordAC());
    CHECK(g.nav() == Game::Nav::Idle);            // the chord is inert out here
    // Run the clock into the last kHatchRevealMs, stopping short of the auto-hatch.
    g.tick(t += g.petRecord().bootHatchRemainMs - kHatchRevealMs / 2);
    CHECK(g.hatchRevealReady());
    g.onButton(chordAC());
    CHECK(g.nav() == Game::Nav::ModalHatchReveal);
    CHECK(g.hatchRevealFrame() == 0);             // opens on the shell's first frame

    // A frame per heartbeat, and every button inert while it runs.
    g.tick(t += kHeartbeatMs);
    CHECK(g.hatchRevealFrame() == 1);
    g.onButton(press(Button::B));
    tapC(g);
    CHECK(g.nav() == Game::Nav::ModalHatchReveal);   // nothing skips it
    const int frames = 8;                            // SPR_PET_EGG_PHISH_HATCH
    for (int i = 0; i < frames + kHatchRevealHoldBeats; ++i) g.tick(t += kHeartbeatMs);
    CHECK(g.hatchRevealFrame() == frames - 1);       // held the last frame, didn't run off
    CHECK(g.nav() == Game::Nav::Idle);               // ...then hatched itself
    CHECK(g.pet() && g.pet()->stage == Stage::Process);
    CHECK(!g.petRecord().inEggPhase());
}

// The reveal is every line's now, the Ransomware one included: its DISK DECRYPTION board
// was spent at lay-time like everyone else's, so the home stretch belongs to the chord.
void test_hatch_reveal_covers_the_decryption_line() {
    Game g;
    pickFirstEggLine(g);
    uint32_t t = 0;
    g.tick(t += 1000);
    g.tick(t += kBootHatchMs - kHatchRevealMs / 2);   // deep in the reveal window
    CHECK(g.hatchRevealReady());
    g.onButton(chordAC());
    CHECK(g.nav() == Game::Nav::ModalHatchReveal);
}

// Grayscale gate. The aim rides on SHAPE first (a bar down the aimed half's outer
// edge, which moves to the other edge when the aim flips) backed by a luminance step
// between the aimed, still-in-play, and eliminated cells. None of it is carried by hue.
void test_eggpick_grayscale() {
    Framebuffer fb(kActiveW, kActiveH);
    auto meanLum = [&](int x0, int x1, int y0, int y1) {
        float sum = 0.0f;
        for (int y = y0; y < y1; ++y)
            for (int x = x0; x < x1; ++x) sum += luminance(fb.get(x, y));
        return sum / static_cast<float>((x1 - x0) * (y1 - y0));
    };
    // The panel is centred and drawn at x2: 224x112 spanning y 56..168.
    const int top = 62, bot = 160;

    {   // Round 1 cuts columns and opens aimed LEFT: the bar sits on the left edge.
        Game g = phishingEgg();
        g.render(fb);
        CHECK(hasDarkInk(fb, 0, 0, kActiveW, 40));          // title + round counter
        CHECK(meanLum(0, 4, top, bot) > meanLum(kActiveW - 4, kActiveW, top, bot));
    }
    {   // C flips the aim: the bar moves to the right edge instead.
        Game g = phishingEgg();
        tapC(g);
        g.render(fb);
        CHECK(meanLum(kActiveW - 4, kActiveW, top, bot) > meanLum(0, 4, top, bot));
    }
    {   // Committing round 1 halves the columns, so the surviving crop is strictly
        // narrower than the full raft and recentres on it: the panel's own outer edge,
        // which round 1 still covered in backdrop art, is now bare background rather
        // than a decoy. A stand-in for "eliminated cells aren't drawn at all" that
        // doesn't hardcode the crop's own zoom/centring arithmetic.
        Game g = phishingEgg();
        g.onButton(press(Button::B));
        g.render(fb);
        const float centre = meanLum(kActiveW / 2 - 4, kActiveW / 2 + 4, top, bot);
        const float edge = meanLum(0, 4, top, bot);
        CHECK(centre > edge);
    }
}

// The MIRROR gate on the Metamorphic egg line. Asserted at its two joints rather than
// by playing a duel: what can silently break here is the RULE (which opponent counts as
// a mirror) and the LINK from the achievement to the line, and neither needs a fight to
// exercise. A fresh save auto-hatches Ransomware, so the pet's own id is the mirror and
// any other id is not.
void test_mirror_gates_metamorphic_line() {
    Game g;
    CHECK(g.pet() != nullptr);
    CHECK(!g.hasAchievement(ach::kHashCollision));

    auto offers = [](Game& game, const char* id) {
        for (const EggLineDef* l : game.availableEggLines())
            if (l->id && std::strcmp(l->id, id) == 0) return true;
        return false;
    };
    CHECK(!offers(g, "metamorphic"));           // gated: absent from line-select

    g.noteMirrorMatch("cryptoshell_not_a_real_id");
    CHECK(!g.hasAchievement(ach::kHashCollision));   // a DIFFERENT species is not a mirror
    g.noteMirrorMatch(nullptr);                      // and an absent opponent is not one
    CHECK(!g.hasAchievement(ach::kHashCollision));

    g.noteMirrorMatch(g.pet()->id);                  // the pet's own species IS
    CHECK(g.hasAchievement(ach::kHashCollision));
    CHECK(offers(g, "metamorphic"));                 // ...and that puts the line on offer

    // The line it gates lays the egg this session drew, through the ordinary row.
    for (const EggLineDef* l : g.availableEggLines())
        if (l->id && std::strcmp(l->id, "metamorphic") == 0)
            CHECK(std::strcmp(l->eggCreatureId, "polystaria") == 0);
}

// The hatch line-select: the Phishing line is gated behind the first
// DeepWeb-depth milestone (DEEPWEB_DEPTH_8), so a fresh save offers only Ransomware
// and line-select auto-skips. Once depth 8 is earned, a fresh hatch presents
// the choice; A cycles, B lays the chosen line's egg. Choosing Phishing lays
// Phrogspawn -> hatches to Tadpoll (Phishing).
void test_line_select_phishing_egg() {
    Game g;                                     // FreshHatch: only Ransomware unlocked
    CHECK(!g.inLineSelect());                   // one line -> auto-skip, egg laid
    CHECK(g.pet() && std::strcmp(g.pet()->line, "ransomware") == 0);
    g.unlockAchievement(ach::kDeepWebDepth8);   // unlocks Phishing
    g.resetToHatch();                           // re-hatch: now two lines -> the modal
    CHECK(g.inLineSelect());
    CHECK(g.pet() == nullptr);                  // empty save while choosing
    CHECK(g.lineSelectScreen().row() == 0);              // Ransomware first
    tapC(g);               // C disabled -> still choosing
    CHECK(g.inLineSelect());
    g.onButton(press(Button::A));               // cycle to Phishing (row 1)
    CHECK(g.lineSelectScreen().row() == 1);
    g.onButton(press(Button::B));               // select -> lay the Phrogspawn egg
    CHECK(g.pet() && std::strcmp(g.pet()->id, "phrogspawn") == 0);
    CHECK(g.petRecord().inEggPhase() && std::strcmp(g.pet()->line, "phishing") == 0);
    CHECK(g.inEggPick());                       // the Phishing line opens its Clutch Pick
    eggPickPlayPerfect(g);
    g.onButton(press(Button::B));               // dismiss the reveal -> the egg at idle
    CHECK(g.nav() == Game::Nav::Idle);
    uint32_t t = 0; g.tick(t += 1000); g.tick(t += kBootHatchMs + kHeartbeatMs);
    CHECK(g.pet() && g.pet()->stage == Stage::Process);       // hatched
    CHECK(std::strcmp(g.pet()->id, "tadpoll") == 0);          // only unlocked phishing Process (Phishlet gates on depth-64)
}

// Line grayscale gate: the line-select modal reads without colour (title ink +
// the ">" cursor glyph marking the highlighted line).
void test_line_select_grayscale() {
    Game g;
    g.unlockAchievement(ach::kDeepWebDepth8);   // unlock Phishing -> a real choice
    g.resetToHatch();                                          // re-hatch into the modal
    CHECK(g.inLineSelect());
    Framebuffer fb(kActiveW, kActiveH);
    g.render(fb);
    CHECK(hasDarkInk(fb, 0, 40, kActiveW, 120));   // title / rows carry ink
}

// Frog line-move access (moveAllowedForLine): a Phishing pet can learn a phishing
// move (spoof_bubble); a Ransomware pet cannot; a generic move is open to both.
void test_frog_line_move_access() {
    ContentRegistry r = ContentRegistry::embedded();
    const CreatureDef* frog = r.creature("croaken");      // phishing Script
    const CreatureDef* cat = r.creature("kalico");        // ransomware Script
    const MoveDef* phish = r.move("spoof_bubble");        // phishing line move
    const MoveDef* generic = r.move("packet_storm");      // generic move
    CHECK(frog && cat && phish && generic);
    CHECK(moveAllowedForLine(*phish, frog->line));        // frog: yes
    CHECK(!moveAllowedForLine(*phish, cat->line));        // ransomware: no
    CHECK(moveAllowedForLine(*generic, frog->line));      // generic: anyone
    CHECK(moveAllowedForLine(*generic, cat->line));
}

// An update is offered on a strict > against the packed version code, so the
// packing has to keep MAJOR.MINOR.PATCH ordered across every rollover, and a
// code that failed to parse must never look newer than what's running.
void test_firmware_version_ordering() {
    const auto newerThanThis = [](uint32_t code) {
        UpdateArtifact a;
        a.code = code;
        return artifactIsNewer(a, kFirmwareVersionCode);
    };
    CHECK(!newerThanThis(kFirmwareVersionCode));      // the same build
    CHECK(!newerThanThis(kFirmwareVersionCode - 1));  // an older one
    CHECK(newerThanThis(kFirmwareVersionCode + 1));   // a newer one

    // A missing/unparseable manifest version lands here as 0. Offering an
    // update on that would flash an arbitrary image over a working device.
    CHECK(!newerThanThis(0));

    // Fields don't overlap: a maxed patch never outranks a minor bump, and a
    // maxed minor never outranks a major one.
    CHECK(packVersion(0, 1, 999) < packVersion(0, 2, 0));
    CHECK(packVersion(0, 999, 999) < packVersion(1, 0, 0));
    CHECK(packVersion(0, 99, 999) < packVersion(0, 100, 0));   // past the old ceiling

    // MINOR was two digits (MAJOR * 100000) before it filled. For every 0.x version the
    // two packings agree, so a device already in the field compares its own code
    // against a widened manifest and still sees every later build as newer.
    for (uint32_t minor = 0; minor < 100; minor += 7)
        for (uint32_t patch : {0u, 1u, 999u})
            CHECK(packVersion(0, minor, patch) == 0 * 100000u + minor * 1000u + patch);
    CHECK(packVersion(0, 100, 0) > 0 * 100000u + 99 * 1000u + 999);
}

// A clip names a row and a column count on the creature's OWN sheet, and nothing at
// draw time re-checks that the row exists: drawSpriteUpscaled indexes it. So the gate
// is here, across the whole roster rather than the cat line alone: a sheet re-cut to
// fewer rows, or a clip row typed one too high, reads off the end of the pixel array
// and lands as garbage on the panel rather than as a build failure.
void test_creature_clips_fit_their_sheets() {
    ContentRegistry r = ContentRegistry::embedded();
    int declared = 0;
    for (const CreatureDef* c : r.allCreatures()) {
        const SpriteData* s = r.creatureSprite(*c);
        CHECK(s);
        for (const AnimClip& clip : c->clips) {
            if (!clip.name) continue;                  // unused slot
            ++declared;
            CHECK(clip.row >= 0 && clip.row < s->rows);
            CHECK(clip.frames > 0 && clip.frames <= s->frames);
            CHECK(clip.holdBeats > 0);
            // frameAt must stay inside the declared columns for any beat, including the
            // wrap: holdBeats slows a clip without walking off the end of it.
            for (int beat = 0; beat < clip.frames * clip.holdBeats * 3; ++beat)
                CHECK(clip.frameAt(beat) >= 0 && clip.frameAt(beat) < clip.frames);
        }
    }
    CHECK(declared > 0);                               // the roster does author clips
}

// Kalico spends a row per pose, and the two screens that pose it look the clips up BY
// NAME (drawHabitat's walk/idle; fightPose's hurt/attack). Renaming a row here without
// renaming its caller leaves a silent fallback to idle rather than a failure, so the
// names are pinned. Conkittenate is the other shape: one row, all of it idle.
void test_cat_line_clip_wiring() {
    ContentRegistry r = ContentRegistry::embedded();
    const CreatureDef* kalico = r.creature("kalico");
    CHECK(kalico);
    for (const char* name : {"idle", "walk", "attack", "hurt"}) {
        const AnimClip* c = kalico->clip(name);
        CHECK(c);
        CHECK(c->frames == 8);
    }
    // One pose per row, no two sharing: the reason this sheet costs four rows.
    CHECK(kalico->clip("idle")->row == 0);
    CHECK(kalico->clip("walk")->row == 1);
    CHECK(kalico->clip("attack")->row == 2);
    CHECK(kalico->clip("hurt")->row == 3);

    const CreatureDef* conk = r.creature("conkittenate");
    CHECK(conk);
    CHECK(conk->clip("idle") && conk->clip("idle")->frames == 8);
    CHECK(!conk->clip("walk"));      // one row: the habitat falls back to idle
    CHECK(!conk->clip("attack"));    // ...and the fight to its breathe loop
}

// The fight poses a sprite off the creature it is fighting AS, so the builder has to
// carry the row through. An enemy built from a sprite-named spec has no creature at
// all, which is what makes the pose lookup optional rather than a null deref.
void test_combatant_carries_its_creature() {
    ContentRegistry r = ContentRegistry::embedded();
    const CreatureDef* kalico = r.creature("kalico");
    CHECK(kalico);
    MoveLoadout ml;
    ModSlots mods;
    Combatant p = makePlayerCombatant(r, *kalico, ml, mods);
    CHECK(p.creature == kalico);                  // the registry's row, not a copy
    CHECK(p.creature->clip("attack"));
}

// The walk clip is gated on the wander actually moving the anchor, so "travelling" has
// to go false the beat the trip lands, otherwise a parked creature keeps walking on
// the spot for the whole rest period.
void test_wander_travelling_tracks_the_trip() {
    IdleWander w;
    CHECK(!w.travelling());                       // fresh: on the anchor, no target
    bool moved = false;
    for (int i = 0; i < 200; ++i) {
        w.step(Locomotion::Walk);
        if (w.travelling()) moved = true;
        // Whenever it says it is travelling, the next step must actually move it.
        if (w.travelling()) {
            const int x = w.offsetX(), y = w.offsetY();
            w.step(Locomotion::Walk);
            CHECK(w.offsetX() != x || w.offsetY() != y);
        }
    }
    CHECK(moved);                                 // it does leave the anchor
    w.park();
    CHECK(!w.travelling());                       // parked is never walking
}

// Each act shows its own authored row. Kalico authors all four; Conkittenate authors only
// idle, which is what makes the fallbacks load-bearing rather than theoretical.
void test_fight_pose_per_act() {
    ContentRegistry r = ContentRegistry::embedded();
    MoveLoadout ml;
    ModSlots mods;
    Combatant kal = makePlayerCombatant(r, *r.creature("kalico"), ml, mods);

    auto row = [](const AnimClip* c) { return c ? c->row : -1; };
    CHECK(row(fightPose(kal, FighterAct::Idle)) == 0);   // idle
    CHECK(row(fightPose(kal, FighterAct::Swing)) == 2);    // swinging -> attack
    CHECK(row(fightPose(kal, FighterAct::Flinch)) == 3);    // hit -> hurt

    // A one-row sheet asks for poses it never authored and gets its idle every time,
    // so the fight draws row 0 rather than indexing off the end of the sheet.
    Combatant conk = makePlayerCombatant(r, *r.creature("conkittenate"), ml, mods);
    CHECK(row(fightPose(conk, FighterAct::Flinch)) == 0);
    CHECK(row(fightPose(conk, FighterAct::Swing)) == 0);

    // No creature behind the combatant at all (a sprite-named enemy spec): no pose, and
    // the draw falls through to its breathe heuristic.
    Combatant bare;
    CHECK(fightPose(bare, FighterAct::Flinch) == nullptr);

    // ...unless its SHEET carries the two-row wild layout, where the rows are the poses:
    // idle on row 0, attack on row 1 only while it swings. A hit has no pose of its own
    // there and holds whatever the swing says. The Sim dummy is seated the same way. A
    // one-row sheet still gets nullptr, so it draws exactly as it did.
    CHECK(ASSET_SPR_MALBEAST_GLITCHHOG.rows == 2);
    const SpriteData* hog = &ASSET_SPR_MALBEAST_GLITCHHOG;
    CHECK(row(fightPose(bare, FighterAct::Idle, hog)) == 0);
    CHECK(row(fightPose(bare, FighterAct::Flinch, hog)) == 0);
    CHECK(row(fightPose(bare, FighterAct::Swing, hog)) == 1);
    CHECK(ASSET_SPR_DUMMY.rows == 2);
    CHECK(row(fightPose(bare, FighterAct::Swing, &ASSET_SPR_DUMMY)) == 1);
    SpriteData oneRow{};
    oneRow.rows = 1;
    CHECK(fightPose(bare, FighterAct::Swing, &oneRow) == nullptr);
}

// The mechanical half of CREATURE_CONTENT_STANDARD.md's hint rules. What a reader has to
// judge (body first, the term unsaid, standing alone) stays with the reader.
void test_creature_hints_keep_the_voice() {
    static const char* const kSweeping[] = {
        "nobody", "someone", "somebody", "anyone", "anybody", "everyone", "everybody",
        "everything", "anything", "whatever", "whoever", "somehow", "something"};
    ContentRegistry r = ContentRegistry::embedded();
    for (const CreatureDef* c : r.allCreatures()) {
        const char* h = c->hint;
        if (!h || !h[0]) continue;
        const std::string s(h);
        bool sentenceStart = true;
        for (size_t i = 0; i < s.size(); ++i) {
            if (sentenceStart && s[i] != ' ') {
                const bool it = s.compare(i, 2, "It") == 0 &&
                                (i + 2 == s.size() || !std::isalpha(static_cast<unsigned char>(s[i + 2])));
                if (it) std::printf("  hint of %s opens a sentence with It\n", c->id);
                CHECK(!it);
                sentenceStart = false;
            }
            if (s[i] == '.' || s[i] == '?' || (s[i] == '!' && i + 1 < s.size() && s[i + 1] != '\''))
                sentenceStart = true;
        }
        CHECK(s.find("...") == std::string::npos);
        std::string lower;
        for (char ch : s) lower += static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
        for (const char* w : kSweeping) {
            const size_t n = std::strlen(w);
            for (size_t at = lower.find(w); at != std::string::npos; at = lower.find(w, at + 1)) {
                const bool whole = (at == 0 || !std::isalpha(static_cast<unsigned char>(lower[at - 1]))) &&
                                   (at + n == lower.size() || !std::isalpha(static_cast<unsigned char>(lower[at + n])));
                if (whole) std::printf("  hint of %s says '%s'\n", c->id, w);
                CHECK(!whole);
            }
        }
    }
}
