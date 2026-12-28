// test_items.cpp: native gates for ITEMS, feeding, MAINT/defrag and the Lockout.
//
// One slice of the native suite; see test_gates.h for the shared fixtures and
// test_main.cpp for the roster that runs these. A save-vNN gate sits with the
// feature whose field it migrates, not in a migrations pile of its own.
#include "test_gates.h"

#include "core/content/content_recipes.h"   // itemIsRecipeIngredient
#include "core/content/items/pools.h"

void test_inventory() {
    Inventory inv;
    CHECK(inv.count("dyno_nuggets") == 0 && !inv.has("dyno_nuggets"));
    inv.add("dyno_nuggets", 2);
    inv.add("dyno_nuggets");                          // default +1
    CHECK(inv.count("dyno_nuggets") == 3 && inv.has("dyno_nuggets"));
    CHECK(inv.remove("dyno_nuggets", 1));
    CHECK(inv.count("dyno_nuggets") == 2);
    CHECK(!inv.remove("dyno_nuggets", 5));            // insufficient -> no-op
    CHECK(inv.count("dyno_nuggets") == 2);

    Inventory s = Inventory::starting();
    CHECK(s.count("dyno_nuggets") == 3 && s.count("backup_drive") == 1);
    CHECK(s.count("boot_accelerator") == 1);         // egg accelerator
    // The Decryptogram is FOUND, never issued: it buys a quote board, and the starting
    // kit does not hand one over.
    CHECK(s.count("decryptogram") == 0);
}

void test_event_log() {
    EventLog log;
    CHECK(log.size() == 0);
    log.push(LogEventType::ItemUsed, "FED A");
    log.push(LogEventType::CareMistake, "FAILED DEFRAG");
    CHECK(log.size() == 2);
    CHECK(log.at(0).type == LogEventType::CareMistake);   // newest first
    CHECK(std::strcmp(log.at(1).text, "FED A") == 0);
    // Ring eviction: capacity is kept, oldest falls off.
    for (int i = 0; i < EventLog::kCapacity + 3; ++i)
        log.push(LogEventType::ItemGained, "X");
    CHECK(log.size() == EventLog::kCapacity);
}

// Grouped inventory list: section headers per group, cursor skips them, wraps.
void test_inventory_rows_grouped() {
    ContentRegistry r = ContentRegistry::embedded();
    Inventory inv = Inventory::starting();           // 6 items across 4 groups
    auto rows = buildInventoryRows(r, inv, ItemOrder::ByGroup);

    int headers = 0, items = 0;
    for (const auto& row : rows) (isHeading(row.kind) ? headers : items)++;
    // FOOD/INGREDIENTS/BUFFS/QUEST: tortilla_chip is both a snack and a Nachos
    // ingredient, so it splits the starting shelf's Food stack into its own group
    // alongside dyno_nuggets's.
    CHECK(items == 6 && headers == 4);
    CHECK(isHeading(rows.front().kind) && std::strcmp(rows.front().label, "FOOD") == 0);

    const int f = firstSelectableRow(rows);
    CHECK(f >= 0 && !isHeading(rows[f].kind));
    // Stepping never lands on a header; one lap over the selectable items wraps
    // back to the start.
    int cur = f;
    for (int i = 0; i < items; ++i) {
        cur = stepSelectableRow(rows, cur, +1);
        CHECK(!isHeading(rows[cur].kind));
    }
    CHECK(cur == f);                                 // full wrap returns to start
}

// The BUFF band holds its rule: a Buff acts on the PET, a Tool is a lever over a
// system the pet is in (the rule is on ItemDef::Type). Asserted as a property of the
// table rather than as a row count, because the failure it guards is a new row parked
// in Buffs for want of somewhere better, which is how the band filled up before.
//
// The mechanical proxy for "acts on the pet" is effects[]: a Buff reaches the pet
// through ItemEffect, which is the vocabulary of things that can be done TO one. A
// Tool's work happens in the system it steers, so its effects[] name a lever there.
void test_buff_band_acts_on_the_pet() {
    ContentRegistry r = ContentRegistry::embedded();

    // Every lever over the EVOLUTION ROUTER or the DIVE LADDER is a Tool. These are the
    // two systems a row can steer without touching a stat line, and they are what the
    // band was cut to hold.
    const ItemEffect::Kind kLevers[] = {
        ItemEffect::Kind::ForceTrojanDivert,    ItemEffect::Kind::ForceEvolveBranchBad,
        ItemEffect::Kind::ForceEvolveBranchGood, ItemEffect::Kind::ArmEvolveSoak,
        ItemEffect::Kind::ArmEvolveSoakLate,     ItemEffect::Kind::ArmEvolveHold,
        ItemEffect::Kind::ClearUsbPort,
        ItemEffect::Kind::SetStartDepth,  ItemEffect::Kind::SetStartDepthToBest,
        ItemEffect::Kind::ArmDepthMultiplier,
    };

    int tools = 0, buffs = 0;
    for (const ItemDef* d : r.allItems()) {
        bool steers = false;
        for (const ItemEffect& e : d->effects)
            for (ItemEffect::Kind k : kLevers)
                if (e.kind == k) steers = true;
        // Rollback and Repartition steer the STAT TABLE, and do it through their own Use
        // flows rather than through effects[], so the picker is their tell.
        if (d->use == ItemDef::Use::Rollback ||
            d->use == ItemDef::Use::Repartition) steers = true;

        if (steers) {
            CHECK(d->type == ItemDef::Type::Tool);   // a lever is never a Buff
            ++tools;
        }
        if (d->type == ItemDef::Type::Buff) {
            CHECK(!steers);
            ++buffs;
        }
    }
    // Both bands are non-empty and the cut actually moved the mass: a Buff band that
    // had quietly re-absorbed the levers would still pass the per-row checks above.
    CHECK(tools > buffs);
    CHECK(buffs > 0);

    // And the band reaches the screen: TOOLS groups and filters like any other.
    CHECK(std::strcmp(itemTypeName(ItemDef::Type::Tool), "TOOLS") == 0);
    CHECK(itemTypeOrder(ItemDef::Type::Tool) > itemTypeOrder(ItemDef::Type::Buff));
    CHECK(itemTypeOrder(ItemDef::Type::Tool) < itemTypeOrder(ItemDef::Type::Quest));
    // The TOOLS filter is the reach-for-it question, so it spans both bands that hold
    // one: a Type::Tool row and a Quest row that is really a tool.
    const ItemDef* rollback = r.item("rollback");
    const ItemDef* repartition = r.item("repartition");
    const ItemDef* defrag = r.item("defrag_tool");
    CHECK(rollback && itemCategory(*rollback) == ItemDef::Category::Tools);
    CHECK(repartition && itemCategory(*repartition) == ItemDef::Category::Tools);
    if (defrag) CHECK(itemCategory(*defrag) == ItemDef::Category::Tools);
}

// Within a group the list reads richest-first, so the top of a block is always the
// best thing the bag holds of that type.
void test_inventory_rows_rarity_desc() {
    // Four Foods whose alphabetical order is the REVERSE of their rarity order, so
    // "sorted by rarity" and "sorted by name" can't both pass.
    ContentRegistry r = ContentRegistry::embedded();
    Inventory inv;
    inv.add("breadcrumbs");            // Common
    inv.add("java");                   // Uncommon
    inv.add("applets");                // Uncommon
    inv.add("salted_hashed_browns");   // Rare
    auto rows = buildInventoryRows(r, inv, ItemOrder::ByGroup);

    const char* const kExpected[] = {"Salted&Hashed Browns", "Applets", "Java",
                                     "Breadcrumbs"};
    int seen = 0;
    for (const auto& row : rows) {
        if (isHeading(row.kind)) continue;
        CHECK(seen < 4 && std::strcmp(row.def->displayName, kExpected[seen]) == 0);
        ++seen;
    }
    CHECK(seen == 4);   // rarest first, then alphabetical between the two Uncommons
}

// >6 rows scrolls: the scrollbar column carries position without colour.
void test_inventory_scrollbar() {
    ContentRegistry r = ContentRegistry::embedded();
    Inventory inv = Inventory::starting();
    auto rows = buildInventoryRows(r, inv, ItemOrder::ByGroup);
    CHECK(static_cast<int>(rows.size()) > 6);        // 6 items + 3 headers = 9
    Framebuffer fb(kActiveW, kActiveH);
    ItemsListView v;
    v.cursor = firstSelectableRow(rows);
    drawItemsList(fb, rows, v);
    CHECK(anyNonPaper(fb, kActiveW - 3, kItemsRowTop, kActiveW, kActiveH));
}

void test_feed_and_maint_model() {
    PetModel m;
    m.setHunger(40);
    m.feed(40, 0);
    CHECK(m.hunger() == 80);                          // food restores Hunger
    m.feed(80, 5);
    CHECK(m.hunger() == 100 && m.happiness() == kStartHappiness + 5);  // clamps

    // NOTE: the +1 care mistake on a maint FAILURE now lands Game-side (via the shielded
    // path. See test_restore_shield_covers_maint_fail); PetModel only applies
    // the frag penalty. So these model-level checks assert frag and an untouched mistake
    // counter.
    PetModel d;
    d.setFragmentation(50);
    d.applyDefrag();
    CHECK(d.fragmentation() == 50 - kDefragReduction && d.careMistakes() == 0);
    d.applyFailedMaint();
    CHECK(d.fragmentation() == 30 + kMaintFailPenalty && d.careMistakes() == 0);

    PetModel a;
    a.setFragmentation(50);
    a.setGhost(true);
    a.setDebuffs(1);
    a.applyAntivirus();
    CHECK(a.fragmentation() == 40 && !a.hasGhost() && a.debuffs() == 0);
    a.setFragmentation(50);
    a.applyFailedMaint();
    CHECK(a.fragmentation() == 65 && a.careMistakes() == 0);
}

// Feeding: ITEMS -> detail -> Use launches the modal, Hunger rises, count drops,
// and an ITEM_USED row is logged.
void test_feeding_flow() {
    Game g{StartMode::Hatched};
    g.model().setHunger(40);
    enterSlot(g, SubmenuId::Items);
    CHECK(g.nav() == Game::Nav::Submenu);
    g.onButton(press(Button::B));                    // open first food's detail
    CHECK(g.nav() == Game::Nav::Detail);

    const int q0 = g.inventory().count("dyno_nuggets");
    g.onButton(press(Button::B));                    // Use -> feeding modal
    CHECK(g.nav() == Game::Nav::ModalFeeding);
    CHECK(g.model().hunger() == 80);                 // 40 + 40 restore
    CHECK(g.inventory().count("dyno_nuggets") == q0 - 1);
    CHECK(g.log().size() >= 1 && g.log().at(0).type == LogEventType::ItemUsed);

    g.onButton(press(Button::B));                    // dismiss -> back to detail
    CHECK(g.nav() == Game::Nav::Detail);
}

// MAINT: list -> action -> non-interruptible process -> outcome changes Frag.
void test_maint_flow() {
    Game g{StartMode::Hatched};
    g.model().setFragmentation(50);
    enterSlot(g, SubmenuId::Maint);
    CHECK(g.nav() == Game::Nav::Submenu);
    g.onButton(press(Button::B));                    // enter Defrag action
    CHECK(g.nav() == Game::Nav::Detail);
    g.onButton(press(Button::B));                    // Run -> process
    CHECK(g.nav() == Game::Nav::Process);

    // C is ignored while the process runs (non-interruptible).
    tapC(g);
    CHECK(g.nav() == Game::Nav::Process);

    // The bar runs its whole length before anything is decided.
    for (int i = 1; i <= kProcessBeats; ++i) {
        CHECK(g.maintRun() && !g.maintRun()->resolved);
        g.tick(static_cast<uint32_t>(i) * kHeartbeatMs);
    }
    CHECK(g.maintRun() && g.maintRun()->resolved);
    const int frag = g.model().fragmentation();
    CHECK(frag == 50 - kDefragReduction || frag == 50 + kMaintFailPenalty);
    g.onButton(press(Button::B));                    // dismiss outcome -> action
    CHECK(g.nav() == Game::Nav::Detail);
}

// a Defrag costs Bits priced off THIS PET'S tally of them (kDefragCostStart on the
// kLogStep ladder), and the wallet is debited on RUN. A pet that has never been
// defragged pays the start price; the ladder itself is asserted below.
void test_defrag_costs_scale_with_the_tally() {
    Game g{StartMode::Hatched};                       // Paypup = Process stage
    const int cost = g.defragCost();
    CHECK(cost == kDefragCostStart);                   // first run = the start price
    CHECK(cost > 0);                                   // defrag costs Bits
    g.model().setFragmentation(50);
    g.liveOperator().bits = cost + 3;
    enterSlot(g, SubmenuId::Maint);
    g.onButton(press(Button::B));                      // enter Defrag action
    g.onButton(press(Button::B));                      // RUN
    CHECK(g.nav() == Game::Nav::Process);              // launched
    CHECK(g.operatorRecord().bits == 3);                              // charged exactly `cost`

    // The ladder a long-kept favourite climbs: flat for the first two runs, then a
    // doubling every time the tally passes a power of two. Read off the shared curve
    // rather than restated, so repricing is a one-line edit at kDefragCostStart.
    CHECK(rigUpgradeCost(kDefragCostStart, 0, RigCostCurve::kLogStep) == kDefragCostStart);
    CHECK(rigUpgradeCost(kDefragCostStart, 1, RigCostCurve::kLogStep) == kDefragCostStart);
    CHECK(rigUpgradeCost(kDefragCostStart, 2, RigCostCurve::kLogStep) == kDefragCostStart * 2);
    CHECK(rigUpgradeCost(kDefragCostStart, 8, RigCostCurve::kLogStep) == kDefragCostStart * 8);
    CHECK(rigUpgradeCost(kDefragCostStart, 128, RigCostCurve::kLogStep) == kDefragCostStart * 128);
}

// an empty (or too-thin) wallet makes Defrag inert: RUN doesn't launch
// and no Bits move, even with Fragmentation to clear.
void test_defrag_gated_when_broke() {
    Game g{StartMode::Hatched};
    g.model().setFragmentation(50);
    g.liveOperator().bits = g.defragCost() - 1;               // one short
    enterSlot(g, SubmenuId::Maint);
    g.onButton(press(Button::B));                      // enter Defrag action
    const int bits0 = g.operatorRecord().bits;
    g.onButton(press(Button::B));                      // RUN -> inert
    CHECK(g.nav() == Game::Nav::Detail);              // stayed on the action screen
    CHECK(g.operatorRecord().bits == bits0);                          // no charge
    CHECK(g.model().fragmentation() == 50);            // nothing defragged
}

// two defrag variants. QUICK is Bits-only with the normal fail roll (covered
// by test_defrag_costs_stage_bits); the TOOL variant spends one Defrag Tool for a
// GUARANTEED clean, is inert with no tool held, and every successful defrag advances the
// per-pet tally.
void test_defrag_variants() {
    Game g{StartMode::Hatched};                       // Paypup = Process stage
    g.model().setFragmentation(60);
    g.liveOperator().bits = 999;
    enterSlot(g, SubmenuId::Maint);
    g.onButton(press(Button::B));                     // enter Defrag action
    CHECK(g.nav() == Game::Nav::Detail);
    g.onButton(press(Button::A));                     // switch to the TOOL variant
    const int bits0 = g.operatorRecord().bits;
    g.onButton(press(Button::B));                     // RUN with no tool -> inert
    CHECK(g.nav() == Game::Nav::Detail);              // gated, stayed on the screen
    CHECK(g.operatorRecord().bits == bits0);                          // no charge when inert
    CHECK(g.petRecord().defragCount == 0);
    // Hold two tools, run the TOOL defrag -> guaranteed clean, one tool spent, tally++.
    // The price is read BEFORE the run: a successful defrag advances the tally the
    // next one is priced off (kDefragCostStart's ladder).
    const int runCost = g.defragCost();
    g.inventory().add("disk_scrubber", 2);
    g.onButton(press(Button::B));                     // RUN (TOOL variant) -> process
    CHECK(g.nav() == Game::Nav::Process);
    uint32_t t = 0;
    for (int i = 1; i <= kProcessBeats + 1; ++i) g.tick(t += kHeartbeatMs);
    CHECK(g.model().fragmentation() == 60 - kDefragReduction);  // guaranteed success
    CHECK(g.inventory().count("disk_scrubber") == 1);           // exactly one consumed
    CHECK(g.operatorRecord().bits == bits0 - runCost);                         // Bits still charged
    CHECK(g.petRecord().defragCount == 1);                                // the tally advanced
}

// the Defrag Tool can't be Used from the ITEMS path (a stray Use would burn
// it): it's gated with a "use in MAINT" message.
void test_defrag_tool_gated_in_items() {
    Game g{StartMode::Hatched};
    g.inventory().add("disk_scrubber", 1);
    useItem(g, "disk_scrubber");                  // real Use path (gate → no-op)
    CHECK(g.inventory().count("disk_scrubber") == 1); // not consumed (inert)
}

// the per-pet defrag tally stays consistent through ARCH freeze/thaw: a
// stored pet keeps its own count, and the original's count returns when redeployed.
void test_defrag_count_freeze_thaw() {
    Game g{StartMode::Hatched};                       // active Paypup
    g.model().setFragmentation(60);
    g.liveOperator().bits = 999;
    g.inventory().add("disk_scrubber", 1);
    enterSlot(g, SubmenuId::Maint);
    g.onButton(press(Button::B));                     // Defrag action
    g.onButton(press(Button::A));                     // TOOL variant
    g.onButton(press(Button::B));                     // RUN -> process (guaranteed)
    uint32_t t = 0;
    for (int i = 1; i <= kProcessBeats + 1; ++i) g.tick(t += kHeartbeatMs);
    CHECK(g.petRecord().defragCount == 1);                       // Paypup: one defrag
    g.onButton(press(Button::B));                      // dismiss outcome -> action
    tapC(g);                      // action -> MAINT list
    tapC(g);                      // list -> carousel
    tapC(g);                      // carousel -> idle habitat

    g.stockRack("cryptoshell");                    // a stored pet at rack row 1
    // Deploy by SPECIES, not by row: which family shelf a pet is on is what the ARCH
    // picker groups by now, so a row number would name a different pet per line.
    enterArchStoredPet(g, "cryptoshell");
    archConfirmAction(g);                              // cryptoshell in, Paypup frozen
    CHECK(g.petRecord().defragCount == 0);                       // cryptoshell's own (fresh) tally
    enterArchStoredPet(g, "paypup");
    archConfirmAction(g);                              // Paypup back out of the rack
    CHECK(g.petRecord().defragCount == 1);                       // thawed Paypup's tally intact
}

// ARCH Release valve: a stored pet can be RELEASED. No reward, frees a rack
// slot. Cycle a stored record's actions Deploy -> Release, then confirm.
void test_arch_release_stored_frees_slot() {
    Game g{StartMode::Hatched};
    g.stockRack("cryptoshell");                    // a stored pet at rack row 1
    CHECK(g.rackCount() == 1);
    enterArchStoredPet(g, "cryptoshell");              // its record, Deploy focused
    g.onButton(press(Button::A));                      // Deploy -> Release
    archConfirmAction(g);                              // Release -> confirm -> commit
    CHECK(g.rackCount() == 0);                          // slot freed, no record left
    CHECK(g.nav() == Game::Nav::Submenu);              // back to the (empty) rack list
}

// Lockout fires at Hunger 0; an unresolved expiry costs 2 care mistakes.
void test_lockout_expire_mistakes() {
    Game g{StartMode::Hatched};
    g.model().setHunger(0);
    g.tick(kHeartbeatMs);
    CHECK(g.petRecord().armed.lockoutActive && g.nav() == Game::Nav::ModalLockout);

    g.tick(kLockoutDurationMs + 2 * kHeartbeatMs);   // past the deadline
    CHECK(!g.petRecord().armed.lockoutActive && g.nav() == Game::Nav::Idle);
    // A fully-failed Lockout still nets 2 total: +1 "went hungry" when Hunger hit 0
    // (fireLockout) + kLockoutExpiryMistakes on expiry (the split budget invariant).
    CHECK(g.model().careMistakes() == kWentHungryMistakes + kLockoutExpiryMistakes);
    CHECK(g.model().careMistakes() == 2);            // the invariant holds numerically
    CHECK(g.model().hunger() == kLockoutRecoveryHunger);
    CHECK(g.log().size() >= 1 && g.log().at(0).type == LogEventType::CareMistake);
}

// Fire a Lockout over whatever `g` is doing, then end it and come back to the habitat.
static void cutInAndSurvive(Game& g, uint32_t& t) {
    g.model().setHunger(0);
    g.tick(t += kHeartbeatMs);
    CHECK(g.nav() == Game::Nav::ModalLockout);
    CHECK(!g.maintRun() && !g.inArcadeRun());
    g.useItem(*g.content().item("decrypt_key"), ItemUseFrom::Lockout);
    CHECK(g.nav() == Game::Nav::Idle);
}

// A Lockout over a cabinet ends that run: the next board, played for MAINT, is settled on
// the pet's disk and not at the cabinet's till.
void test_a_lockout_ends_a_cabinets_run() {
    Game g{StartMode::Hatched};
    uint32_t t = 0;
    g.startArcadeRun(arcadeGameIndexById("stacker"), ArcadeDifficulty::Easy);
    CHECK(g.inArcadeRun());
    cutInAndSurvive(g, t);

    g.model().setFragmentation(60);
    startPlayedMaint(g, MaintKind::Av, ArcadeGameKind::Stacker);
    CHECK(playStackerBoard(g, [&g](int k) { return stackerHoldLine(g.stacker(), k); }));
    g.onButton(press(Button::B));
    CHECK(g.nav() == Game::Nav::Process);
    CHECK(g.model().fragmentation() == 60 - kAvReduction);
}

// A Lockout over a paid MAINT run settles it there: the Tool's clean lands though the bar
// never filled, and a board pays for what was played on it, as one that ended there does.
void test_a_lockout_settles_the_maint_run_it_cuts_into() {
    Game g{StartMode::Hatched};
    uint32_t t = 0;
    g.model().setFragmentation(60);
    g.liveOperator().bits = 999;
    g.inventory().add("disk_scrubber", 1);
    enterSlot(g, SubmenuId::Maint);
    g.onButton(press(Button::B));                      // Defrag action
    g.onButton(press(Button::A));                      // TOOL variant
    g.onButton(press(Button::B));                      // RUN
    CHECK(g.nav() == Game::Nav::Process && g.inventory().count("disk_scrubber") == 0);
    cutInAndSurvive(g, t);
    CHECK(g.model().fragmentation() == 60 - kDefragReduction);
    CHECK(g.petRecord().defragCount == 1);

    for (const ArcadeGameKind engine : {ArcadeGameKind::Stacker, ArcadeGameKind::Fragger}) {
        const auto fragAfter = [engine](bool lockout) {
            Game b{StartMode::Hatched};
            uint32_t now = 0;
            b.seedRng(3);
            b.model().setFragmentation(60);
            startPlayedMaint(b, MaintKind::Defrag, engine);
            if (engine == ArcadeGameKind::Stacker) {
                for (int i = 0; i < 2; ++i) b.onButton(press(Button::B));
            } else {
                b.fragger().place(kFraggerRows - 1, b.fragger().lane(), Fragger::Cell::Fragment);
                b.onButton(press(Button::B));          // shot off the disk
                CHECK(b.fragger().hits() == 1);
            }
            if (lockout) cutInAndSurvive(b, now);
            else if (engine == ArcadeGameKind::Stacker) tapC(b);
            else {                                     // no way to stop it but to crash
                const int lane = b.fragger().lane() == 0 ? 1 : 0;
                b.fragger().place(kFraggerRows - 1, lane, Fragger::Cell::Fragment);
                b.stepFragger();
                CHECK(!b.fragger().running());
                b.onButton(press(Button::B));
            }
            return b.model().fragmentation();
        };
        CHECK(fragAfter(false) < 60);
        CHECK(fragAfter(true) == fragAfter(false));
    }
}

// A failed AV scan is a care mistake, and a clean disk with a process still on it is worth
// a scan though it is not worth a defrag.
void test_a_failed_scan_is_a_care_mistake() {
    bool failed = false;
    for (uint32_t seed = 1; seed < 40 && !failed; ++seed) {
        Game g{StartMode::Hatched};
        g.seedRng(seed);
        g.model().setGhost(true);
        g.model().setFragmentation(0);
        CHECK(maintNothingToDo(MaintKind::Defrag, g.model()));
        CHECK(!maintNothingToDo(MaintKind::Av, g.model()));
        enterSlot(g, SubmenuId::Maint);
        g.onButton(press(Button::A));                  // AV SCAN
        g.onButton(press(Button::B));
        g.onButton(press(Button::B));                  // RUN, QUICK
        CHECK(g.nav() == Game::Nav::Process);
        for (uint32_t i = 1; i <= kProcessBeats + 1; ++i) g.tick(i * kHeartbeatMs);
        CHECK(g.maintRun() && g.maintRun()->resolved);
        if (!g.maintRun()) return;
        failed = !g.maintRun()->success;
        CHECK(g.model().careMistakes() == (failed ? 1 : 0));
        CHECK(g.model().hasGhost() == failed);
    }
    CHECK(failed);
}

// Restore Point shield: a shielded pet ignores the NEXT positive care mistake, then
// takes the following one. Covers the went-hungry increment path (generic interception).
void test_restore_point_shield_blocks_next_mistake() {
    Game g{StartMode::Hatched};
    CHECK(g.inventory().count("restore_point") == 1);
    useItem(g, "restore_point");                 // arm the shield (once-per-lifetime)
    CHECK(g.inventory().count("restore_point") == 0);
    CHECK(g.model().careMistakes() == 0);

    // First failed Lockout: the "went hungry" +1 is BLOCKED by the shield; expiry +1
    // lands (shield already spent). Net = kLockoutExpiryMistakes, not 2.
    g.model().setHunger(0);
    g.tick(kHeartbeatMs);
    g.tick(kLockoutDurationMs + 2 * kHeartbeatMs);
    CHECK(g.model().careMistakes() == kLockoutExpiryMistakes);   // one mistake shielded

    // Second failed Lockout: shield is gone, so both halves land (2 more).
    const int before = g.model().careMistakes();
    g.model().setHunger(0);
    g.tick(kHeartbeatMs);
    g.tick(kLockoutDurationMs + 2 * kHeartbeatMs);
    CHECK(g.model().careMistakes() ==
          before + kWentHungryMistakes + kLockoutExpiryMistakes);
}

// Restore Point is once-per-lifetime: after its shield is spent, a second Use never
// re-arms (the gate flag is consumed for the pet's whole life).
void test_restore_point_once_per_lifetime() {
    Game g{StartMode::Hatched};
    useItem(g, "restore_point");                 // arm + spend the once-per-life gate
    // Spend the shield on a went-hungry mistake (blocked; net 0 from this half).
    g.model().setHunger(0);
    g.tick(kHeartbeatMs);
    CHECK(g.model().careMistakes() == 0);            // shielded: the went-hungry blocked
    g.tick(kLockoutDurationMs + 2 * kHeartbeatMs);   // let the Lockout expire cleanly
    const int after = g.model().careMistakes();      // expiry mistake stands (shield gone)

    // Grant + Use another copy: the gate is spent, so no shield re-arms.
    g.inventory().add("restore_point", 1);
    useItem(g, "restore_point");                 // consumed as a buff, but NO re-arm
    g.model().setHunger(0);
    g.tick(kHeartbeatMs);
    CHECK(g.model().careMistakes() == after + kWentHungryMistakes);  // not re-shielded
}

// The Restore Point shield covers the +1 care mistake from a FAILED Defrag/AV
// (the maint-fail mistake routes through resolveMaint -> addCareMistakeShielded).
// An armed shield eats the first failed defrag's mistake; a second failure then
// lands normally.
void test_restore_shield_covers_maint_fail() {
    Game g{StartMode::Hatched};
    useItem(g, "restore_point");                 // arm the shield
    CHECK(g.model().careMistakes() == 0);

    const int frag0 = g.model().fragmentation();
    g.forceDefragFailure();                     // first failed defrag → mistake SHIELDED
    CHECK(g.model().careMistakes() == 0);            // no mistake (shield consumed)
    CHECK(g.model().fragmentation() == frag0 + kMaintFailPenalty);  // frag penalty still lands

    g.forceDefragFailure();                     // second failure → mistake lands
    CHECK(g.model().careMistakes() == 1);
}

// Yubi-Cookie removes one existing mistake, ONCE PER LIFETIME: a second Use is inert.
void test_yubi_cookie_once_per_lifetime() {
    Game g{StartMode::Hatched};
    g.model().addCareMistake(2);                     // two mistakes to shave
    g.inventory().add("yubi_cookie", 1);
    CHECK(g.inventory().count("yubi_cookie") == 1);
    useItem(g, "yubi_cookie");                   // -1 mistake (first use)
    CHECK(g.model().careMistakes() == 1);
    g.inventory().add("yubi_cookie", 1);             // grant another copy
    useItem(g, "yubi_cookie");                   // already consumed -> no -1
    CHECK(g.model().careMistakes() == 1);            // unchanged
}

// Backup Drive is a combat BUFF, not a Lockout item: Use arms a timed shield
// (Game::backupShieldArmed) instead of touching the Lockout at all.
void test_backup_drive_arms_and_lapses() {
    Game g{StartMode::Hatched};
    CHECK(!g.backupShieldArmed());
    useItem(g, "backup_drive");
    CHECK(g.inventory().count("backup_drive") == 0);       // consumed on Use
    CHECK(g.backupShieldArmed());
    // Ticking less than the 1h window leaves it armed; crossing it lapses it unused
    // (the item row's magnitude (ArmCombatShieldBuff) is 60 min).
    // Game::tick(nowMs) takes an ABSOLUTE clock reading, not a delta.
    const uint32_t oneHourMs = 60u * 60u * 1000u;
    g.tick(oneHourMs / 2);
    CHECK(g.backupShieldArmed());
    g.tick(oneHourMs + kHeartbeatMs);
    CHECK(!g.backupShieldArmed());
}


// A use that can achieve literally nothing is refused and KEEPS the item, rather
// than spending it on a state the pet already holds. itemGate gates on
// Game::inertGate, which reads the ItemEffect vocabulary, so every arming
// effect gets the same protection without a per-id branch.
void test_inert_use_keeps_the_item() {
    Game g{StartMode::Hatched};
    g.inventory().add("backup_drive", 2);
    useItem(g, "backup_drive");
    CHECK(g.backupShieldArmed());
    const int armed = g.inventory().count("backup_drive");
    // A second over a live shield would only replace a deadline it already has.
    useItem(g, "backup_drive");
    CHECK(g.inventory().count("backup_drive") == armed);
    // Once the window lapses there is something to arm again, so it spends.
    g.tick(60u * 60u * 1000u + kHeartbeatMs);
    CHECK(!g.backupShieldArmed());
    useItem(g, "backup_drive");
    CHECK(g.backupShieldArmed());
    CHECK(g.inventory().count("backup_drive") == armed - 1);

    // Same rule off a different state: the Restore Point's shield is once per lifetime,
    // so the second one is refused instead of vanishing for nothing.
    g.inventory().add("restore_point", 2);
    useItem(g, "restore_point");
    const int spent = g.inventory().count("restore_point");
    useItem(g, "restore_point");
    CHECK(g.inventory().count("restore_point") == spent);

    // ...and the line the other way. The Yubi-Cookie carries the same once-per-lifetime
    // mistake wipe, but it is a FOOD: a spent cookie is still a cookie, so the second one
    // is EATEN for its Hunger and Happiness rather than refused. Nothing that fills a
    // vital can ever be inert (Game::inertGate).
    g.model().setCareMistakes(2);
    g.inventory().add("yubi_cookie", 2);
    useItem(g, "yubi_cookie");
    CHECK(g.model().careMistakes() == 1);            // the once-per-life half fired
    useItem(g, "yubi_cookie");
    CHECK(g.model().careMistakes() == 1);            // ...once, and only once
    CHECK(g.inventory().count("yubi_cookie") == 0);  // but both were eaten
}

// A Boot Accelerator cuts no further than the reveal window, so inside it one would buy
// nothing: it is refused and kept.
void test_boot_accelerator_is_kept_once_the_shell_cracks() {
    Game g;
    if (g.inLineSelect()) g.onButton(press(Button::B));
    settleDecryption(g);
    g.inventory().add("boot_accelerator", 2);
    g.accelerateEggHatch(g.petRecord().bootHatchRemainMs - kHatchRevealMs - 60u * 1000u);
    const int held = g.inventory().count("boot_accelerator");
    useItem(g, "boot_accelerator");
    CHECK(g.petRecord().bootHatchRemainMs == kHatchRevealMs);   // the cut stops at the window
    CHECK(g.inventory().count("boot_accelerator") == held - 1);
    useItem(g, "boot_accelerator");
    CHECK(g.petRecord().inEggPhase() && g.inventory().count("boot_accelerator") == held - 1);
}

// The diving bells arm ONE start depth for the next dive, and the deeper arming always
// wins: a shallower bell over it would be a downgrade paid for with an item, which is
// what the inert gate refuses. The Checkpoint Bell is the case that has to be read
// carefully: it arms "wherever this pet's record is" as a SENTINEL rather than a number,
// so every comparison goes through the depth a dive would actually start at
// (Game::armedStartDepth) instead of the raw field.
void test_diving_bells_refuse_a_shallower_start() {
    Game g{StartMode::Hatched};
    CHECK(g.armedStartDepth(kDeepWebZone) == -1);            // nothing armed

    // A record deeper than any fixed bell reaches, so "best" is unambiguously the
    // deepest start available.
    g.livePet().bestDepth[kDeepWebZone] = 80;
    g.inventory().add("zeroday_bell", 2);
    useItem(g, "zeroday_bell");
    CHECK(g.armedStartDepth(kDeepWebZone) == 80);            // the sentinel resolves to the record
    CHECK(g.inventory().count("zeroday_bell") == 1);

    // A second one can only re-arm what is already armed -> refused and kept.
    useItem(g, "zeroday_bell");
    CHECK(g.inventory().count("zeroday_bell") == 1);
    CHECK(g.armedStartDepth(kDeepWebZone) == 80);

    // ...and neither does a fixed bell that starts SHALLOWER than the live arming.
    g.inventory().add("backdoor_bell", 1);            // depth 16
    useItem(g, "backdoor_bell");
    CHECK(g.inventory().count("backdoor_bell") == 1); // kept: 16 is not deeper than 80
    CHECK(g.armedStartDepth(kDeepWebZone) == 80);

    // A genuinely deeper arming still lands: the rule is "deeper wins", not "first wins".
    Game h{StartMode::Hatched};
    h.livePet().bestDepth[kDeepWebZone] = 8;
    h.inventory().add("zeroday_bell", 1);
    useItem(h, "zeroday_bell");
    CHECK(h.armedStartDepth(kDeepWebZone) == 8);
    h.inventory().add("kernel_bell", 1);              // depth 64
    useItem(h, "kernel_bell");
    CHECK(h.inventory().count("kernel_bell") == 0);   // spent: 64 beats a record of 8
    CHECK(h.armedStartDepth(kDeepWebZone) == 64);
    // ...and now the Checkpoint is the shallower of the two, so it is the one refused.
    h.inventory().add("zeroday_bell", 1);
    useItem(h, "zeroday_bell");
    CHECK(h.inventory().count("zeroday_bell") == 1);
    CHECK(h.armedStartDepth(kDeepWebZone) == 64);
}

// --- The USB port: the branch overrides and the soak pair ---------------------
//
// Four devices that all steer the pet's next evolution, and the rules they share are
// what these gates hold: ONE branch at a time, most recently plugged in wins, and a soak
// locks the port against the whole family until the boundary it stretched arrives.

// Bad-USB overrules a spotless care record; Signed-USB overrules a ruined one. The
// branch is what the item says, not what the raise earned, which is the whole item.
void test_branch_override_usbs_overrule_the_care_record() {
    // Perfect care, Bad-USB in the port -> the BAD daemon.
    { Game g{StartMode::Hatched, "malbear"};
      CHECK(g.model().careBranch() == CareBranch::Good);
      // Two, so that spending one leaves the ITEMS list standing and the pet at idle:
      // useItem drives the real Use path, which walks back out of an emptied row.
      g.inventory().add("bad_usb", 2);
      useItem(g, "bad_usb");
      CHECK(g.inventory().count("bad_usb") == 1);              // consumed on Use
      CHECK(g.petRecord().usb.branch == BranchOverride::Bad);
      CHECK(g.petRecord().pathBranch() == CareBranch::Bad);       // ...whatever the record says
      CHECK(g.model().careBranch() == CareBranch::Good);       // which is untouched
      g.forceEvolution();
      uint32_t t = 0; advanceToReveal(g, t);
      g.onButton(press(Button::B));
      CHECK(g.pet() && std::strcmp(g.pet()->id, "berserkernel") == 0);
      // Spent at the boundary it steered: the next stage reads the care budget again.
      CHECK(g.petRecord().usb.branch == BranchOverride::None); }

    // ...and the inverse, off a care record that had already lost the good branch.
    { Game g{StartMode::Hatched, "malbear"};
      g.model().setCareMistakes(kCareGoodMax + 1);
      CHECK(g.model().careBranch() == CareBranch::Bad);
      g.inventory().add("signed_usb", 2);
      useItem(g, "signed_usb");
      CHECK(g.petRecord().pathBranch() == CareBranch::Good);
      g.forceEvolution();
      uint32_t t = 0; advanceToReveal(g, t);
      g.onButton(press(Button::B));
      CHECK(g.pet() && std::strcmp(g.pet()->id, "bruinforce") == 0); }

    // Neither reaches around a DYING pet: 5/5 is Critical System Failure, not a branch,
    // so an armed override answers Dying like everything else and the pet is still on
    // its way to the failure the neglect earned.
    { Game g{StartMode::Hatched, "malbear"};
      g.inventory().add("signed_usb", 1);
      useItem(g, "signed_usb");
      CHECK(g.petRecord().usb.branch == BranchOverride::Good);
      g.model().setCareMistakes(kCareDying);
      CHECK(g.petRecord().pathBranch() == CareBranch::Dying); }
}

// ONE slot. Plugging the opposite device in replaces what was there (the most recently
// used is the one that fires), and plugging in the SAME direction twice buys nothing, so
// the second is refused and stays in the bag (Game::inertGate).
void test_branch_override_holds_one_device_at_a_time() {
    Game g{StartMode::Hatched, "malbear"};
    g.inventory().add("bad_usb", 2);
    g.inventory().add("signed_usb", 1);

    useItem(g, "bad_usb");
    CHECK(g.petRecord().usb.branch == BranchOverride::Bad);
    // A second Bad-USB over a slot already pointing Bad: nothing to achieve, kept.
    useItem(g, "bad_usb");
    CHECK(g.inventory().count("bad_usb") == 1);
    // The opposite device always does something: it takes the slot.
    useItem(g, "signed_usb");
    CHECK(g.petRecord().usb.branch == BranchOverride::Good);
    CHECK(g.inventory().count("signed_usb") == 0);
    // ...and now the Bad-USB has work to do again, so it spends.
    useItem(g, "bad_usb");
    CHECK(g.petRecord().usb.branch == BranchOverride::Bad);
    CHECK(g.inventory().count("bad_usb") == 0);
}

// The soak's two halves are ONE number: the stage's evolution dwell runs x{soak} longer
// and every XP award pays x{soak} more. Same pet, arriving later and further along.
void test_soak_usb_stretches_the_clock_and_pays_the_xp() {
    Game g{StartMode::Hatched, "paypup"};             // a Process pet
    CHECK(g.pet() && g.pet()->stage == Stage::Process);
    const uint32_t plain = g.evolveRemainMs();
    CHECK(plain == kEvolveProcessToScriptMs);

    g.inventory().add("sandbox_usb", 1);
    useItem(g, "sandbox_usb");
    CHECK(g.petRecord().usb.soakFactor == 2);
    CHECK(g.evolveRemainMs() == plain * 2);           // the wait...

    const int lvl0 = g.petRecord().level, xp0 = g.petRecord().xp;
    g.addCombatXp(10);
    const int soaked = g.petRecord().xp - xp0;
    // no level crossed, so the bank is the award
    CHECK(lvl0 == g.petRecord().level);
    CHECK(soaked == 20);                              // ...and the pay, by the same factor

    // The Epic device is the same mechanic deeper, and the ladder is asserted off the ROWS
    // rather than off two names here: whatever carries a soak is a USB, the shallow rung is
    // a doubling, and the deep one is a strictly bigger power of two. The shape the family
    // is authored in, which a retune of either rung has to keep.
    int shallow = 0, deep = 0;
    for (const ItemDef* d : ContentRegistry::embedded().allItems()) {
        const int f = itemEvolveSoakFactor(*d);
        if (f <= 0) continue;
        CHECK(itemIsUsb(*d));
        if (!shallow || f < shallow) shallow = f;
        if (f > deep) deep = f;
    }
    CHECK(shallow == 2);
    CHECK(deep > shallow);
    CHECK((deep & (deep - 1)) == 0);          // a power of two, like the rung below it
}

// A soak holds the port SHUT. Nothing else in the family goes in until it is spent at
// the boundary it stretched, not a divert, not a branch override, not a second soak.
void test_soak_usb_locks_the_port_until_the_boundary() {
    Game g{StartMode::Hatched, "paypup"};
    g.inventory().add("sandbox_usb", 2);   // two, so the ITEMS list survives the spend
    for (const char* id : {"hypervisor_usb", "ambig_usb", "bad_usb", "signed_usb"})
        g.inventory().add(id, 1);
    useItem(g, "sandbox_usb");
    CHECK(g.petRecord().usb.soakFactor == 2);

    // Every other USB is refused and KEPT, including the deeper soak, which is what
    // makes the choice of factor a decision about the stage rather than a shopping list.
    for (const char* id : {"hypervisor_usb", "ambig_usb", "bad_usb", "signed_usb"}) {
        useItem(g, id);
        CHECK(g.inventory().count(id) == 1);
    }
    CHECK(g.petRecord().usb.soakFactor == 2);
    CHECK(g.petRecord().usb.branch == BranchOverride::None);

    // The boundary empties the port: the next stage counts down at its own pace, and
    // the family is usable again.
    g.forceEvolution();
    uint32_t t = 0; advanceToReveal(g, t);
    g.onButton(press(Button::B));
    CHECK(g.petRecord().usb.soakFactor == 1);
    useItem(g, "bad_usb");
    CHECK(g.petRecord().usb.branch == BranchOverride::Bad);
}

// The Epic soak reaches one stage further than the Rare one, and pays for the reach at
// the till rather than in the benefit: on a Script the XP is the factor the row promises
// and the clock is DOUBLE that. A Script's boundary is the branch a whole raise was aimed
// at, so stretching the last stage before an ending is the expensive thing to do.
//
// Every figure below is read off the ITEM ROW rather than typed, so retuning the soak
// retunes the gate with it: the contract here is the SHAPE (clock and XP move together
// on a Process, the clock alone doubles on a Script), which is what a retune must not
// break, and a hand-typed 4 would fail the moment the magnitude moved.
void test_late_soak_reaches_script_at_double_the_clock() {
    const ContentRegistry reg = ContentRegistry::embedded();
    const ItemDef* hyper = reg.item("hypervisor_usb");
    CHECK(hyper != nullptr);
    CHECK(hyper->effects[0].kind == ItemEffect::Kind::ArmEvolveSoakLate);
    const int soak = hyper->effects[0].magnitude;
    CHECK(soak > 1);
    // The Rare one does not reach it at all.
    { Game g{StartMode::Hatched, "malbear"};              // a Script pet
      CHECK(g.pet()->stage == Stage::Script);
      g.inventory().add("sandbox_usb", 1);
      useItem(g, "sandbox_usb");
      CHECK(g.inventory().count("sandbox_usb") == 1);     // refused, kept
      CHECK(g.petRecord().usb.soakFactor == 1); }

    // On a PROCESS pet the Epic one is an ordinary soak: clock and XP move together.
    { Game g{StartMode::Hatched, "paypup"};
      g.inventory().add("hypervisor_usb", 2);
      useItem(g, "hypervisor_usb");
      CHECK(g.petRecord().usb.soakFactor == soak);
      CHECK(g.evolveRemainMs() == kEvolveProcessToScriptMs * static_cast<uint32_t>(soak));
      const int xp0 = g.petRecord().xp;
      g.addCombatXp(10);
      CHECK(g.petRecord().xp - xp0 == 10 * soak); }

    // On a SCRIPT pet it goes in, pays the same XP, and charges DOUBLE on the clock.
    { Game g{StartMode::Hatched, "malbear"};
      CHECK(g.evolveRemainMs() == kEvolveScriptToDaemonMs);
      g.inventory().add("hypervisor_usb", 2);
      useItem(g, "hypervisor_usb");
      CHECK(g.petRecord().usb.soakFactor == soak);
      CHECK(g.evolveRemainMs() == kEvolveScriptToDaemonMs * static_cast<uint32_t>(2 * soak));
      const int xp0 = g.petRecord().xp;
      g.addCombatXp(10);
      CHECK(g.petRecord().xp - xp0 == 10 * soak); }  // the BENEFIT is the row's, only the wait grew

    // The deepest arm still fits the fields that carry it: the soak is persisted in a u8
    // (SaveStoredPet::usbSoak) and the stretched dwell in a u32 of milliseconds, and
    // the longest stage doubled by the deepest soak has to clear both with room.
    CHECK(soak <= 255);
    CHECK(static_cast<uint64_t>(kEvolveScriptToDaemonMs) * static_cast<uint64_t>(2 * soak) <=
          static_cast<uint64_t>(UINT32_MAX));
}

// The Halt-USB stops the pet evolving outright: not a longer wait but no arrival, which
// is what parks a pet at a stage on purpose. It is the one device a boundary never
// consumes, because none comes while it is in.
void test_halt_usb_stops_evolution_outright() {
    Game g{StartMode::Hatched, "paypup"};
    g.inventory().add("halt_usb", 2);
    useItem(g, "halt_usb");
    CHECK(g.petRecord().usb.hold);
    // STAT's own EVOLVE readout says MAX, the same thing it says at a terminus and true
    // in the same sense: the BUFFS page and the habitat badge carry the WHY.
    CHECK(!g.hasNextEvolution());
    CHECK(g.evolveRemainMs() == 0);

    // Wait out the whole dwell and then some: the boundary never fires and the pet is
    // still the Process it was parked as. Vitals are topped up along the way, since five
    // days of unattended decay would end the run in a Lockout rather than at the boundary
    // this gate is about.
    uint32_t t = 0;
    for (int i = 0; i < 40; ++i) {
        g.model().setHunger(90);
        g.model().setHappiness(90);
        g.model().setCareMistakes(0);
        g.tick(t += kEvolveProcessToScriptMs / 8);
    }
    CHECK(g.nav() == Game::Nav::Idle);
    CHECK(g.pet() && std::strcmp(g.pet()->id, "paypup") == 0);
    CHECK(g.petRecord().usb.hold);          // ...and nothing consumed it

    // Pull it, and the boundary that was waiting all along fires on the next beat.
    g.inventory().add("eject_usb", 2);
    useItem(g, "eject_usb");
    CHECK(!g.petRecord().usb.hold);
    CHECK(g.hasNextEvolution());
    g.tick(t += kHeartbeatMs);
    CHECK(g.nav() == Game::Nav::ModalEvolve);
}

// The Eject-USB is the family's undo: it goes in over a LOCKED port (which nothing else
// does) and drops whatever was armed, whichever device armed it. On an EMPTY port it
// achieves nothing, so it is refused and kept rather than spent.
void test_eject_usb_pulls_whatever_is_armed() {
    Game g{StartMode::Hatched, "paypup"};
    g.inventory().add("eject_usb", 4);

    // Empty port: refused, kept.
    CHECK(!g.petRecord().usbPortOccupied());
    useItem(g, "eject_usb");
    CHECK(g.inventory().count("eject_usb") == 4);

    // Over a swappable device (a branch override).
    g.inventory().add("bad_usb", 2);
    useItem(g, "bad_usb");
    CHECK(g.petRecord().usbPortOccupied() && !g.petRecord().usb.locked());
    useItem(g, "eject_usb");
    CHECK(g.petRecord().usb.branch == BranchOverride::None);
    CHECK(g.inventory().count("eject_usb") == 3);

    // Over an Ambig-USB, which arms the pet and not the port's own patch.
    g.inventory().add("ambig_usb", 1);
    g.inventory().add("eject_usb", 1);
    useItem(g, "ambig_usb");
    CHECK(g.petRecord().usbPortOccupied());
    useItem(g, "eject_usb");
    CHECK(!g.petRecord().usbPortOccupied());

    // Over a LOCKING device: the case that makes it more than a convenience, since a
    // soak refuses every other USB in the family while it runs.
    g.inventory().add("sandbox_usb", 2);
    useItem(g, "sandbox_usb");
    CHECK(g.petRecord().usb.locked());
    useItem(g, "bad_usb");                       // still refused...
    CHECK(g.petRecord().usb.branch == BranchOverride::None);
    useItem(g, "eject_usb");                     // ...but the eject is not
    CHECK(g.petRecord().usb.soakFactor == 1);
    CHECK(!g.petRecord().usbPortOccupied());
    CHECK(g.evolveRemainMs() == kEvolveProcessToScriptMs);
    // ...and now the port takes anything again.
    useItem(g, "bad_usb");
    CHECK(g.petRecord().usb.branch == BranchOverride::Bad);
}

// A USB device is applied to the pet, like an injection, so its patch is the pet's: it
// stays with the pet on the rack and comes back with it, and the new egg that takes the
// pet's place carries none of it.
void test_usb_patch_travels_with_the_pet() {
    Game g{StartMode::Hatched, "paypup"};
    g.inventory().add("sandbox_usb", 2);
    useItem(g, "sandbox_usb");
    CHECK(g.petRecord().usb.soakFactor == 2);
    const uint32_t soakedRemain = g.evolveRemainMs();

    // Store the soaked Paypup (a fresh egg lands), then deploy it straight back out:
    // driven through ARCH the way a player would, since that is the seam being tested.
    enterArchNewEgg(g);                                    // ARCH's NEW EGG row
    pickFirstEggLine(g);
    CHECK(g.rackCount() == 1 && g.petRecord().inEggPhase());
    CHECK(g.petRecord().usb.soakFactor == 1);                     // the egg has no patch
    enterArchStoredPet(g, "paypup");
    archConfirmAction(g);                                  // Deploy -> confirm -> commit
    CHECK(g.pet() && std::strcmp(g.pet()->id, "paypup") == 0);
    CHECK(g.petRecord().usb.soakFactor == 2);
    CHECK(g.evolveRemainMs() == soakedRemain);
}

// The rack keeps what a pet was given once in its life and clears what it had armed for
// now: a Restore Point shield and its spent flag come back with the pet, a Backup Drive
// and an Ambig-USB divert do not. Both ways round: the pet deployed in its place starts
// with nothing the outgoing pet had.
void test_rack_keeps_grants_and_clears_armed_buffs() {
    Game g{StartMode::Hatched, "paypup"};
    g.inventory().add("restore_point", 2);
    useItem(g, "restore_point");
    g.inventory().add("backup_drive", 2);
    useItem(g, "backup_drive");
    g.inventory().add("ambig_usb", 2);
    useItem(g, "ambig_usb");
    g.livePet().bestDepth[kDarkWebZone] = 7;
    CHECK(g.petRecord().grants.restorePoint == RestorePoint::Armed);
    CHECK(g.backupShieldArmed());
    CHECK(g.petRecord().armed.trojanDivert);

    enterArchNewEgg(g);
    pickFirstEggLine(g);
    CHECK(g.petRecord().inEggPhase());
    CHECK(g.petRecord().grants.restorePoint == RestorePoint::Unused);
    CHECK(!g.backupShieldArmed());
    CHECK(g.livePet().bestDepth[kDarkWebZone] == 0);

    enterArchStoredPet(g, "paypup");
    archConfirmAction(g);
    CHECK(g.pet() && std::strcmp(g.pet()->id, "paypup") == 0);
    CHECK(g.petRecord().grants.restorePoint == RestorePoint::Armed);
    CHECK(!g.backupShieldArmed());
    CHECK(!g.petRecord().armed.trojanDivert);
    CHECK(g.livePet().bestDepth[kDarkWebZone] == 7);

    // Arm the Backup Drive again, then swap the egg back in: it must not inherit it.
    useItem(g, "backup_drive");
    CHECK(g.backupShieldArmed());
    char egg[kSaveIdCap];
    std::strncpy(egg, g.operatorRecord().arch.rack[0].id, sizeof(egg));
    enterArchStoredPet(g, egg);
    archConfirmAction(g);
    CHECK(g.petRecord().inEggPhase());
    CHECK(!g.backupShieldArmed());
    CHECK(g.petRecord().grants.restorePoint != RestorePoint::Armed);
}

// v75: the rack fields Pet::stored keeps round-trip, positionally per stored pet, and an
// older record reads as an empty USB port (soak 1) rather than a soak of 0.
void test_save_v75_rack_kept_fields() {
    SaveData a;
    SaveStoredPet p1; std::strcpy(p1.id, "paypup");
    p1.bestDarkWebDepth = 9;
    p1.shieldActive = 1; p1.shieldSpent = 1; p1.yubiSpent = 1;
    p1.usbBranch = static_cast<uint8_t>(BranchOverride::Bad);
    p1.usbSoak = 4; p1.usbHold = 1;
    p1.bootHatchRemainMs = 12345;
    SaveStoredPet p2; std::strcpy(p2.id, "malbear");
    a.op.rack = {p1, p2};

    SaveData b;
    CHECK(deserializeSave(serializeSave(a), b));
    CHECK(b.op.rack.size() == 2);
    if (b.op.rack.size() != 2) return;
    CHECK(b.op.rack[0].bestDarkWebDepth == 9);
    CHECK(b.op.rack[0].shieldActive == 1 && b.op.rack[0].shieldSpent == 1 && b.op.rack[0].yubiSpent == 1);
    CHECK(b.op.rack[0].usbBranch == static_cast<uint8_t>(BranchOverride::Bad));
    CHECK(b.op.rack[0].usbSoak == 4 && b.op.rack[0].usbHold == 1);
    CHECK(b.op.rack[0].bootHatchRemainMs == 12345);
    CHECK(b.op.rack[1].usbSoak == 1 && b.op.rack[1].shieldActive == 0);
}

// A soak is a decision about the PROCESS stage, so it only goes in there: an egg has no
// evolution clock to stretch, and a Script's next boundary is the branch itself.
void test_soak_usb_is_process_stage_only() {
    { Game g{StartMode::Hatched, "malbear"};          // a Script pet
      CHECK(g.pet() && g.pet()->stage == Stage::Script);
      g.inventory().add("sandbox_usb", 1);
      useItem(g, "sandbox_usb");
      CHECK(g.inventory().count("sandbox_usb") == 1);  // refused, kept
      CHECK(g.petRecord().usb.soakFactor == 1); }

    // The branch overrides are NOT stage-gated: arming one on a Process pet is how a
    // player commits to an ending a stage before the branch is reached.
    { Game g{StartMode::Hatched, "paypup"};
      g.inventory().add("bad_usb", 1);
      useItem(g, "bad_usb");
      CHECK(g.petRecord().usb.branch == BranchOverride::Bad); }
}

// Both slots are per-pet state that rides the save, and both come back clamped: an
// unknown branch number reads as no override, and the factor is floored at 1. It
// multiplies the evolution clock AND every XP award, so a 0 on the wire would otherwise
// hand back a pet that can neither evolve nor learn.
void test_save_v60_usb_port_roundtrip() {
    SaveData a;
    std::strcpy(a.active.id, "paypup");
    a.active.generation = 1;
    a.active.usbBranch = static_cast<uint8_t>(BranchOverride::Bad);
    a.active.usbSoak = 4;
    SaveData out;
    CHECK(deserializeSave(serializeSave(a), out));
    CHECK(out.active.usbBranch == static_cast<uint8_t>(BranchOverride::Bad));
    CHECK(out.active.usbSoak == 4);

    // A blob that never carried the tail describes an empty port, not a stalled pet.
    SaveData fresh;
    CHECK(fresh.active.usbBranch == 0);
    CHECK(fresh.active.usbSoak == 1);

    // ...and the round trip through the live game, over a real store: an armed port
    // survives a power cycle, because a soak the player is halfway through paying for
    // must not be handed back by a reboot. The factor is read off the ITEM ROW, unlike
    // the wire value above: that one is an arbitrary number chosen to prove the field
    // survives serialisation, this one is whatever the device actually arms.
    const int deepSoak = itemEvolveSoakFactor(*ContentRegistry::embedded().item("hypervisor_usb"));
    CHECK(deepSoak > 1);
    MemSaveStore store;
    {
        Game g{StartMode::Hatched, "paypup", &store};
        g.inventory().add("hypervisor_usb", 1);
        g.inventory().add("bad_usb", 1);
        useItem(g, "hypervisor_usb");
        useItem(g, "bad_usb");                                 // refused: the port is shut
        CHECK(g.petRecord().usb.soakFactor == deepSoak);
        CHECK(g.petRecord().usb.branch == BranchOverride::None);
        g.tick(kSaveAutosaveMs + kHeartbeatMs);
    }
    {
        Game g{StartMode::Hatched, "paypup", &store};
        CHECK(g.petRecord().usb.soakFactor == deepSoak);
        CHECK(g.inventory().count("bad_usb") == 1);   // refused, so still in the bag
    }
}

// No Bits path reaches a recipe. The SHOP sells the MERGE HUB and nothing that
// happens inside it: a recipe is won off a Decryptogram, so the only thing a full
// wallet can do about cooking is buy the kitchen.
void test_recipes_are_not_for_sale_at_any_price() {
    Game g{StartMode::Hatched};
    g.liveOperator().bits = 99999;
    for (int i = 0; i < kRigUpgradeCount; ++i)
        CHECK(std::strncmp(kRigUpgrades[i].id, "recipe_", 7) != 0);
    // Buy out the whole storefront; the kitchen stays empty.
    for (int i = 0; i < kRigUpgradeCount; ++i) g.buyRigUpgrade(i);
    CHECK(g.rig().owned(kRigRowMergeHub));
    for (int i = 0; i < kMergeRecipeCount; ++i) CHECK(!g.recipeOwned(i));
}

// A recipe can't be handed over before there is anywhere to cook it: the prize ladder
// steps over one whose MERGE HUB hasn't been built, and comes back to it later.
void test_recipes_wait_on_the_merge_hub() {
    Game g{StartMode::Hatched};
    for (int i = 0; i < kMergeRecipeCount; ++i) CHECK(!g.recipeGrantable(i));
    CHECK(!g.rig().owned(kRigRowMergeHub));

    g.liveOperator().bits = 99999;
    g.buyRigUpgrade(kRigRowMergeHub);
    CHECK(g.rig().owned(kRigRowMergeHub));
    CHECK(g.recipeGrantable(0));   // the hub is what it was waiting on
}

// The second gate (MergeRecipe::requiresItems): the Browns recipes want the operator
// to have HELD both dishes, not just to own the hub. Moor-to-Moor stocks them, so the
// ladder won't teach the method for a dish nobody has met. It's an ever-held record
// (OperatorShelves::itemCollected), so meeting a dish and then eating it still counts, which is
// the whole reason the gate reads that and not the current bag.
void test_browns_recipes_wait_on_meeting_both_dishes() {
    Game g{StartMode::Hatched};
    g.liveOperator().bits = 99999;
    g.buyRigUpgrade(kRigRowMergeHub);

    int brownsRecipe = -1;
    for (int i = 0; i < kMergeRecipeCount; ++i)
        if (std::strcmp(kMergeRecipes[i].outputId, "hashed_browns") == 0) brownsRecipe = i;
    CHECK(brownsRecipe >= 0);

    // The collected-items record is folded in by the achievement sweep, which is
    // throttled: walk the clock past its interval rather than by a millisecond.
    // Game::tick takes an ABSOLUTE timestamp, so the cursor has to advance.
    uint32_t now = 0;
    auto settle = [&] { now += kAchSweepIntervalMs + 1; g.tick(now); };

    CHECK(!g.recipeGrantable(brownsRecipe));   // never met either dish

    // One of the two isn't enough: the row names both.
    g.inventory().add("hashed_browns", 1);
    settle();
    CHECK(g.operatorRecord().shelves.itemCollected("hashed_browns"));
    CHECK(!g.recipeGrantable(brownsRecipe));

    g.inventory().add("salted_hashed_browns", 1);
    settle();
    CHECK(g.operatorRecord().shelves.itemCollected("salted_hashed_browns"));
    // Eat the evidence: a met dish stays met.
    g.inventory().remove("hashed_browns", 1);
    g.inventory().remove("salted_hashed_browns", 1);
    CHECK(g.recipeGrantable(brownsRecipe));
}

// The recipes a device knows survive a power cycle: they are player-level, like the
// rig levels beside them, and a lifecycle doesn't cost the operator their cooking.
void test_recipes_persist() {
    MemSaveStore store;
    {
        Game g{StartMode::Hatched, "malbear", &store};
        g.grantRecipe(0);
        g.grantRecipe(3);
        g.tick(kSaveAutosaveMs + kHeartbeatMs);   // autosave
    }
    Game g2(StartMode::Hatched, "paypup", &store);
    CHECK(g2.recipeOwned(0));
    CHECK(g2.recipeOwned(3));
    CHECK(!g2.recipeOwned(1));
    CHECK(!g2.recipeOwned(2));
}

// Whatever the player spends or wins asks for its own save, so pulling the power soon after
// does not undo it. A bag that waits for the periodic autosave can be spent twice.
void test_every_spend_is_saved_at_once() {
    const auto recipe = [] {
        int i = 0;
        while (std::strcmp(kMergeRecipes[i].outputId, "hashed_browns") != 0) ++i;
        return i;
    };
    struct Spend { const char* what; void (*ready)(Game&, int); void (*act)(Game&, int); };
    const Spend spends[] = {
        {"eat", [](Game& g, int) { useItem(g, "dyno_nuggets"); },
         [](Game& g, int) { useItem(g, "dyno_nuggets"); }},
        {"buff", [](Game&, int) {}, [](Game& g, int) { useItem(g, "restore_point"); }},
        {"cache", [](Game& g, int) { g.inventory().add("sealed_cache_common", 1); },
         [](Game& g, int) { openCache(g, "sealed_cache_common"); }},
        {"stack", [](Game& g, int) { g.inventory().add("sealed_cache_common", 3); },
         [](Game& g, int) { bulkOpenCaches(g, "sealed_cache_common"); }},
        {"craft", [](Game& g, int r) {
             g.grantRecipe(r);
             for (const RecipeInput& in : kMergeRecipes[r].inputs)
                 g.inventory().add(in.id, 2 * in.qty);
             g.craftRecipe(r);   // a dish met for the first time is saved for that alone
         }, [](Game& g, int r) { g.craftRecipe(r); }},
        {"recipe", [](Game&, int) {}, [](Game& g, int r) { g.grantRecipe(r); }},
        {"upgrade", [](Game& g, int) { g.liveOperator().bits = 99999; },
         [](Game& g, int) { g.buyRigUpgrade(kRigRowBulkOpen); }},
    };
    for (const Spend& s : spends) {
        MemSaveStore store;
        Game g{StartMode::Hatched, "paypup", &store};
        s.ready(g, recipe());
        // Long enough for getting ready to have paid whatever achievements it earned.
        for (uint32_t i = 1; i <= 3; ++i) g.tick(i * (kAchSweepIntervalMs + kHeartbeatMs));
        g.saveNow();
        CHECK(!g.saveSchedule().dirty());
        // Asked at once: the next tick's sweeps can dirty the save for reasons of their own.
        s.act(g, recipe());
        if (!g.saveSchedule().dirty()) std::printf("  %s does not ask for a save\n", s.what);
        CHECK(g.saveSchedule().dirty());
    }
}

// USE on a page whose last item is gone does nothing: the page stays up, the effect does not.
void test_a_spent_item_cannot_be_used_again() {
    Game g{StartMode::Hatched};
    const int held = g.inventory().count("dyno_nuggets");
    g.inventory().remove("dyno_nuggets", held);
    g.model().setHunger(10);
    useItem(g, "dyno_nuggets");
    CHECK(g.model().hunger() == 10 && g.nav() != Game::Nav::ModalFeeding);
}

// A Decryption Key ends a Lockout on the spot: spent, and the pet no longer locked out.
void test_a_key_ends_a_lockout() {
    Game g{StartMode::Hatched};
    g.model().setHunger(0);
    g.tick(kHeartbeatMs);
    CHECK(g.nav() == Game::Nav::ModalLockout);
    const int keys = g.inventory().count("decrypt_key");
    g.useItem(*g.content().item("decrypt_key"), ItemUseFrom::Lockout);
    CHECK(g.inventory().count("decrypt_key") == keys - 1);
    CHECK(!g.petRecord().armed.lockoutActive && g.nav() == Game::Nav::Idle);
    CHECK(g.model().hunger() > 0);
}

// v51: the owned-recipe set outgrew the u32 it used to be. A recipe whose wire is at
// or past 32 is exactly the case the old field could not express, so it is the one worth
// round-tripping; and the u32 still has to carry the low wires, because a device that
// rolls back to a v31..v50 build must keep the recipes that build can name.
void test_recipes_past_the_legacy_mask_persist() {
    int lowIdx = -1, highIdx = -1;
    for (int i = 0; i < kMergeRecipeCount; ++i) {
        if (kMergeRecipes[i].wire < 32 && lowIdx < 0) lowIdx = i;
        if (kMergeRecipes[i].wire >= 32 && highIdx < 0) highIdx = i;
    }
    CHECK(lowIdx >= 0 && highIdx >= 0);          // the table has both sides of the line

    MemSaveStore store;
    {
        Game g{StartMode::Hatched, "malbear", &store};
        g.grantRecipe(lowIdx);
        g.grantRecipe(highIdx);
        g.tick(kSaveAutosaveMs + kHeartbeatMs);
    }
    Game g2(StartMode::Hatched, "paypup", &store);
    CHECK(g2.recipeOwned(lowIdx));
    CHECK(g2.recipeOwned(highIdx));         // the bit the u32 had no room for

    // What the blob itself says: the full set in the bitset, the low wires mirrored into
    // the legacy field, and nothing above wire 31 pretending to fit there.
    SaveData d{};
    CHECK(deserializeSave(store.bytes(), d));
    const int lowWire = kMergeRecipes[lowIdx].wire;
    CHECK((d.op.recipesUnlocked & (1u << lowWire)) != 0);
    CHECK(static_cast<int>(d.op.recipeOwned.size()) == kMergeRecipeWireBytes);
    const int highWire = kMergeRecipes[highIdx].wire;
    CHECK((d.op.recipeOwned[highWire / 8] & (1u << (highWire % 8))) != 0);
}

// A recipe consumes every ingredient it names, not just the first two: Hashed Browns
// takes four. The craft is gated on ALL of them, so being short on the last one is
// refused exactly like being short on the first.
void test_four_ingredient_recipe_consumes_all_inputs() {
    Game g{StartMode::Hatched};
    int idx = -1;
    for (int i = 0; i < kMergeRecipeCount; ++i)
        if (std::strcmp(kMergeRecipes[i].outputId, "hashed_browns") == 0) idx = i;
    CHECK(idx >= 0);
    const MergeRecipe& r = kMergeRecipes[idx];
    for (const RecipeInput& in : r.inputs) CHECK(in.id != nullptr);
    CHECK(std::size(r.inputs) == 4);

    g.liveOperator().bits = 99999;
    g.buyRigUpgrade(kRigRowMergeHub);
    g.inventory().add("hashed_browns", 1);
    g.inventory().add("salted_hashed_browns", 1);
    g.tick(kAchSweepIntervalMs + 1);   // the sweep records both as met
    g.grantRecipe(idx);

    // Three of the four in the bag: still refused, nothing consumed.
    for (int i = 0; i < 3; ++i) g.inventory().add(r.inputs[i].id, r.inputs[i].qty);
    CHECK(!g.recipeCraftable(idx));
    g.craftRecipe(idx);
    CHECK(g.inventory().count(r.inputs[0].id) == r.inputs[0].qty);

    const int before = g.inventory().count("hashed_browns");
    g.inventory().add(r.inputs[3].id, r.inputs[3].qty);
    CHECK(g.recipeCraftable(idx));
    const int cooked = g.operatorRecord().tallies.mergesCooked;
    g.craftRecipe(idx);
    CHECK(g.operatorRecord().tallies.mergesCooked == cooked + 1);
    CHECK(std::strncmp(g.log().at(0).text, r.logText, sizeof(LogEntry::text) - 1) == 0);
    CHECK(g.inventory().count("hashed_browns") == before + r.outputQty);
    for (const RecipeInput& in : r.inputs)
        if (in.id) CHECK(g.inventory().count(in.id) == 0);   // all four spent

    // The ingredients alone cook nothing: the recipe has to have been won.
    Game unwon{StartMode::Hatched};
    for (const RecipeInput& in : r.inputs) unwon.inventory().add(in.id, in.qty);
    CHECK(!unwon.recipeCraftable(idx));
}

// Polltatoes (ItemEffect::Kind::HungerStacking): a run of stacking foods pays
// magnitude x how many have been eaten since the last Hunger point lost to decay,
// counting the current bite. Eaten alone it is worth exactly its magnitude.
void test_stacking_food_run_climbs_then_resets_on_decay() {
    Game g{StartMode::Hatched};
    g.inventory().add("polltatoes", 8);
    // Well clear of the 100 ceiling so every gain is observable, and clear of the
    // Lockout floor so the feed path isn't resolving a crisis instead.
    g.model().setHunger(40);

    int last = g.model().hunger();
    for (int expect = 1; expect <= 3; ++expect) {
        useItem(g, "polltatoes");
        CHECK(g.model().hunger() - last == expect);   // 1, then 2, then 3
        last = g.model().hunger();
    }

    // A Hunger point lost to passive decay ends the run: the next one is worth 1
    // again, not 5. Long enough for at least one decay step, and we re-level Hunger
    // afterwards so the assertion measures the bite alone.
    g.tick(kHungerMinutesPerPoint * 60u * 1000u);
    g.model().setHunger(40);
    useItem(g, "polltatoes");
    CHECK(g.model().hunger() - 40 == 1);
}

// Every id named in a loot/reward pool has to resolve to a real item with a positive
// draw weight. A typo'd id would otherwise cost that entry silently (the pool would
// still draw, just never that row).
void test_loot_pools_resolve_and_carry_weight() {
    ContentRegistry r = ContentRegistry::embedded();
    auto checkPool = [&r](const LootEntry* pool, int n) {
        for (int i = 0; i < n; ++i) {
            const ItemDef* d = r.item(pool[i].id);
            if (!d) std::printf("  UNRESOLVED POOL ENTRY: %s\n", pool[i].id);
            CHECK(d != nullptr);
            CHECK((pool[i].weight > 0 ? pool[i].weight : itemDropWeight(*d)) > 0);
        }
    };
    checkPool(kLootPool, kLootPoolCount);
    for (const ItemDef* c : r.allItems()) checkPool(c->cache.pool, c->cache.poolSize);

    // The resolver's two arms: a row that names its own weight reports it; one that
    // doesn't falls back to its rarity's default.
    CHECK(itemDropWeight(*r.item("spam")) == 90);          // names its own
    CHECK(itemDropWeight(*r.item("boolean_cubes")) ==
          kItemRarityDropWeight[static_cast<int>(ItemDef::Rarity::Common)]);
}

// Paying takes the whole price or nothing, so a balance never goes below zero.
void test_spending_bits_pays_in_full_or_not_at_all() {
    Operator op;
    op.bits = 50;
    CHECK(!op.canAfford(51) && !op.spend(51));
    CHECK(op.bits == 50);
    CHECK(op.canAfford(50) && op.spend(50));
    CHECK(op.bits == 0);
    CHECK(!op.spend(1) && op.spend(0));
    CHECK(op.bits == 0);
}

// Resolving by paying Bits clears the crisis before the timer expires.
void test_lockout_resolve_pay() {
    Game g{StartMode::Hatched};
    g.model().setHunger(0);
    g.tick(kHeartbeatMs);
    CHECK(g.operatorRecord().bits == kStartBits);
    g.onButton(press(Button::A));                    // toggle to Pay Bits
    g.onButton(press(Button::B));                    // pay
    CHECK(!g.petRecord().armed.lockoutActive && g.nav() == Game::Nav::Idle);
    // Resolving also EARNS SURVIVED_LOCKOUT, which pays its own Bits: read the amount
    // off the achievement row rather than restating it, so retuning the reward doesn't
    // break this gate.
    CHECK(g.operatorRecord().bits ==
          kStartBits - kLockoutBitsCost + achBitsReward(ach::kSurvivedLockout));
    CHECK(g.model().hunger() == kLockoutRecoveryHunger);
}

// Resolving via the Lockout ITEMS escape hatch (feed a food).
void test_lockout_resolve_feed() {
    Game g{StartMode::Hatched};
    g.model().setHunger(0);
    g.tick(kHeartbeatMs);
    CHECK(g.nav() == Game::Nav::ModalLockout);
    g.onButton(press(Button::B));                    // "Open Items" (lockout ctx)
    CHECK(g.nav() == Game::Nav::Submenu);
    g.onButton(press(Button::B));                    // open the top food detail
    CHECK(g.nav() == Game::Nav::Detail);
    g.onButton(press(Button::B));                    // Use food -> feeding modal
    CHECK(g.nav() == Game::Nav::ModalFeeding);
    CHECK(!g.petRecord().armed.lockoutActive);                        // the crisis is already off
    // The deadline is disarmed: ticking well past it adds NO further mistake. The one
    // "went hungry" +1 (charged when Hunger hit 0) stands: the intended new cost.
    g.tick(kLockoutDurationMs + 10000);
    CHECK(g.model().careMistakes() == kWentHungryMistakes);
    g.onButton(press(Button::B));                    // dismiss -> resolves lockout
    CHECK(!g.petRecord().armed.lockoutActive && g.nav() == Game::Nav::Idle);
    CHECK(g.model().hunger() > 0);
}

// A fifth error that lands as the Lockout fires leaves a pet the Lockout cannot save:
// feeding clears the crisis, not the failing. The screen leads with the failing clock
// instead of FEED IT NOW, and its feed row says which feeding would help (the
// Yubi-Cookie), or that none will.
void test_lockout_tells_the_truth_when_failing() {
    Game g{StartMode::Hatched};
    g.model().setCareMistakes(kCareDying - 1);
    g.model().setHunger(0);
    uint32_t t = 0;
    g.tick(t += kHeartbeatMs);                        // Lockout fires: "went hungry" is the fifth
    CHECK(g.nav() == Game::Nav::ModalLockout);
    g.tick(t += kHeartbeatMs);                        // ...and the failing window arms
    CHECK(g.model().careBranch() == CareBranch::Dying);
    const int32_t left = g.petRecord().failingLeftMs();
    CHECK(left > 0 && left <= static_cast<int32_t>(kCsfDyingGraceMs));
    CHECK(!g.yubiReady());
    Framebuffer plain(kActiveW, kActiveH), failing(kActiveW, kActiveH);
    LockoutView lv;
    lv.secondsLeft = 20;
    lv.remainFrac = 0.5f;
    lv.bitsCost = kLockoutBitsCost;
    drawLockoutModal(plain, lv);
    g.render(failing);
    CHECK(regionDiffers(plain, failing, 0, 130, kActiveW, 160));   // headline + feed row
    g.inventory().add("yubi_cookie", 1);
    CHECK(g.yubiReady() && g.yubiWouldSave());
    CHECK(textWidth("FAILING - 29:59 LEFT") <= kActiveW - 2 * kMargin);
    CHECK(textWidth("FEED THE YUBI-COOKIE") <= kActiveW - kMargin - 10);
    CHECK(textWidth("B: FEED THE YUBI-COOKIE") <= kActiveW);

    // With a cookie that would save it, the feed row feeds THAT, straight away: the
    // Lockout clears, the pet drops back under the line, and the failing clock stops.
    g.onButton(press(Button::B));
    CHECK(g.nav() == Game::Nav::ModalFeeding);
    CHECK(!g.petRecord().armed.lockoutActive);
    CHECK(g.model().careMistakes() == kCareDying - 1);
    CHECK(g.inventory().count("yubi_cookie") == 0);
    g.onButton(press(Button::B));                     // dismiss the feeding modal
    g.tick(t += kHeartbeatMs);
    CHECK(g.nav() == Game::Nav::Idle && g.petRecord().failingLeftMs() == -1);

    // The habitat offers it too: a failing pet at idle, B feeds the cookie.
    Game h{StartMode::Hatched};
    h.model().setCareMistakes(kCareDying);
    h.inventory().add("yubi_cookie", 1);
    uint32_t u = 0;
    h.tick(u += kHeartbeatMs);
    CHECK(h.nav() == Game::Nav::Idle && h.yubiWouldSave());
    h.onButton(press(Button::B));
    CHECK(h.nav() == Game::Nav::ModalFeeding);
    CHECK(h.model().careMistakes() == kCareDying - 1);

    // ...and only when it saves the pet: one short of failing, B does nothing to the bag.
    Game ok{StartMode::Hatched};
    CHECK(ok.petRecord().failingLeftMs() == -1);                  // not failing: no clock
    ok.model().setCareMistakes(kCareDying - 1);
    ok.inventory().add("yubi_cookie", 1);
    CHECK(!ok.yubiWouldSave());
    ok.onButton(press(Button::B));
    CHECK(ok.nav() == Game::Nav::Idle);
    CHECK(ok.inventory().count("yubi_cookie") == 1);
}

// WHILE YOU WERE AWAY: a Lockout that fired and expired with nobody there is reported
// on the first press after a long quiet (that press is spent on the summary), and only
// then. A short quiet, or a long one in which nothing happened, opens nothing.
void test_away_summary_reports_what_was_missed() {
    const auto hasRow = [](const std::vector<AwayRow>& rows, const char* label) {
        for (const AwayRow& r : rows)
            if (std::strcmp(r.label, label) == 0) return true;
        return false;
    };
    uint32_t t = 0;
    Game g{StartMode::Hatched};
    g.enableAwayDigest();
    g.model().setHunger(0);
    g.tick(t += kHeartbeatMs);                          // Lockout fires, nobody there
    CHECK(g.nav() == Game::Nav::ModalLockout);
    g.tick(t += kLockoutDurationMs + kHeartbeatMs);     // ...and expires
    CHECK(g.nav() == Game::Nav::Idle);
    g.tick(t += kAwayDigestMs);                         // a long, quiet absence
    g.onButton(press(Button::A));
    CHECK(g.nav() == Game::Nav::AwayDigest);            // the press went to the summary
    const std::vector<AwayRow> rows = g.awayRows();
    CHECK(hasRow(rows, "WENT HUNGRY") && hasRow(rows, "LOCKOUTS MISSED") &&
          hasRow(rows, "ERRORS"));
    for (const AwayRow& r : rows)
        CHECK(textWidth(r.label) + textWidth(r.value) + 8 <= kActiveW - 2 * kMargin);
    Framebuffer fb(kActiveW, kActiveH);
    g.render(fb);
    CHECK(hasDarkInk(fb, 0, 0, kActiveW, kActiveH));
    g.tick(t += kAutoDefocusMs);                        // unread, it puts itself away
    CHECK(g.nav() == Game::Nav::Idle);
    g.onButton(press(Button::A));
    CHECK(g.nav() == Game::Nav::Cursor);                // spent: the next press is a press

    // Something happened, but the player was here a moment ago: no summary.
    Game h{StartMode::Hatched};
    h.enableAwayDigest();
    h.onButton(press(Button::A));                       // present at t = 0
    h.onButton(press(Button::C));
    h.model().setHunger(0);
    uint32_t u = 0;
    h.tick(u += kHeartbeatMs);
    h.tick(u += kLockoutDurationMs + kHeartbeatMs);
    h.tick(u += kAutoDefocusMs);
    h.onButton(press(Button::A));
    CHECK(h.nav() != Game::Nav::AwayDigest);

    // A long quiet in which nothing happened: no summary either.
    Game q{StartMode::Hatched};
    q.enableAwayDigest();
    q.model().setHunger(100);
    q.tick(kAwayDigestMs + kHeartbeatMs);
    q.onButton(press(Button::A));
    CHECK(q.nav() == Game::Nav::Cursor);
}

// An empty larder says where food comes from. The ITEMS list opens on a notice, the
// hungry pet's "!" moves from ITEMS (which cannot help) to EXPL (where food is found),
// and a Lockout with nothing to feed opens on its Bits row with the feed row naming
// the walk. A bag of nothing but ingredients counts as empty: they feed a token amount.
void test_food_signpost_when_the_bag_has_no_meal() {
    const ContentRegistry& reg = ContentRegistry::embedded();
    const auto bitOf = [](SubmenuId id) {
        for (int i = 0; i < kCarouselSlots; ++i)
            if (carouselSlots()[i].id == id) return 1u << i;
        return 0u;
    };
    const auto stripMeals = [&](Game& g) {
        for (const ItemDef* d : reg.allItems())
            if (d->type == ItemDef::Type::Food && !itemIsRecipeIngredient(d->id))
                g.inventory().remove(d->id, g.inventory().count(d->id));
    };
    unsigned att = 0, urg = 0;

    Game g{StartMode::Hatched};
    g.model().setHunger(kHungerCautionMax);
    g.model().setFragmentation(10);
    g.careAttention(att, urg);
    CHECK(att == bitOf(SubmenuId::Items));             // meals in the bag: feed it
    CHECK(buildInventoryRows(reg, g.inventory())[0].kind != RowKind::Notice);

    stripMeals(g);
    CHECK(!inventoryHoldsMeal(reg, g.inventory()));
    g.careAttention(att, urg);
    CHECK(att == bitOf(SubmenuId::Expl));              // nothing to feed: go find some
    const std::vector<InvRow> rows = buildInventoryRows(reg, g.inventory());
    CHECK(rows[0].kind == RowKind::Notice &&
          std::strcmp(rows[0].label, kNoMealNotice) == 0);
    CHECK(textWidth(kNoMealNotice) <= kActiveW - 2 * kMargin);

    // A Lockout still opens on FEED while anything at all can resolve it (the starting
    // ingredients can), and on PAY once nothing can.
    {
        Game h{StartMode::Hatched};
        stripMeals(h);
        h.model().setHunger(0);
        h.tick(kHeartbeatMs);
        CHECK(h.lockoutFoodHeld());
        h.onButton(press(Button::B));                  // FEED IT -> the lockout list
        CHECK(h.nav() == Game::Nav::Submenu);
    }
    {
        Game h{StartMode::Hatched};
        for (const ItemDef* d : reg.allItems())
            if (itemResolvesLockout(*d)) h.inventory().remove(d->id, h.inventory().count(d->id));
        h.model().setHunger(0);
        h.tick(kHeartbeatMs);
        CHECK(h.nav() == Game::Nav::ModalLockout);
        CHECK(!h.lockoutFoodHeld());
        h.onButton(press(Button::B));                  // B on the focused row: PAY
        CHECK(!h.petRecord().armed.lockoutActive && h.nav() == Game::Nav::Idle);
    }
}

// A sealed cache opens only in the Hacker VAULT, but the bag still shows it: ALL
// lists it in a CACHES group that names where it goes, every narrower filter leaves it
// out, and the first one held earns a card on the next summon that teaches the chord to
// the Hacker face (the one screen that can use it), and the walk's catch on that chord.
void test_caches_listed_and_first_cache_card() {
    const ContentRegistry& reg = ContentRegistry::embedded();
    const ItemDef* cache = nullptr;
    for (const ItemDef* d : reg.allItems())
        if (d->use == ItemDef::Use::OpenContainer) { cache = d; break; }
    CHECK(cache != nullptr);
    if (!cache) return;

    Game g{StartMode::Hatched};
    g.inventory().add(cache->id, 2);
    bool header = false, row = false;
    for (const InvRow& r : buildInventoryRows(reg, g.inventory())) {
        if (isHeading(r.kind) && std::strcmp(r.label, "CACHES - OPEN IN VAULT") == 0) header = true;
        if (!isHeading(r.kind) && r.def == cache) row = true;
    }
    CHECK(header && row);
    for (ItemFilter f : {ItemFilter::Food, ItemFilter::Quest, ItemFilter::Keys,
                         ItemFilter::Tools, ItemFilter::Buffs})
        for (const InvRow& r : buildInventoryRows(reg, g.inventory(), ItemOrder::ByGroup, f))
            CHECK(r.def != cache);
    useItem(g, cache->id);                         // pet-side: still refused
    CHECK(g.inventory().count(cache->id) == 2);

    g.liveOperator().reveals.tipsSeen = {};
    for (Tip k : {Tip::CareFed, Tip::CareFrag, Tip::CareHappy,
                        Tip::FirstError, Tip::NearTheLine})
        g.markTipSeen(k);
    g.onButton(press(Button::A));
    CHECK(g.nav() == Game::Nav::TipCard && g.tipCardScreen().tip() == Tip::FirstCache);
    for (const ProseRow& r : g.tipCardRows()) CHECK(!r.body.atCap());
    CHECK(textWidth("CACHES - OPEN IN VAULT") <= kActiveW - 2 * kMargin);
}

// Grayscale gate: the focused ITEMS row's cursor marker reads without colour.
void test_items_grayscale() {
    ContentRegistry r = ContentRegistry::embedded();
    Inventory inv = Inventory::starting();
    auto rows = buildInventoryRows(r, inv, ItemOrder::ByGroup);
    const int cur = firstSelectableRow(rows);        // first FOOD row (v=1)
    Framebuffer fb(kActiveW, kActiveH);
    ItemsListView v;
    v.cursor = cur;
    drawItemsList(fb, rows, v);
    // The claim is that the MARKER reads against the selection band it sits on, with
    // no colour: probe the cursor triangle at x=9 against the bare band two columns
    // left of it, on the same row. Comparing against a different ROW is what a probe
    // must not do: a group header draws its label from the left margin too, so the
    // "empty" row is only empty until the inventory shifts under it.
    int drawnRow = 0;
    for (int i = 0, v = 0; i < static_cast<int>(rows.size()); ++i) {
        if (i == cur) { drawnRow = v; break; }
        ++v;
    }
    const int rowY = kItemsRowTop + drawnRow * 28 + 13;
    CHECK(luminance(fb.get(9, rowY)) - luminance(fb.get(5, rowY)) > 0.3f);
}

// Decryption Hatch (egg-at-idle) ------------------------------

// TIRAMISUDO IS THE ONE FOOD THAT UPGRADES THE PET EATING IT. The first helping
// permanently shortens this pet's Bandwidth regen; every helping after it is an
// ordinary (very good) pudding that tops the pool up instead. Both halves are asserted
// here because the second is what stops the upgrade from being farmable.
void test_tiramisudo_upgrades_once_then_feeds() {
    Game g{StartMode::Hatched};
    CHECK(g.petRecord().upgrades.bandwidthRegenMinutes() == kBandwidthRegenMinutesPerPoint);

    g.inventory().add("tiramisudo", 2);
    g.setBandwidth(0);
    useItem(g, "tiramisudo");
    CHECK(g.bandwidth() == 1);                       // its other half, paid on the plate
    CHECK(g.petRecord().upgrades.bandwidthRegenMin > 0);
    // The shave is the magnitude on the item's own row, not a number this test knows.
    const ItemDef* d = ContentRegistry::embedded().item("tiramisudo");
    CHECK(d);
    int shave = 0;
    for (const ItemEffect& e : d->effects)
        if (e.kind == ItemEffect::Kind::BandwidthRegenBonusMin) shave = e.magnitude;
    CHECK(shave > 0);
    CHECK(g.petRecord().upgrades.bandwidthRegenMinutes() == kBandwidthRegenMinutesPerPoint - shave);

    // A second helping doesn't stack the upgrade: the pet already has root.
    const uint32_t after = g.petRecord().upgrades.bandwidthRegenMinutes();
    useItem(g, "tiramisudo");
    CHECK(g.petRecord().upgrades.bandwidthRegenMinutes() == after);
}

// The shave is real time, not a readout: the regen loop hands back a point sooner for
// an upgraded pet than the shared interval would.
void test_tiramisudo_regen_actually_runs_faster() {
    Game g{StartMode::Hatched};
    g.setBandwidth(g.bandwidth() - 1);
    const int low = g.bandwidth();
    CHECK(low < g.rig().bandwidthMax());

    g.inventory().add("tiramisudo", 1);
    useItem(g, "tiramisudo");
    // Wind the clock to just past the UPGRADED interval but short of the shared one,
    // so only a pet that was actually upgraded has regenerated by now. (The pudding's
    // own +1 Bandwidth already landed above, hence measuring from here.)
    const int before = g.bandwidth();
    const uint32_t upgraded = g.petRecord().upgrades.bandwidthRegenMinutes() * 60u * 1000u;
    CHECK(upgraded < kBandwidthRegenMinutesPerPoint * 60u * 1000u);
    g.tick(upgraded + 1000);
    CHECK(g.bandwidth() > before || before == g.rig().bandwidthMax());
}

// The upgrade belongs to the CREATURE, so the rack keeps it: a pet stored and deployed
// again comes back rooted, and the pet that took its place does not inherit it.
void test_tiramisudo_upgrade_survives_the_rack() {
    Game g{StartMode::Hatched, "paypup"};
    g.inventory().add("tiramisudo", 1);
    useItem(g, "tiramisudo");
    CHECK(g.petRecord().upgrades.bandwidthRegenMin > 0);
    // Using a food parks on the feeding modal; the ARCH walk below starts from the
    // carousel, so back out first. Bounded, so a nav change can't hang the gate.
    for (int i = 0; i < 4 && g.nav() != Game::Nav::Idle; ++i)
        tapC(g);

    g.stockRack("cryptoshell");
    enterArchStoredPet(g, "cryptoshell");
    archConfirmAction(g);                        // CryptoShell in, Paypup frozen
    CHECK(g.pet() && std::strcmp(g.pet()->id, "cryptoshell") == 0);
    CHECK(g.petRecord().upgrades.bandwidthRegenMin == 0);   // the incoming pet was never fed one

    // Swap back: Paypup returns with what it ate.
    enterArchStoredPet(g, "paypup");
    archConfirmAction(g);
    CHECK(g.pet() && std::strcmp(g.pet()->id, "paypup") == 0);
    CHECK(g.petRecord().upgrades.bandwidthRegenMin > 0);
}

// v50: the upgrade round-trips for the active pet AND for a pet on the shelf.
void test_save_v50_bandwidth_regen_upgrade() {
    SaveData a;
    std::strcpy(a.active.id, "paypup");
    a.active.generation = 1;
    a.active.bandwidthRegenBonusMin = 1;
    SaveStoredPet stored;
    std::strcpy(stored.id, "cryptoshell");
    stored.bandwidthRegenBonusMin = 1;
    a.op.rack.push_back(stored);
    a.op.rack.push_back(SaveStoredPet{});          // an un-upgraded shelf-mate

    SaveData out;
    CHECK(deserializeSave(serializeSave(a), out));
    CHECK(out.active.bandwidthRegenBonusMin == 1);
    CHECK(out.op.rack.size() == 2);
    CHECK(out.op.rack[0].bandwidthRegenBonusMin == 1);
    CHECK(out.op.rack[1].bandwidthRegenBonusMin == 0);
}

// THE EPIC TIER: the five dishes beyond Tiramisudo that permanently upgrade the pet
// eating them (core/model/pet_upgrades.h). What is asserted here is the shape they all
// share: the grant lands OFF the level, it lands once, and a second helping is a meal.
//
// The dishes are found BY EFFECT rather than named, so retiring or renaming one is a
// content edit and not a test edit: what the gate is protecting is the mechanic.
namespace {

// The item whose row carries `k`, or nullptr. Every Epic grant is on exactly one row,
// which test_every_permanent_grant_is_one_epic_dish below is the gate on.
const ItemDef* dishGranting(ItemEffect::Kind k) {
    for (const ItemDef* d : ContentRegistry::embedded().allItems())
        for (const ItemEffect& e : d->effects)
            if (e.kind == k) return d;
    return nullptr;
}

int countLogLinesContaining(const Game& g, const char* needle) {
    int n = 0;
    for (int i = 0; i < g.log().size(); ++i)
        if (std::strstr(g.log().at(i).text, needle)) ++n;
    return n;
}

const ItemEffect::Kind kStatGrantKinds[kLevelStatCount] = {
    ItemEffect::Kind::StatPointPower, ItemEffect::Kind::StatPointDefense,
    ItemEffect::Kind::StatPointSpeed, ItemEffect::Kind::StatPointHealth};

}  // namespace

// A granted point is NOT a level. It shows up in the pet's total, it does not move
// combatLevel, and it never appears in statPoints_, which is the whole reason a
// Rollback cannot reach it (test_rollback_cannot_shed_a_granted_point below).
void test_epic_dish_grants_an_off_level_stat_point() {
    for (int stat = 0; stat < kLevelStatCount; ++stat) {
        const ItemDef* d = dishGranting(kStatGrantKinds[stat]);
        CHECK(d);
        if (!d) continue;
        // Epic is the tier the permanent grants are reserved to, and the dish has to be
        // COOKED: nothing sells one, which is what makes the recipe the payoff.
        CHECK(d->rarity == ItemDef::Rarity::Epic);
        CHECK(d->type == ItemDef::Type::Food);

        Game g{StartMode::Hatched, "paypup"};
        CHECK(g.petRecord().statBonusPoint(stat) == 0);
        g.inventory().add(d->id, 2);
        useItem(g, d->id);
        CHECK(g.petRecord().statBonusPoint(stat) == 1);
        // The moment is written down: a once-per-pet upgrade the operator can scroll
        // back to, not just a "FED <dish>" line like every other plate.
        const int loggedGrants = countLogLinesContaining(g, "FOR LIFE");
        CHECK(loggedGrants == 1);
        CHECK(g.petRecord().totalStatPoint(stat) == 1);
        CHECK(g.petRecord().statPoints[stat] == 0);        // not an EARNED point...
        CHECK(g.petRecord().level == 0);               // ...so the level has not moved
        // A second plate does not stack the grant (the pet already has the point),
        // but it is still EATEN rather than refused, which is what stops the dish from
        // becoming a dead row the moment it has paid out (Game::inertGate).
        CHECK(g.inventory().count(d->id) == 1);
        useItem(g, d->id);
        CHECK(g.petRecord().statBonusPoint(stat) == 1);
        CHECK(g.inventory().count(d->id) == 0);
        CHECK(countLogLinesContaining(g, "FOR LIFE") == loggedGrants);  // granted once
    }
}

// The point is real where it matters: a fighter built from a pet that ate the dish is
// stronger than the same pet that did not, by exactly the one point.
void test_granted_stat_point_reaches_combat() {
    const ItemDef* d = dishGranting(ItemEffect::Kind::StatPointHealth);
    CHECK(d);
    if (!d) return;
    Game g0{StartMode::Hatched, "paypup"};
    enterSimBattle(g0);
    const int baseHp = g0.combat().player().maxHealth;

    Game g1{StartMode::Hatched, "paypup"};
    g1.inventory().add(d->id, 1);
    useItem(g1, d->id);
    for (int i = 0; i < 4 && g1.nav() != Game::Nav::Idle; ++i) tapC(g1);
    enterSimBattle(g1);
    const Combatant& pl = g1.combat().player();
    CHECK(pl.maxHealth == baseHp + pl.bodyHealth * kLevelHealthPctPerPoint / 100);
    CHECK(pl.maxHealth > baseHp);                    // the one point is visible
}

// THE PROTECTION. A Rollback sheds an EARNED point and takes the level down with it;
// the granted point is on neither axis, so the pet keeps it all the way down to level 0,
// which is the floor the picker itself refuses to go under.
void test_rollback_cannot_shed_a_granted_point() {
    const ItemDef* d = dishGranting(ItemEffect::Kind::StatPointPower);
    CHECK(d);
    if (!d) return;
    Game g{StartMode::Hatched, "paypup"};
    g.inventory().add(d->id, 1);
    useItem(g, d->id);
    for (int i = 0; i < 4 && g.nav() != Game::Nav::Idle; ++i) tapC(g);
    CHECK(g.petRecord().statBonusPoint(0) == 1);

    // Earn exactly one level, then roll it back off.
    g.addCombatXp(kLevelXpBase);
    CHECK(g.petRecord().level == 1);
    g.inventory().add("rollback", 1);
    useItem(g, "rollback");
    CHECK(g.nav() == Game::Nav::RollbackPicker);
    g.onButton(press(Button::B));
    CHECK(g.petRecord().level == 0);                 // every earned point is gone
    int earned = 0;
    for (int i = 0; i < kLevelStatCount; ++i) earned += g.petRecord().statPoints[i];
    CHECK(earned == 0);
    CHECK(g.petRecord().statBonusPoint(0) == 1);             // ...and the granted one is untouched
    CHECK(g.petRecord().totalStatPoint(0) == 1);

    // With nothing earned left the picker is inert, so there is no second shed that
    // could reach the grant by going negative.
    g.inventory().add("rollback", 1);
    useItem(g, "rollback");
    CHECK(g.nav() != Game::Nav::RollbackPicker);
    CHECK(g.inventory().count("rollback") == 1);  // not consumed
}

// Profilerole's rate is applied at addCombatXp, the one door every XP source comes
// through, so an upgraded pet banks more from the same award.
void test_epic_dish_grants_a_permanent_xp_rate() {
    const ItemDef* d = dishGranting(ItemEffect::Kind::XpRateBonusPct);
    CHECK(d);
    if (!d) return;
    CHECK(d->rarity == ItemDef::Rarity::Epic);
    int rate = 0;
    for (const ItemEffect& e : d->effects)
        if (e.kind == ItemEffect::Kind::XpRateBonusPct) rate = e.magnitude;
    CHECK(rate > 0);

    Game g{StartMode::Hatched, "paypup"};
    CHECK(g.petRecord().upgrades.xpRatePct == 0);
    g.inventory().add(d->id, 2);
    useItem(g, d->id);
    CHECK(g.petRecord().upgrades.xpRatePct == rate);
    // A lump short of the first level, so the whole award stays visible in the bucket.
    const int award = kLevelXpBase / 2;
    g.addCombatXp(award);
    CHECK(g.petRecord().level == 0);
    // The dish was also a meal, so the pet's Bond rides on the same award.
    CHECK(g.petRecord().xp ==
          award + award * (rate * 100 + bondTotalBp(g.petRecord().upgrades)) / 10000);
    CHECK(g.petRecord().xp > award);
    // Second helping: the rate is already the pet's, so it does not compound.
    useItem(g, d->id);
    CHECK(g.petRecord().upgrades.xpRatePct == rate);
}

// The grants belong to the CREATURE, so the rack keeps them and a new egg does not
// inherit them: the same deal Tiramisudo's regen shave gets, asserted over the pair
// that share a save tail with it.
void test_granted_upgrades_survive_the_rack_and_reset_on_a_new_egg() {
    const ItemDef* pw = dishGranting(ItemEffect::Kind::StatPointPower);
    const ItemDef* xp = dishGranting(ItemEffect::Kind::XpRateBonusPct);
    CHECK(pw && xp);
    if (!pw || !xp) return;

    Game g{StartMode::Hatched, "paypup"};
    g.inventory().add(pw->id, 1);
    g.inventory().add(xp->id, 1);
    useItem(g, pw->id);
    for (int i = 0; i < 4 && g.nav() != Game::Nav::Idle; ++i) tapC(g);
    useItem(g, xp->id);
    for (int i = 0; i < 4 && g.nav() != Game::Nav::Idle; ++i) tapC(g);
    CHECK(g.petRecord().statBonusPoint(0) == 1 && g.petRecord().upgrades.xpRatePct > 0);

    g.stockRack("cryptoshell");
    enterArchStoredPet(g, "cryptoshell");
    archConfirmAction(g);
    CHECK(g.pet() && std::strcmp(g.pet()->id, "cryptoshell") == 0);
    // never fed either
    CHECK(g.petRecord().statBonusPoint(0) == 0 && g.petRecord().upgrades.xpRatePct == 0);
    enterArchStoredPet(g, "paypup");
    archConfirmAction(g);
    CHECK(g.pet() && std::strcmp(g.pet()->id, "paypup") == 0);
    // came back with them
    CHECK(g.petRecord().statBonusPoint(0) == 1 && g.petRecord().upgrades.xpRatePct > 0);

    // A new egg is a new pet, so it starts with nothing granted.
    g.resetToHatch();
    pickFirstEggLine(g);
    for (int i = 0; i < kLevelStatCount; ++i) CHECK(g.petRecord().statBonusPoint(i) == 0);
    CHECK(g.petRecord().upgrades.xpRatePct == 0);
}

// v57: the off-level points and the XP rate round-trip for the active pet AND for a
// pet on the shelf, positionally matched the way the v50 tail beside them is.
// v72: the favourite dishes and the rack's palates round-trip, and two stored pets that
// ate the same dish share one dictionary entry rather than each writing the id.
void test_save_v72_rack_palates_and_favourites() {
    SaveData a;
    std::strcpy(a.active.id, "paypup");
    std::strcpy(a.active.favouriteFood, "racelette");
    a.active.favouriteFound = 1;
    SaveStoredPet p1; std::strcpy(p1.id, "cryptoshell");
    p1.foodsEaten = {SaveId{"dyno_nuggets"}, SaveId{"brusshetta"}};
    std::strcpy(p1.favouriteFood, "profilerole");
    SaveStoredPet p2; std::strcpy(p2.id, "malbear");
    p2.foodsEaten = {SaveId{"brusshetta"}};
    p2.favouriteFound = 1;
    SaveStoredPet p3; std::strcpy(p3.id, "paypup");   // nothing eaten, nothing rolled
    a.op.rack = {p1, p2, p3};

    SaveData b;
    const std::vector<uint8_t> blob = serializeSave(a);
    CHECK(deserializeSave(blob, b));
    CHECK(std::strcmp(b.active.favouriteFood, "racelette") == 0 && b.active.favouriteFound == 1);
    CHECK(b.op.rack.size() == 3);
    if (b.op.rack.size() != 3) return;
    CHECK(b.op.rack[0].foodsEaten.size() == 2);
    CHECK(std::strcmp(b.op.rack[0].favouriteFood, "profilerole") == 0);
    CHECK(b.op.rack[0].favouriteFound == 0);
    CHECK(b.op.rack[1].foodsEaten.size() == 1 &&
          std::strcmp(b.op.rack[1].foodsEaten[0].id, "brusshetta") == 0);
    CHECK(b.op.rack[1].favouriteFood[0] == '\0' && b.op.rack[1].favouriteFound == 1);
    CHECK(b.op.rack[2].foodsEaten.empty());

    // The shared dish is written once: one more meal on the second pet of a dish the
    // first already ate costs a bit, not another id cell.
    SaveData c = a;
    c.op.rack[1].foodsEaten.push_back(SaveId{"dyno_nuggets"});
    CHECK(serializeSave(c).size() == blob.size());
}

void test_save_v57_permanent_grants() {
    SaveData a;
    std::strcpy(a.active.id, "paypup");
    a.active.generation = 1;
    for (int i = 0; i < kLevelStatCount; ++i) a.active.statBonus[i] = i;
    a.active.xpRateBonusPct = 25;
    SaveStoredPet stored;
    std::strcpy(stored.id, "cryptoshell");
    stored.statBonus[2] = 1;
    stored.xpRateBonusPct = 25;
    a.op.rack.push_back(stored);
    a.op.rack.push_back(SaveStoredPet{});          // an ungranted shelf-mate

    SaveData out;
    CHECK(deserializeSave(serializeSave(a), out));
    for (int i = 0; i < kLevelStatCount; ++i) CHECK(out.active.statBonus[i] == i);
    CHECK(out.active.xpRateBonusPct == 25);
    CHECK(out.op.rack.size() == 2);
    CHECK(out.op.rack[0].statBonus[2] == 1);
    CHECK(out.op.rack[0].xpRateBonusPct == 25);
    for (int i = 0; i < kLevelStatCount; ++i) CHECK(out.op.rack[1].statBonus[i] == 0);
    CHECK(out.op.rack[1].xpRateBonusPct == 0);
}

// One grant, one dish, one Epic row. The mechanic's scarcity IS the design (a second
// row carrying the same grant would give a player two chances at a once-per-pet upgrade),
// so the roster is held to it here rather than by everyone remembering.
void test_every_permanent_grant_is_one_epic_dish() {
    const ItemEffect::Kind kGrants[] = {
        ItemEffect::Kind::BandwidthRegenBonusMin, ItemEffect::Kind::StatPointPower,
        ItemEffect::Kind::StatPointDefense,       ItemEffect::Kind::StatPointSpeed,
        ItemEffect::Kind::StatPointHealth,        ItemEffect::Kind::XpRateBonusPct};
    for (ItemEffect::Kind k : kGrants) {
        int rows = 0;
        for (const ItemDef* d : ContentRegistry::embedded().allItems()) {
            bool carries = false;
            for (const ItemEffect& e : d->effects)
                if (e.kind == k) { carries = true; CHECK(e.magnitude > 0); }
            if (!carries) continue;
            ++rows;
            CHECK(d->rarity == ItemDef::Rarity::Epic);
            CHECK(itemIsOncePerPetLifetime(*d));    // the 'Pedia's pet page reads this
            // Cooked, never bought: the recipe is the payoff, so no shop lists a price.
            CHECK(d->bitsPrice == 0);
            const int r = recipeIndexByOutput(d->id);
            CHECK(r >= 0);
            if (r < 0) continue;
            // THE THROTTLE. A recipe is permanent once won and has no cooldown, so the
            // only thing limiting how many permanent upgrades a player can hand out is
            // what the dish is made OF. Every Epic method must therefore want at least
            // one ingredient off the scarce shelf (items/pools.h's
            // kRareStapleWalkWeight): without this a six-Common recipe would make the
            // whole tier farmable in an afternoon.
            int scarce = 0;
            for (const RecipeInput& in : kMergeRecipes[r].inputs) {
                if (!in.id) continue;
                const ItemDef* ing = ContentRegistry::embedded().item(in.id);
                CHECK(ing);
                if (ing && ing->rarity >= ItemDef::Rarity::Rare) scarce += in.qty;
            }
            CHECK(scarce >= 1);
        }
        CHECK(rows == 1);
    }
}

// A row that grants something once per pet has to SAY whether this pet has had it:
// nothing else on the ITEMS screens does. The Epic dishes stay perfectly usable once
// spent (they are still food), so there is no gate message to read it off, and the BUFFS
// page only lists what a pet HAS, never what a plate in the bag would still give it.
// lifetimeMark is the one answer both surfaces draw from, so it is what this holds.
void test_lifetime_mark_says_whether_this_pet_has_had_it() {
    Game g{StartMode::Hatched, "paypup"};
    const ContentRegistry& r = ContentRegistry::embedded();

    // An ordinary food has nothing to spend: NEITHER state, so the row draws no mark at
    // all. "No grant" reading the same as "grant already taken" is the failure here.
    const ItemDef* plain = r.item("dyno_nuggets");
    CHECK(plain);
    CHECK(lifetimeMark(*plain, g.petRecord().lifetimeGates()) == LifetimeMark::None);

    // Every row carrying a once-per-pet grant reads Unspent on a fresh pet, and flips to
    // Spent for that row alone once it is eaten. Swept over the whole set rather than one
    // example, because each grant is gated by a different flag.
    for (const ItemDef* d : r.allItems()) {
        if (!itemIsOncePerPetLifetime(*d)) continue;
        Game p{StartMode::Hatched, "paypup"};
        p.model().addCareMistake(2);          // something for the Yubi-Cookie to shave
        CHECK(lifetimeMark(*d, p.petRecord().lifetimeGates()) == LifetimeMark::Unspent);
        p.inventory().add(d->id, 1);
        useItem(p, d->id);
        CHECK(lifetimeMark(*d, p.petRecord().lifetimeGates()) == LifetimeMark::Spent);
        // ...and only that row: a pet that ate one Epic dish has not spent the others.
        for (const ItemDef* other : r.allItems()) {
            if (other == d || !itemIsOncePerPetLifetime(*other)) continue;
            CHECK(lifetimeMark(*other, p.petRecord().lifetimeGates()) == LifetimeMark::Unspent);
        }
    }

    // The mark is per-PET, like the grants behind it: a new egg has had none of them.
    const ItemDef* dish = nullptr;
    for (const ItemDef* d : r.allItems())
        for (const ItemEffect& e : d->effects)
            if (e.kind == ItemEffect::Kind::StatPointPower) dish = d;
    CHECK(dish);
    if (!dish) return;
    g.inventory().add(dish->id, 1);
    useItem(g, dish->id);
    CHECK(lifetimeMark(*dish, g.petRecord().lifetimeGates()) == LifetimeMark::Spent);
    g.resetToHatch();
    pickFirstEggLine(g);
    CHECK(lifetimeMark(*dish, g.petRecord().lifetimeGates()) == LifetimeMark::Unspent);
}

// v54: the first ITEM id the rename table ever carried (`renamedIds`, save.cpp).
// Both id-bearing item fields are swept, and they fail differently if one is missed:
// `items` is the stack the operator is holding, so a miss there loses the food; and
// `collectedItems` is the ever-held set the earn-path achievements read, so a miss
// there silently un-collects an item the player had already met. A pre-v54 blob is
// rewritten as it is read, which is why the assertions are on what came BACK.
void test_save_v54_renames_the_snack_item_id() {
    SaveData a;
    std::strcpy(a.active.id, "paypup");
    a.items.push_back(SaveStack{"airgap_snack", 3});
    a.items.push_back(SaveStack{"tortilla_chip", 1});   // a neighbour must not move
    SaveId collected;
    std::strcpy(collected.id, "airgap_snack");
    a.op.collectedItems.push_back(collected);

    // Stamp it back to the last version that still WROTE the old id. The row only
    // applies below its sinceVersion, so a v54 blob must be left alone, which the
    // second half of this test is for.
    auto blob = serializeSave(a);
    const uint16_t before = 53;
    blob[4] = static_cast<uint8_t>(before);
    blob[5] = static_cast<uint8_t>(before >> 8);

    SaveData out;
    CHECK(deserializeSave(blob, out));
    CHECK(out.items.size() == 2);
    CHECK(std::strcmp(out.items[0].id, "dyno_nuggets") == 0);
    CHECK(out.items[0].qty == 3);                       // the count rides across intact
    CHECK(std::strcmp(out.items[1].id, "tortilla_chip") == 0);
    CHECK(out.op.collectedItems.size() == 1);
    CHECK(std::strcmp(out.op.collectedItems[0].id, "dyno_nuggets") == 0);

    // A CURRENT blob carries the new id already and must round-trip untouched: a
    // rename row that also fires at or above its own version would be rewriting
    // history it already wrote.
    SaveData b;
    b.items.push_back(SaveStack{"dyno_nuggets", 1});
    SaveData back;
    CHECK(deserializeSave(serializeSave(b), back));
    CHECK(back.items.size() == 1);
    CHECK(std::strcmp(back.items[0].id, "dyno_nuggets") == 0);
}

// Every place a save names a food or a creature is swept: the palates and favourites, the
// active pet's and the rack's, as well as the bag. Driven through the one rename a blob
// new enough to carry a palate can still need.
void test_save_rename_sweeps_palates() {
    const char* const kOld = "placeholder_daemon";
    SaveId dish;
    std::strcpy(dish.id, kOld);
    SaveData a;
    std::strcpy(a.active.id, "paypup");
    a.active.foodsEaten.push_back(dish);
    std::strcpy(a.active.favouriteFood, kOld);
    SaveStoredPet p;
    std::strcpy(p.id, kOld);
    p.foodsEaten.push_back(dish);
    std::strcpy(p.favouriteFood, kOld);
    a.op.rack.push_back(p);
    auto blob = serializeSave(a);
    blob[4] = 72;
    blob[5] = 0;
    SaveData out;
    CHECK(deserializeSave(blob, out));
    CHECK(out.op.rack.size() == 1 && out.op.rack[0].foodsEaten.size() == 1);
    CHECK(out.active.foodsEaten.size() == 1);
    for (const char* id : {out.active.foodsEaten[0].id, out.active.favouriteFood,
                           out.op.rack[0].id, out.op.rack[0].foodsEaten[0].id,
                           out.op.rack[0].favouriteFood})
        CHECK(std::strcmp(id, "leatherbackdoor") == 0);
}

// v70. The second item rename, the same sweep as v54's: a v69 blob's stack and its
// ever-collected set both come back under the new id, and a current blob is untouched.
void test_save_v70_renames_crostini() {
    SaveData a;
    std::strcpy(a.active.id, "paypup");
    a.items.push_back(SaveStack{"crostini", 2});
    SaveId collected;
    std::strcpy(collected.id, "crostini");
    a.op.collectedItems.push_back(collected);
    auto blob = serializeSave(a);
    const uint16_t before = 69;
    blob[4] = static_cast<uint8_t>(before);
    blob[5] = static_cast<uint8_t>(before >> 8);
    SaveData out;
    CHECK(deserializeSave(blob, out));
    CHECK(out.items.size() == 1);
    CHECK(std::strcmp(out.items[0].id, "brusshetta") == 0);
    CHECK(out.items[0].qty == 2);
    CHECK(out.op.collectedItems.size() == 1);
    CHECK(std::strcmp(out.op.collectedItems[0].id, "brusshetta") == 0);

    SaveData b;
    b.items.push_back(SaveStack{"brusshetta", 1});
    SaveData back;
    CHECK(deserializeSave(serializeSave(b), back));
    CHECK(std::strcmp(back.items[0].id, "brusshetta") == 0);
}

// A bag's stamp moves on every change and nowhere else, and two bags built apart never
// share one. ItemsMenu keys its cached rows on it, so a stamp that failed to move would
// leave the ITEMS list showing a bag that no longer exists.
void test_inventory_stamp_tracks_changes() {
    Inventory a;
    Inventory b;
    CHECK(a.stamp() != b.stamp());
    const uint32_t s0 = a.stamp();
    a.add("tortilla_chip", 1);
    const uint32_t s1 = a.stamp();
    CHECK(s1 != s0);
    a.add("tortilla_chip", 0);                  // no change, no new stamp
    CHECK(a.stamp() == s1);
    CHECK(!a.remove("tortilla_chip", 5));       // refused, so nothing changed
    CHECK(a.stamp() == s1);
    CHECK(a.remove("tortilla_chip", 1));
    CHECK(a.stamp() != s1);
    const Inventory copy = a;                   // same stacks, same stamp
    CHECK(copy.stamp() == a.stamp());
}

// Spending the last of a stack can take its heading with it, so the row the cursor was on
// becomes a heading or falls off the end. It rests on an item either way, and B opens it.
void test_items_cursor_survives_a_spent_stack() {
    Game g{StartMode::Hatched};
    const std::vector<Inventory::Stack> held = g.inventory().stacks();
    for (const Inventory::Stack& s : held) g.inventory().remove(s.id, s.qty);
    g.inventory().add("dyno_nuggets", 1);
    g.inventory().add("disk_scrubber", 1);
    g.inventory().add("sinkhole_trap", 1);
    enterSubmenuId(g, SubmenuId::Items);
    g.inventory().remove("dyno_nuggets", 1);       // FOOD goes, and its heading
    g.onButton(press(Button::B));
    CHECK(g.nav() == Game::Nav::Detail);
    g.onButton(press(Button::C));
    g.onButton(press(Button::A));                  // the last row of the list...
    g.onButton(press(Button::B));
    const char* last = g.itemsMenu().detail()->id;
    g.onButton(press(Button::C));
    g.inventory().remove(last, 1);                 // ...falls off the end
    g.onButton(press(Button::B));
    CHECK(g.nav() == Game::Nav::Detail);
    CHECK(std::strcmp(g.itemsMenu().detail()->id, last) != 0);
}

// The ITEMS list reuses its rows between presses, and still sees a bag that changed
// while it was open: one more stack is one more step before the cursor wraps.
void test_items_list_sees_bag_change_while_open() {
    Game g{StartMode::Hatched};
    enterSubmenuId(g, SubmenuId::Items);
    auto stepsToWrap = [&] {
        const int start = g.itemsMenu().row();
        int steps = 0;
        do {
            g.onButton(press(Button::A));
            g.onButton(lift(Button::A));
            ++steps;
        } while (g.itemsMenu().row() != start && steps < 100);
        return steps;
    };
    const int before = stepsToWrap();
    CHECK(g.inventory().count("polltatoes") == 0);
    g.inventory().add("polltatoes", 1);
    CHECK(stepsToWrap() == before + 1);
}

// The three reveals hold what they show only while they are up. A feeding starts with
// its food, its before-snapshot and where it hands back to; a cache reveal and a bulk
// reveal carry their result until dismissed, and nothing of either is left after.
void test_reveals_hold_their_result_only_while_up() {
    const ItemDef* food = ContentRegistry::embedded().item("dyno_nuggets");
    CHECK(food != nullptr);
    const Feeding f = Feeding::started(*food, FeedVitals{40, 10, 70}, /*fromLockout=*/true);
    CHECK(f.item == food && f.before.hunger == 40 && f.before.happy == 70);
    CHECK(f.beat == 0 && f.fromLockout);

    Game g{StartMode::Hatched};
    g.inventory().add("sealed_cache_epic", 1);
    g.inventory().add("sealed_cache_common", 3);
    CHECK(!g.vaultScreen().reveal() && !g.vaultScreen().bulkReveal());
    openCache(g, "sealed_cache_epic");
    CHECK(g.nav() == Game::Nav::CacheYield && g.vaultScreen().reveal()->itemCount > 0);
    g.onButton(press(Button::B));
    CHECK(g.nav() == Game::Nav::Submenu && !g.vaultScreen().reveal());

    bulkOpenCaches(g, "sealed_cache_common");
    CHECK(g.nav() == Game::Nav::BulkYield && g.vaultScreen().bulkReveal()->cachesOpened == 3);
    g.onButton(press(Button::A));                 // scrolling keeps it up
    g.onButton(lift(Button::A));
    CHECK(g.vaultScreen().bulkReveal()->cachesOpened == 3);
    tapC(g);
    CHECK(g.nav() == Game::Nav::Submenu && !g.vaultScreen().bulkReveal());
}

// The VAULT lists the boards to crack first and then the richest cache down, whatever order
// they were picked up in, and A walks that list.
void test_vault_lists_boards_then_the_richest_cache() {
    const char* order[] = {"decryptogram", "sealed_cache_epic", "sealed_cache_common"};
    for (int row = 0; row < 3; ++row) {
        Game g{StartMode::Hatched};
        g.inventory().add("sealed_cache_common", 1);
        g.inventory().add("sealed_cache_epic", 1);
        g.inventory().add("decryptogram", 1);
        enterHackerSlot(g, HackerSlotId::Vault);
        for (int i = 0; i < row; ++i) g.onButton(press(Button::A));
        tapB(g);
        if (row == 0) { CHECK(g.nav() == Game::Nav::Cryptogram); continue; }
        CHECK(g.nav() == Game::Nav::CacheYield && g.inventory().count(order[row]) == 0);
    }
}
