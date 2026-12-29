// test_hatch.cpp: native gates for the egg's hatch, its menu gates and the evolution
// boundary. DISK DECRYPTION's own rules live in test_decryption.cpp.
#include "test_gates.h"

#include "core/ui/gauges.h"

// Fresh save LAYS THE EGG at idle (not a blocking modal): the Boot-Sector creature
// is on-screen and interactable, incubating over kBootHatchMs. Line-select
// auto-skips with one line unlocked. The egg counts as generation 1 at once.
void test_hatch_lays_egg_at_idle() {
    Game g;                                   // default = FreshHatch
    pickFirstEggLine(g);                      // >1 line unlocked -> pick Ransomware
    CHECK(g.nav() == Game::Nav::Idle);        // egg sits at idle, no modal
    CHECK(g.pet() != nullptr);
    CHECK(std::strcmp(g.pet()->id, "cryptoshell") == 0);
    CHECK(g.pet()->stage == Stage::BootSector);
    CHECK(g.petRecord().inEggPhase());
    CHECK(g.petRecord().bootHatchRemainMs == kBootHatchMs);
    CHECK(!g.hatchRevealReady());                 // nowhere near the reveal window yet
    CHECK(g.petRecord().generation == 1);               // the egg is laid = generation 1
}

// The Ransomware egg opens straight onto its DISK DECRYPTION board (the same lay-time
// deal every other line already had), and a board that runs out of attempts costs the
// egg nothing but the bonus.
void test_hatch_opens_the_decryption_board() {
    Game g;
    if (g.inLineSelect()) g.onButton(press(Button::B));   // lay the Ransomware egg
    CHECK(g.nav() == Game::Nav::Decryption);
    CHECK(g.petRecord().inEggPhase());
    CHECK(g.petRecord().bootHatchRemainMs == kBootHatchMs);

    settleDecryption(g);
    CHECK(g.nav() == Game::Nav::Idle);
    CHECK(g.petRecord().inEggPhase());                    // still an egg, on its full clock
    CHECK(g.petRecord().bootHatchRemainMs == kBootHatchMs);
    CHECK(!earned(g, ach::kFirstBruteForce));   // a key that was never broken
}

// The first egg of a line lays onto its board PAUSED under that board's RULES page, led
// by what the egg stakes: the device's first screen has nobody beside it to explain
// it. B walks the briefing forward and off its last page into play; it is spent once per
// DEVICE, persisted, so the next egg of the line lays straight onto the board.
void test_hatch_briefing_opens_once_per_line() {
    MemSaveStore store;
    {
        Game g{StartMode::FreshHatch, "paypup", &store};
        if (g.inLineSelect()) g.onButton(press(Button::B));   // lay the Ransomware egg
        CHECK(g.nav() == Game::Nav::Decryption);
        CHECK(g.gameBriefOpen() && g.gameBrief().intro());
        CHECK(g.tipSeen(Tip::HatchDecrypt));
        CHECK(!g.tipSeen(Tip::HatchClutch));          // per LINE, not per hatch
        const std::vector<ProseRow> rows = g.gameBriefRows();
        CHECK(rows.size() > 1 && std::strcmp(rows[0].label, "A NEW EGG") == 0);

        // The board is paused underneath: A drives the reader, not the slot colour.
        const int colour0 = g.decryption().guess(0);
        g.onButton(press(Button::A));
        CHECK(g.decryption().guess(0) == colour0);

        for (int i = 0; i < 10 && g.gameBriefOpen(); ++i) g.onButton(press(Button::B));
        CHECK(!g.gameBriefOpen() && !g.gameBrief().intro());
        CHECK(g.nav() == Game::Nav::Decryption && g.decryption().running());

        // The chord reopens it as the ordinary reader: still led by the egg's stakes,
        // because the egg is still riding on the board, but B wraps rather than leaving.
        g.onButton(chordAC());
        CHECK(g.gameBriefOpen() && !g.gameBrief().intro());
        CHECK(std::strcmp(g.gameBriefRows()[0].label, "A NEW EGG") == 0);
        for (int i = 0; i < 10; ++i) g.onButton(press(Button::B));
        CHECK(g.gameBriefOpen());
        g.onButton(chordAC());
        CHECK(!g.gameBriefOpen());

        settleDecryption(g);
        CHECK(g.nav() == Game::Nav::Idle);
        g.tick(kSaveAutosaveMs + kHeartbeatMs);              // autosave the tip set
    }
    Game g2{StartMode::FreshHatch, "paypup", &store};        // boots the saved egg
    CHECK(g2.tipSeen(Tip::HatchDecrypt));
    g2.resetToHatch();                                        // a second Ransomware egg
    if (g2.inLineSelect()) g2.onButton(press(Button::B));
    CHECK(g2.nav() == Game::Nav::Decryption);
    CHECK(!g2.gameBriefOpen());                               // straight onto the board
}

// C skips the briefing outright, and the same engine at a cabinet never leads with an
// egg: nothing incubates behind an arcade board, so its RULES page is the mechanic alone.
void test_hatch_briefing_skips_and_stays_off_the_arcade() {
    {
        Game g;
        if (g.inLineSelect()) g.onButton(press(Button::B));
        CHECK(g.gameBrief().intro());
        g.onButton(press(Button::C));
        CHECK(!g.gameBriefOpen());
        CHECK(g.nav() == Game::Nav::Decryption && g.decryption().running());
    }
    {
        Game g{StartMode::Hatched};
        enterArcadeCabinet(g, arcadeGameIndexById("decryption"), ArcadeDifficulty::Medium);
        g.onButton(press(Button::B));                         // start the cabinet
        CHECK(g.inDecryption());
        CHECK(!g.gameBriefOpen());                            // no intro at a cabinet
        g.onButton(chordAC());
        CHECK(g.gameBriefOpen());
        CHECK(std::strcmp(g.gameBriefRows()[0].label, "A NEW EGG") != 0);
    }
}

// Waiting out the full incubation (never opening the minigame) auto-hatches on its
// own: straight to Process, no soft-lock.
void test_hatch_waits_out() {
    Game g;
    pickFirstEggLine(g);
    uint32_t t = 0;
    g.tick(t += 1000);
    g.tick(t += kBootHatchMs + kHeartbeatMs);
    CHECK(g.nav() == Game::Nav::Idle);
    CHECK(g.pet() != nullptr && g.pet()->stage == Stage::Process);
    CHECK(!g.petRecord().inEggPhase());
}

// The device's first pet hatches half-fragmented, so MAINT's "!" invites a defrag at
// once: that hatch hands over one Defrag Tool so the first defrag need not be a gamble.
// Only the FIRST: every later egg is raised by someone who has met MAINT already. And
// the gamble it replaces is priced where it is taken: maintFailPct is what the roll uses.
void test_first_hatch_grants_a_defrag_tool() {
    Game g;
    pickFirstEggLine(g);
    const int held0 = g.inventory().count(kDefragToolId);
    uint32_t t = 0;
    g.tick(t += 1000);
    g.tick(t += kBootHatchMs + kHeartbeatMs);
    CHECK(!g.petRecord().inEggPhase());
    CHECK(g.inventory().count(kDefragToolId) == held0 + 1);

    g.resetToHatch();                                  // RESET PET: same player, met MAINT
    pickFirstEggLine(g);
    const int held1 = g.inventory().count(kDefragToolId);
    g.tick(t += kBootHatchMs + kHeartbeatMs);
    CHECK(!g.petRecord().inEggPhase());
    CHECK(g.inventory().count(kDefragToolId) == held1);

    g.executeFactoryReset(FactoryScope::WipeEverything);   // a wiped device starts over
    pickFirstEggLine(g);
    const int held2 = g.inventory().count(kDefragToolId);
    g.tick(t += kBootHatchMs + kHeartbeatMs);
    CHECK(g.inventory().count(kDefragToolId) == held2 + 1);

    Game h{StartMode::Hatched};                        // a raised pet: no grant to make
    h.model().setFragmentation(0);
    CHECK(h.maintFailPct() == 15);
    h.model().setFragmentation(50);
    CHECK(h.maintFailPct() == 15 + 50 / 4);
    h.model().setFragmentation(100);
    CHECK(h.maintFailPct() == 15 + 100 / 4);           // the worst a full disk gets
}

// The evolution reveal says what changed: the care path the pet's errors put it on, and the move
// slot the new stage opened. Neither line is drawn before the reveal.
void test_evolution_reveal_says_what_changed() {
    Game g{StartMode::Hatched};                       // Paypup, a Process
    CHECK(MoveLoadout::slotsForStage(Stage::Script) > MoveLoadout::slotsForStage(Stage::Process));
    Framebuffer bare(kActiveW, kActiveH), told(kActiveW, kActiveH);
    EvolveView ev;
    ev.phase = EvolvePhase::Reveal;
    ev.toName = "X";
    ev.toStage = Stage::Script;
    drawEvolveModal(bare, ev);
    ev.pathLine = "GOOD PATH - 0 ERRORS";
    ev.slotLine = "+1 MOVE SLOT - SEE MODS";
    drawEvolveModal(told, ev);
    CHECK(regionDiffers(bare, told, 0, 164, kActiveW, 190));
    CHECK(textWidth("+1 MOVE SLOT - SEE MODS") <= kActiveW - 2 * kMargin);
    CHECK(textWidth("GOOD PATH - 4 ERRORS") <= kActiveW - 2 * kMargin);

    uint32_t t = 0;
    g.forceEvolution();
    advanceToReveal(g, t);
    CHECK(g.nav() == Game::Nav::ModalEvolve);
    Framebuffer fb(kActiveW, kActiveH);
    g.render(fb);
    CHECK(finds(fb, "+1 MOVE SLOT - SEE MODS", palColor(Pal::ACCENT)));
    CHECK(finds(fb, "GOOD PATH - 0 ERRORS", palColor(Pal::INK_DIM)));
    const CreatureDef* was = g.petRecord().creature;
    tapB(g);
    const CreatureDef* now = g.petRecord().creature;
    CHECK(now != was && now->stage == Stage::Script);
    CHECK(finds(fb, now->displayName, palColor(Pal::INK)));
    CHECK(painted(fb, [&](Framebuffer& f) {
        drawStageIndicator(f, (kActiveW - 130) / 2, 146, 130, now->stage);
    }));
}

// A newly-seen NETWORK shaves kBootHatchNetworkAccelMs off the incubation clock.
// An egg can't explore, so the network seam is the only hatch accelerator.
void test_hatch_network_accelerates() {
    Game g;
    pickFirstEggLine(g);
    uint32_t t = 0;
    g.tick(t += 1000);
    CHECK(g.petRecord().inEggPhase());
    const uint32_t before = g.petRecord().bootHatchRemainMs;
    const uint8_t bssid[6] = {0xDE, 0xAD, 0xBE, 0xEF, 0x00, 0x01};
    CHECK(g.registerNetwork(bssid, "TestNet"));   // freshly queued -> accelerates
    CHECK(g.petRecord().bootHatchRemainMs == before - kBootHatchNetworkAccelMs);
}

// Vitals are frozen while the pet is still an egg (an egg doesn't get hungry): a
// long idle stretch doesn't move Hunger, but resumes decaying once hatched.
void test_hatch_egg_vitals_frozen() {
    Game g;
    pickFirstEggLine(g);
    uint32_t t = 0;
    g.tick(t += 1000);
    const int h0 = g.model().hunger();
    g.tick(t += kBootHatchMs / 4);            // well within the first half
    CHECK(g.petRecord().inEggPhase());
    CHECK(g.model().hunger() == h0);          // frozen: no decay while an egg
}

// Grayscale gate: the egg-at-idle reads without colour (egg silhouette + the
// incubation prompt ink).
void test_hatch_grayscale() {
    Game g;
    pickFirstEggLine(g);
    g.tick(1000);
    Framebuffer fb(kActiveW, kActiveH);
    g.render(fb);
    CHECK(anyNonPaper(fb, 60, 40, kActiveW - 60, 184));  // egg silhouette present
    CHECK(hasDarkInk(fb, 0, kLivingTop, kActiveW, kLivingTop + 16));  // prompt ink
}

// The Hatched seam (used by the tests) skips the egg entirely.
void test_hatch_seam_skips() {
    Game g{StartMode::Hatched};
    CHECK(g.nav() == Game::Nav::Idle);
    CHECK(g.pet() != nullptr);
    CHECK(!g.inDecryption());
    CHECK(!g.petRecord().inEggPhase());                   // a seam pet is already hatched
}

// Move the carousel cursor onto the slot routing to `id` WITHOUT entering it
// (unlike enterSubmenuId, which presses B). Used to probe locked slots.
static void cursorToSlot(Game& g, SubmenuId id) {
    g.onButton(press(Button::A));                 // idle A -> carousel
    while (carouselSlots()[g.cursor()].id != id)
        g.onButton(press(Button::A));
}

// Egg-phase menu lock: GAMES/MAINT/MODS/EXPL are inert while the
// pet is an egg (B on them does not open the submenu). An egg can't explore. Only
// STAT/ITEMS stay reachable. Once hatched, every slot enters normally.
void test_egg_menu_locks() {
    Game g;                                       // FreshHatch -> egg at idle
    pickFirstEggLine(g);
    CHECK(g.petRecord().inEggPhase());
    for (SubmenuId locked : {SubmenuId::Games, SubmenuId::Maint, SubmenuId::Mods,
                             SubmenuId::Expl}) {
        cursorToSlot(g, locked);
        CHECK(g.nav() == Game::Nav::Cursor);
        g.onButton(press(Button::B));             // inert on a locked slot
        CHECK(g.nav() == Game::Nav::Cursor);      // stayed on the carousel
        tapC(g);             // back to idle for the next probe
    }
    // STAT / ITEMS still enter.
    for (SubmenuId open : {SubmenuId::Stat, SubmenuId::Items}) {
        cursorToSlot(g, open);
        g.onButton(press(Button::B));
        CHECK(g.nav() == Game::Nav::Submenu);
        tapC(g);
    }
    // Hatched: the egg-locked slots are open.
    Game h{StartMode::Hatched};
    CHECK(!h.petRecord().inEggPhase());
    cursorToSlot(h, SubmenuId::Mods);
    h.onButton(press(Button::B));
    CHECK(h.nav() == Game::Nav::Submenu);
}

// Egg-phase items: only quest items are usable. A Food item's Use is inert (no
// feeding, count unchanged) while an egg, but works once hatched.
void test_egg_items_quest_only() {
    { Game g;                                     // egg
      pickFirstEggLine(g);
      enterSubmenuId(g, SubmenuId::Items);        // ITEMS is not locked
      g.onButton(press(Button::B));               // first selectable row = dyno_nuggets (FOOD)
      CHECK(g.nav() == Game::Nav::Detail);
      const int n0 = g.inventory().count("dyno_nuggets");
      g.onButton(press(Button::B));               // Use -> gated on an egg
      CHECK(g.nav() == Game::Nav::Detail);        // no feeding modal
      CHECK(g.inventory().count("dyno_nuggets") == n0); }
    { Game h{StartMode::Hatched};                 // hatched -> the same food feeds
      enterSubmenuId(h, SubmenuId::Items);
      h.onButton(press(Button::B));
      const int n0 = h.inventory().count("dyno_nuggets");
      h.onButton(press(Button::B));               // Use -> feeds
      CHECK(h.nav() == Game::Nav::ModalFeeding);
      CHECK(h.inventory().count("dyno_nuggets") == n0 - 1); }
}

// The A+C Exploit chord cracks the shell, but only in the home stretch of the clock
// (the exploit symbol's window). Inert before that, on every line.
void test_egg_exploit_chord_hatches() {
    Game g;
    pickFirstEggLine(g);
    uint32_t t = 0;
    g.tick(t += 1000);
    CHECK(!g.hatchRevealReady());
    g.onButton(chordAC());                        // too early: the chord is inert
    CHECK(g.nav() == Game::Nav::Idle);
    g.tick(t += g.petRecord().bootHatchRemainMs - kHatchRevealMs / 2);
    CHECK(g.hatchRevealReady());
    // Mirror hardware: A summons the cursor, then C completes the chord.
    g.onButton(press(Button::A));
    g.onButton(chordAC());
    CHECK(g.nav() == Game::Nav::ModalHatchReveal);
}

// The chord cracks the egg only on the home screen, where the idle prompt's Exploit pip
// invites it. Elsewhere it means nothing: a player in a menu keeps their place, and
// backs out to crack it.
void test_egg_chord_cracks_only_from_home() {
    Game g;
    pickFirstEggLine(g);
    uint32_t t = 0;
    g.tick(t += 1000);
    g.tick(t += g.petRecord().bootHatchRemainMs - kHatchRevealMs / 2);
    CHECK(g.hatchRevealReady());
    enterSlot(g, SubmenuId::Stat);
    g.onButton(lift(Button::A));
    CHECK(g.nav() == Game::Nav::Submenu);
    g.onButton(chordAC());
    CHECK(g.nav() == Game::Nav::Submenu);
    CHECK(g.hatchRevealReady());
    for (int i = 0; i < 4 && g.nav() != Game::Nav::Idle && g.nav() != Game::Nav::Cursor; ++i)
        tapC(g);
    CHECK(g.nav() == Game::Nav::Idle || g.nav() == Game::Nav::Cursor);
    g.onButton(chordAC());
    CHECK(g.nav() == Game::Nav::ModalHatchReveal);
}

// The hatch cinematic ignores the chord as it ignores every button: a chord mashed at
// it must not open it again from its first frame, or mashing would hold the hatch off.
void test_hatch_reveal_ignores_the_chord() {
    Game g;
    pickFirstEggLine(g);
    uint32_t t = 0;
    g.tick(t += 1000);
    g.tick(t += g.petRecord().bootHatchRemainMs - kHatchRevealMs / 2);
    g.onButton(chordAC());
    CHECK(g.nav() == Game::Nav::ModalHatchReveal);
    g.tick(t += kHeartbeatMs);
    CHECK(g.hatchRevealFrame() == 1);
    g.onButton(chordAC());
    CHECK(g.nav() == Game::Nav::ModalHatchReveal);
    CHECK(g.hatchRevealFrame() == 1);
}

// A shell cracked before its clock ran out leaves none of that clock on the pet.
void test_cracking_early_ends_the_egg_clock() {
    Game g;
    pickFirstEggLine(g);
    uint32_t t = 0;
    g.tick(t += 1000);
    g.tick(t += g.petRecord().bootHatchRemainMs - kHatchRevealMs / 2);
    g.onButton(chordAC());
    for (int i = 0; i < 100 && g.petRecord().inEggPhase(); ++i) g.tick(t += kHeartbeatMs);
    CHECK(g.petRecord().hatched() && g.petRecord().bootHatchRemainMs == 0);
}

// An egg can't arm explore-mode: EXPL is greyed/locked, so B on the EXPL
// slot is inert and never starts a run.
void test_egg_cannot_explore() {
    Game g;
    pickFirstEggLine(g);
    uint32_t t = 0;
    g.tick(t += 1000);
    CHECK(g.petRecord().inEggPhase());
    cursorToSlot(g, SubmenuId::Expl);
    CHECK(g.nav() == Game::Nav::Cursor);
    g.onButton(press(Button::B));                 // inert on a locked slot
    CHECK(g.nav() == Game::Nav::Cursor);
    CHECK(!g.exploreWalk().active);
}

// STAT time-to-next-evolution readout (all stages): a mid-chain pet counts down
// from its stage's dwell (kEvolveProcessToScriptMs for a Process pet); an egg
// reports its incubation clock; a Daemon terminus has no successor
// (hasNextEvolution() false, remaining 0 -> STAT shows MAX).
void test_evolve_remaining_readout() {
    Game g{StartMode::Hatched, "paypup"};             // Process -> Script successor
    CHECK(g.hasNextEvolution());
    g.tick(1000);
    CHECK(g.evolveRemainMs() == kEvolveProcessToScriptMs - 1000);
    g.tick(61000);
    CHECK(g.evolveRemainMs() == kEvolveProcessToScriptMs - 61000);

    Game e;                                           // egg: readout = incubation clock
    pickFirstEggLine(e);
    e.tick(1000);
    CHECK(e.hasNextEvolution());
    CHECK(e.evolveRemainMs() == e.petRecord().bootHatchRemainMs);

    Game d{StartMode::Hatched, "bruinforce"};   // Daemon terminus: no successor
    CHECK(!d.hasNextEvolution());
    CHECK(d.evolveRemainMs() == 0);
}

// --- Task 1: dev "reset to egg" shortcut -----------------------------------
// resetToHatch() wipes a raised pet back to a fresh empty save + a laid egg at
// idle, and a real first boot can be replayed from there (incubate -> Process).
void test_reset_to_hatch() {
    Game g{StartMode::Hatched};                 // raised Paypup
    CHECK(g.nav() == Game::Nav::Idle && g.pet() != nullptr);
    g.model().setHunger(5);
    g.inventory().remove("dyno_nuggets", 1);    // perturb state to prove the wipe
    g.resetToHatch();
    pickFirstEggLine(g);                         // reset re-enters line-select; pick Ransomware
    CHECK(g.nav() == Game::Nav::Idle);          // egg laid at idle
    CHECK(g.pet() != nullptr && std::strcmp(g.pet()->id, "cryptoshell") == 0);
    CHECK(g.petRecord().inEggPhase());
    CHECK(!g.petRecord().armed.lockoutActive);
    CHECK(g.operatorRecord().bits == kStartBits);
    CHECK(g.log().size() == 0);
    // Replays a real first boot from the wipe: wait out incubation -> Process idle.
    uint32_t t = 0;
    g.tick(t += 1000);
    g.tick(t += kBootHatchMs + kHeartbeatMs);
    CHECK(g.nav() == Game::Nav::Idle);
    CHECK(g.pet() != nullptr && g.pet()->stage == Stage::Process);   // random Process
    CHECK(g.model().hunger() == kStartHunger);
}

// Boot -> Process: debug trigger fires the modal; B (only once revealed)
// commits the swap to the Process successor and advances the stage indicator.
void test_evolution_boot_to_process() {
    Game g{StartMode::Hatched, "cryptoshell"};  // Boot-Sector start
    CHECK(g.pet()->stage == Stage::BootSector);
    g.forceEvolution();
    CHECK(g.nav() == Game::Nav::ModalEvolve);
    CHECK(g.pet()->stage == Stage::BootSector);  // old sprite held through cinematic
    uint32_t t = 0;
    advanceToReveal(g, t);
    g.onButton(press(Button::B));
    CHECK(g.nav() == Game::Nav::Idle);
    CHECK(g.pet() != nullptr && g.pet()->stage == Stage::Process);
    CHECK(std::strcmp(g.pet()->id, "paypup") == 0);  // documented stub target
    CHECK(g.log().size() == 0);                       // not logged in v1
}

// C is disabled (not "back"); B before the reveal is inert (the cinematic gate).
void test_evolution_c_disabled_b_gated() {
    Game g{StartMode::Hatched, "cryptoshell"};
    g.forceEvolution();
    tapC(g);                // disabled -> still in the modal
    CHECK(g.nav() == Game::Nav::ModalEvolve);
    g.onButton(press(Button::B));                // pre-reveal -> ignored
    CHECK(g.nav() == Game::Nav::ModalEvolve);
    uint32_t t = 0;
    advanceToReveal(g, t);
    g.onButton(press(Button::B));                // revealed -> continues
    CHECK(g.nav() == Game::Nav::Idle);
}

// Natural trigger: time-in-stage gate fires from rest; a Daemon (no
// successor) and a Dying care budget (5/5 -> Critical, not evolution) do not.
void test_evolution_triggers_and_gates() {
    Game g{StartMode::Hatched, "paypup"};
    g.tick(kEvolveProcessToScriptMs - 1);
    CHECK(g.nav() == Game::Nav::Idle);                       // not yet (in-stage)
    g.tick(kEvolveProcessToScriptMs);
    CHECK(g.nav() == Game::Nav::ModalEvolve);                // gate met -> fires

    Game term{StartMode::Hatched, "bruinforce"};       // Daemon terminus, no successor
    term.tick(1000 + kEvolveProcessToScriptMs);
    CHECK(term.nav() == Game::Nav::Idle);

    Game dying{StartMode::Hatched, "paypup"};
    dying.model().setCareMistakes(kCareDying);               // 5/5 -> Critical path
    dying.tick(1000 + kEvolveProcessToScriptMs);
    CHECK(dying.nav() == Game::Nav::Idle);
}

// Script's dwell is longer than Process's: a Script-stage pet must NOT evolve
// at the shorter Process dwell, only at its own (longer) one.
void test_evolution_script_dwell_longer_than_process() {
    Game g{StartMode::Hatched, "malbear"};                   // Script -> Daemon successor
    CHECK(g.hasNextEvolution());
    g.tick(1000 + kEvolveProcessToScriptMs);
    CHECK(g.nav() == Game::Nav::Idle);                       // too soon for Script's dwell
    g.tick(1000 + kEvolveScriptToDaemonMs);
    CHECK(g.nav() == Game::Nav::ModalEvolve);                // Script's own gate met -> fires
}

// The full chain evolves through all four stages: CryptoShell (Boot) -> Paypup
// (Process) -> Barkmail (Script) -> Wire Heir (Daemon). With default (Good) care
// the Script->Daemon branch resolves to the Good successor. Each hop fires the
// modal and commits on B; the Daemon terminus has no further evolution.
void test_evolution_full_chain() {
    Game g{StartMode::Hatched, "cryptoshell"};
    const char* chain[] = {"paypup", "barkmail", "wire_heir"};
    const Stage stages[] = {Stage::Process, Stage::Script, Stage::Daemon};
    uint32_t t = 0;
    for (int hop = 0; hop < 3; ++hop) {
        g.forceEvolution();
        CHECK(g.nav() == Game::Nav::ModalEvolve);
        advanceToReveal(g, t);
        g.onButton(press(Button::B));
        CHECK(g.nav() == Game::Nav::Idle);
        CHECK(g.pet() && std::strcmp(g.pet()->id, chain[hop]) == 0);
        CHECK(g.pet()->stage == stages[hop]);
    }
    // Bruinforce is the terminus: no successor, so the trigger never fires.
    g.forceEvolution();
    CHECK(g.nav() == Game::Nav::Idle);
    g.tick(t += 1000 + kEvolveProcessToScriptMs);
    CHECK(g.nav() == Game::Nav::Idle);
}

// Grayscale gate: the reveal reads without colour (name ink + new sprite
// silhouette + the advanced stage-indicator node).
void test_evolution_grayscale() {
    Game g{StartMode::Hatched, "cryptoshell"};
    g.forceEvolution();
    uint32_t t = 0;
    advanceToReveal(g, t);
    Framebuffer fb(kActiveW, kActiveH);
    g.render(fb);
    CHECK(anyNonPaper(fb, 0, 60, kActiveW, 120));      // new sprite silhouette
    bool nameInk = false;
    for (int y = 124; y < 136 && !nameInk; ++y)
        for (int x = 0; x < kActiveW; ++x)
            if (luminance(fb.get(x, y)) < 0.4f) { nameInk = true; break; }
    CHECK(nameInk);                                     // name text survives desaturation
    CHECK(anyNonPaper(fb, 0, 144, kActiveW, 158));      // stage indicator present
}

// The boot seed reaches the first egg's board, which the constructor deals: two new devices
// do not hand out the same puzzle, and one seed deals it again.
void test_boot_seed_reaches_the_first_egg() {
    auto firstCode = [](uint32_t seed) {
        Game g{StartMode::FreshHatch, "paypup", nullptr, seed};
        CHECK(g.nav() == Game::Nav::Decryption);
        int code = 0;
        for (int i = 0; i < kDecryptionSlots; ++i) code = code * 10 + g.decryption().codeAt(i);
        return code;
    };
    CHECK(firstCode(1) == firstCode(1));
    CHECK(firstCode(1) != firstCode(0x5EED));
}
