// test_cfg.cpp: native gates for the CFG tree.
#include "test_gates.h"

#include <set>

#include "core/content/content_backgrounds.h"

#include "dev_config.h"   // DEV_CFG_RESET_ROW

#include "core/ui/layout.h"  // listScrollTop: the shared list-window offset
#include "core/ui/widgets.h"

// CFG UI Mode toggle is wired to the live Game::setUiMode: cycle the
// option, B applies and changes the carousel presentation in-menu.
void test_cfg_uimode_toggle() {
    Game g{StartMode::Hatched};
    CHECK(g.settingsRecord().uiMode == UiMode::IconsLabel);
    enterCfgTarget(g, CfgScreen::UiMode);         // CFG -> DEVICE -> UI MODE
    CHECK(g.nav() == Game::Nav::Detail);
    CHECK(g.cfgScreen() == CfgScreen::UiMode);
    g.onButton(press(Button::A));                 // cycle IconsLabel -> IconsOnly
    g.onButton(press(Button::B));                 // apply -> back to DEVICE
    CHECK(g.nav() == Game::Nav::Detail);
    CHECK(g.cfgScreen() == CfgScreen::Device);
    CHECK(g.settingsRecord().uiMode == UiMode::IconsOnly);       // the live mode changed
    tapC(g);                 // and DEVICE backs out to the list
    CHECK(g.nav() == Game::Nav::Submenu);
}

// CFG -> DEVICE -> TRAVEL MODE opens on NO and needs a second, deliberate yes, like
// every other screen that commits something the row offering it cannot take back.
void test_cfg_travel_confirm_asks_twice() {
    {   // B on the NO it opened on asks for nothing, and backs out to the group.
        Game g{StartMode::Hatched};
        enterCfgTarget(g, CfgScreen::Travel);
        CHECK(g.cfgScreen() == CfgScreen::Travel);
        CHECK(!g.deviceStatus().travelSleepRequested());
        g.onButton(press(Button::B));
        CHECK(!g.deviceStatus().travelSleepRequested());
        CHECK(g.cfgScreen() == CfgScreen::Device);
    }
    {   // C is the other way out, and equally silent.
        Game g{StartMode::Hatched};
        enterCfgTarget(g, CfgScreen::Travel);
        tapC(g);
        CHECK(!g.deviceStatus().travelSleepRequested());
        CHECK(g.cfgScreen() == CfgScreen::Device);
    }
    {   // A moves onto YES; only then does B latch the request.
        Game g{StartMode::Hatched};
        enterCfgTarget(g, CfgScreen::Travel);
        g.onButton(press(Button::A));
        g.onButton(press(Button::B));
        CHECK(g.deviceStatus().travelSleepRequested());
        // Latched, not a pulse: the device tier is already landing a save and
        // powering the panel down, so nothing here half-cancels it.
        tapC(g);
        g.onButton(press(Button::A));
        CHECK(g.deviceStatus().travelSleepRequested());
        CHECK(g.cfgScreen() == CfgScreen::Travel);
    }
}

// CFG -> DEVICE -> FORMAT SD opens on NO, needs a deliberate yes, holds every button
// while the device tier works, and lets any button leave once a result is on screen.
void test_cfg_format_sd_confirm() {
    {   // B on the NO it opened on asks for nothing, and backs out to the group.
        Game g{StartMode::Hatched};
        enterCfgTarget(g, CfgScreen::FormatSd);
        CHECK(g.cfgScreen() == CfgScreen::FormatSd);
        g.onButton(press(Button::B));
        CHECK(!g.deviceStatus().sdFormatRequested());
        CHECK(g.cfgScreen() == CfgScreen::Device);
    }
    {   // C is the other way out, and equally silent.
        Game g{StartMode::Hatched};
        enterCfgTarget(g, CfgScreen::FormatSd);
        tapC(g);
        CHECK(!g.deviceStatus().sdFormatRequested());
        CHECK(g.cfgScreen() == CfgScreen::Device);
    }
    {   // A moves onto YES; only then does B latch the job, which nothing cancels.
        Game g{StartMode::Hatched};
        enterCfgTarget(g, CfgScreen::FormatSd);
        g.onButton(press(Button::A));
        g.onButton(press(Button::B));
        CHECK(g.deviceStatus().sdFormatRequested());
        CHECK(g.deviceStatus().sdFormatState() == SdFormatState::Working);
        tapC(g);
        g.onButton(press(Button::A));
        CHECK(g.deviceStatus().sdFormatRequested());
        CHECK(g.cfgScreen() == CfgScreen::FormatSd);

        // The device tier's half: a fresh reading, then the outcome.
        g.setSdStatus({true, 30000});
        g.finishSdFormat(true);
        CHECK(!g.deviceStatus().sdFormatRequested());
        CHECK(g.deviceStatus().sdFormatState() == SdFormatState::Done);
        CHECK(g.cfgScreen() == CfgScreen::FormatSd);  // the result stays to be read
        g.onButton(press(Button::A));                 // any button leaves it
        CHECK(g.cfgScreen() == CfgScreen::Device);
        CHECK(g.deviceStatus().sdFormatState() == SdFormatState::Idle);
    }
    {   // A failure is reported the same way, and re-opening asks the question again.
        Game g{StartMode::Hatched};
        enterCfgTarget(g, CfgScreen::FormatSd);
        g.onButton(press(Button::A));
        g.onButton(press(Button::B));
        g.finishSdFormat(false);
        CHECK(g.deviceStatus().sdFormatState() == SdFormatState::Failed);
        tapC(g);
        CHECK(g.cfgScreen() == CfgScreen::Device);
        enterCfgTarget(g, CfgScreen::FormatSd);
        CHECK(g.deviceStatus().sdFormatState() == SdFormatState::Idle);

        // It was left on YES and is back on NO, so B backs out.
        g.onButton(press(Button::B));
        CHECK(!g.deviceStatus().sdFormatRequested() && g.cfgScreen() == CfgScreen::Device);
    }
    {   // A result nobody stayed to read is spent by the next look.
        Game g{StartMode::Hatched};
        g.finishSdFormat(true);
        CHECK(g.deviceStatus().sdFormatState() == SdFormatState::Done);
        enterCfgTarget(g, CfgScreen::FormatSd);
        CHECK(g.deviceStatus().sdFormatState() == SdFormatState::Idle);
    }
}

// An update job writes the 'Pedia onto the card, so FORMAT SD refuses its yes while
// one runs rather than erasing the card out from under the install.
void test_cfg_format_sd_refused_during_update() {
    Game g{StartMode::Hatched};
    g.setNetProvisioned(true);
    g.setUpdateSourceKnown(true);
    g.requestUpdateCheck();                       // the job outlives any screen
    CHECK(g.updateJob().live());
    enterCfgTarget(g, CfgScreen::FormatSd);
    g.onButton(press(Button::A));
    g.onButton(press(Button::B));
    CHECK(!g.deviceStatus().sdFormatRequested());
    CHECK(g.cfgScreen() == CfgScreen::FormatSd);  // stays, saying why
    // The card's owner refuses, not the screen: any other caller is refused alike.
    CHECK(g.sdCardUse() == SdCardUse::Busy);
    g.requestSdFormat();
    CHECK(!g.deviceStatus().sdFormatRequested());
}

// RADIO draws the update job's row above the toggles exactly while the job claims the
// radio, which is the claim the arbiter resolves (netConnectWanted): a live job with
// no stored network to join has let the radio go, and the page must not say otherwise.
void test_cfg_radio_shows_the_update_claim_the_arbiter_sees() {
    auto radioPage = [](Game& g) {
        enterCfgTarget(g, CfgScreen::Radio);
        Framebuffer fb(kActiveW, kActiveH);
        g.render(fb);
        for (int i = 0; i < 4 && g.nav() != Game::Nav::Idle; ++i) tapC(g);
        return std::vector<Rgb565>(fb.data(), fb.data() + kActiveW * kActiveH);
    };
    Game g{StartMode::Hatched};
    const auto quiet = radioPage(g);
    g.setNetProvisioned(true);
    g.setUpdateSourceKnown(true);
    g.requestUpdateCheck();
    CHECK(g.netConnectWanted());
    CHECK(radioPage(g) != quiet);                 // the job's row, above the toggles
    g.setNetProvisioned(false);                   // the job lives on, the claim does not
    CHECK(g.updateJob().live() && !g.netConnectWanted());
    CHECK(radioPage(g) == quiet);
}

// The idle timer asks the screen that is up, not the CFG page last shown. CFG keeps its
// page after the slot is left, so a page that holds the menu open (the tag editor) or
// lingers (UPDATES) must not go on doing so for another slot's page once CFG is closed.
void test_idle_timer_reads_the_screen_that_is_up_not_the_last_cfg_page() {
    const CfgScreen pages[] = {CfgScreen::HackerTag, CfgScreen::Update};
    for (CfgScreen page : pages) {
        Game g{StartMode::Hatched};
        enterCfgTarget(g, page);
        g.onButton(press(Button::C));                         // straight back to the list
        for (int i = 0; i < 4 && g.nav() != Game::Nav::Idle; ++i) tapC(g);
        enterSubmenuId(g, SubmenuId::Items);
        g.onButton(lift(Button::A));
        g.onButton(press(Button::B));                         // an ITEMS page
        g.onButton(lift(Button::B));
        CHECK(g.nav() == Game::Nav::Detail);
        CHECK(g.cfgScreen() == page);                         // CFG still remembers it
        CHECK(!g.cfgPageUp(CfgScreen::Update) && !g.qrScreenActive());
        uint32_t t = 0;
        for (uint32_t ms = 0; ms <= kAutoDefocusMs + kHeartbeatMs; ms += kHeartbeatMs)
            g.tick(t += kHeartbeatMs);
        CHECK(g.nav() == Game::Nav::Idle);                    // collapsed on the standard budget
    }
}

// The Factory Reset page says what each scope loses before anything else, and RESET PET
// says it takes only the active pet: the rack's stored pets are the player's, and the
// reset leaves them. Every line fits the panel.
void test_factory_reset_lines_say_what_each_scope_loses() {
    CHECK(std::strcmp(factoryResetLine(0, 0), "LOSES THIS PET ONLY.") == 0);
    CHECK(std::strstr(factoryResetLine(0, 1), "STORED PETS") != nullptr);
    CHECK(std::strcmp(factoryResetLine(1, 0), "LOSES EVERY PET.") == 0);
    for (int scope = 0; scope < 2; ++scope)
        for (int i = 0; i < kFactoryResetLineCount; ++i)
            CHECK(textWidth(factoryResetLine(scope, i)) <= kActiveW - 2 * kMargin);
}

// Travel sleep saves and then DEEP-sleeps, which on this board is a reset, so a wake comes back
// through that save. However long the gap was, the state it returns to is the one it left. Driven
// at the save, since the host cannot sleep.
void test_travel_sleep_credits_nothing_to_the_gap() {
    MemSaveStore store;
    Game before(StartMode::Hatched, "paypup", &store);
    for (uint32_t t = 1000; t <= 120000; t += 1000) before.tick(t);
    const int hunger = before.model().hunger();
    const int happy = before.model().happiness();
    const uint32_t evolveRemain = before.evolveRemainMs();
    const uint32_t uptime = before.lifetimeUptimeMs();
    CHECK(evolveRemain > 0);                    // there IS a growth clock to strand
    CHECK(before.saveNow());                    // what the device tier does last

    // The wake. A fresh Game over the same store is exactly what the reset produces.
    Game after(StartMode::Hatched, "paypup", &store);
    CHECK(after.model().hunger() == hunger);    // no decay credited to the gap
    CHECK(after.model().happiness() == happy);
    CHECK(after.evolveRemainMs() == evolveRemain);   // nor any growth
    // Lifetime uptime counts time AWAKE, so it resumes rather than jumping: the
    // Backup Drive shield and the CSF grace window both anchor on it.
    CHECK(after.lifetimeUptimeMs() == uptime);

    // And the one outcome the device tier must not sleep over. persistSave defers
    // when the heap is too tight to serialize, and a deferral before a reset is a
    // lost session, so saveNow reports it instead of returning a bare void.
    Game tight(StartMode::Hatched, "paypup", &store);
    tight.setHeapProbe([]() -> uint32_t { return 1024; });
    CHECK(!tight.saveNow());
}

// A setting inside a group returns to that group, not to the top of CFG, and the
// group's cursor lands on the row just left, so a second visit resumes there.
void test_cfg_group_back_resumes_row() {
    Game g{StartMode::Hatched};
    enterCfgTarget(g, CfgScreen::PediaAp);        // CFG -> RADIO -> PEDIA AP
    CHECK(g.cfgScreen() == CfgScreen::PediaAp);
    tapC(g);                 // no change -> back to RADIO
    CHECK(g.nav() == Game::Nav::Detail);
    CHECK(g.cfgScreen() == CfgScreen::Radio);
    g.onButton(press(Button::B));                 // B re-opens the SAME row
    CHECK(g.cfgScreen() == CfgScreen::PediaAp);
    tapC(g);
    tapC(g);                 // RADIO -> the CFG list
    CHECK(g.nav() == Game::Nav::Submenu);
}

// The DEVICE page previews the settings as they stand, not as they shipped.
void test_cfg_device_previews_the_live_settings() {
    Game g{StartMode::Hatched};
    g.setUiMode(UiMode::TextOnly);
    g.setSoundMode(SoundMode::AlertsOnly);
    enterCfgTarget(g, CfgScreen::Device);
    CHECK(says(g, "TEXT ONLY", Pal::INK_DIM) && says(g, "ALERTS ONLY", Pal::INK_DIM));
}

// The RADIO group reports the arbiter's resolved owner, not each toggle's intent:
// two consents can read ON while exactly one holds the radio.
void test_cfg_radio_reports_owner() {
    Game g{StartMode::Hatched};
    CHECK(g.deviceStatus().radioOwner() == RadioOwner::None);    // host: nothing owns the radio
    g.setAuditMode(AuditMode::Scan);
    g.setApEnabled(true);                          // both consents on...
    g.setRadioOwner(RadioOwner::Ap);               // ...the arbiter granted ONE
    CHECK(std::string(radioOwnerName(g.deviceStatus().radioOwner())) == "PEDIA AP");
    enterCfgTarget(g, CfgScreen::Radio);
    Framebuffer fb(kActiveW, kActiveH);
    g.render(fb);
    CHECK(hasDarkInk(fb, 0, 0, kActiveW, kActiveH));
}

// The RADIO group says "nearest the top wins", so its row order has to BE the arbiter's. RadioOwner
// is declared lowest first, so the table reads strictly descending in it. AUDIT maps to two owners
// and is compared at the higher.
void test_cfg_radio_rows_follow_arbiter_priority() {
    const CfgRows rows = cfgGroupRows(CfgScreen::Radio);
    const int n = rows.n;
    CHECK(n == 3);

    auto rank = [](CfgScreen s) {
        switch (s) {
            case CfgScreen::PediaAp: return RadioOwner::Ap;
            case CfgScreen::Link: return RadioOwner::Link;
            case CfgScreen::Audit: return RadioOwner::Capture;
            default: return RadioOwner::None;
        }
    };
    for (int i = 0; i < n; ++i) CHECK(rank(rows[i].target) != RadioOwner::None);
    for (int i = 1; i < n; ++i)
        CHECK(static_cast<int>(rank(rows[i].target)) <
              static_cast<int>(rank(rows[i - 1].target)));
}

// the CFG list scrolls once it overflows the viewport. The pure offset
// helper keeps the cursor on-screen and clamps to a valid window.
void test_cfg_list_scroll_offset() {
    // Fits entirely: never scrolls.
    CHECK(listScrollTop(0, 6, 6) == 0);
    CHECK(listScrollTop(5, 6, 6) == 0);
    // Overflows (10 rows, 6 visible): top rows show window 0; the cursor stays
    // pinned to the bottom visible slot as it descends; clamps at n-visible.
    CHECK(listScrollTop(0, 10, 6) == 0);
    CHECK(listScrollTop(5, 10, 6) == 0);      // last fully-visible row at window 0
    CHECK(listScrollTop(6, 10, 6) == 1);      // one past -> scroll by 1
    CHECK(listScrollTop(9, 10, 6) == 4);      // last row -> max window (10-6)
    // The live table, whatever its current length, always keeps the last row visible.
    const int n = cfgRows().n;
    const int top = listScrollTop(n - 1, n, 6);
    CHECK(top >= 0);
    CHECK(n - 1 >= top);                       // cursor at or after the window start
    CHECK(n - 1 < top + 6);                    // ...and within the visible window
}

// The DEV "Reset to Hatch" row (dev_config.h) wipes to the Hatch in one B press.
void test_cfg_dev_reset_row() {
    const int resetRow = cfgRows().indexOf(CfgScreen::ResetHatch);
    // The row's presence is the macro's, both ways: a build without it is checked for
    // its absence rather than passing on nothing.
#ifndef DEV_CFG_RESET_ROW
    CHECK(resetRow < 0);
    return;
#endif
    CHECK(resetRow >= 0);
    if (resetRow < 0) return;
    Game g{StartMode::Hatched};
    enterSubmenuId(g, SubmenuId::Cfg);
    for (int i = 0; i < resetRow; ++i) g.onButton(press(Button::A));
    g.onButton(press(Button::B));                 // one press -> resetToHatch (line-select)
    pickFirstEggLine(g);                           // pick Ransomware -> egg at idle
    CHECK(g.nav() == Game::Nav::Idle);            // egg laid at idle
    CHECK(g.pet() != nullptr && g.petRecord().inEggPhase());
}

// The hidden Factory Reset: hold-B on System Info reveals it, hold-B on
// the reset screen commits the wipe. Releasing B aborts the hold.
void test_cfg_factory_reset_hold() {
    Game g{StartMode::Hatched};
    enterSubmenuId(g, SubmenuId::Cfg);            // listRow 0 == System Info
    g.onButton(press(Button::B));                 // open System Info (L3)
    CHECK(g.nav() == Game::Nav::Detail);
    uint32_t t = 0;

    // A short hold, then release, must NOT reveal (abort).
    g.onButton(press(Button::B));                 // arm hold
    g.tick(t += kFactoryRevealMs / 2);
    g.onButton({Button::B, false, false});        // release -> abort
    g.tick(t += kHeartbeatMs);                     // (a longer wait would auto-defocus)
    CHECK(g.nav() == Game::Nav::Detail);          // still System Info, not revealed

    // A full hold reveals the Factory Reset screen.
    g.onButton(press(Button::B));                 // arm hold
    g.tick(t += kFactoryRevealMs + kHeartbeatMs); // elapses -> reveal
    CHECK(g.nav() == Game::Nav::Detail);          // FactoryReset is an L3 (Detail)
    Framebuffer fb(kActiveW, kActiveH);
    g.render(fb);
    CHECK(hasDarkInk(fb, 0, 0, kActiveW, kActiveH));

    // Hold-B again commits the wipe -> line-select -> a freshly laid egg at idle.
    g.onButton(press(Button::B));                 // arm hold-to-commit
    g.tick(t += kFactoryCommitMs + kHeartbeatMs);
    pickFirstEggLine(g);                           // commit re-enters line-select; pick Ransomware
    CHECK(g.nav() == Game::Nav::Idle);
    CHECK(g.pet() != nullptr && g.petRecord().inEggPhase());
}

// A Title is won once: the first is worn at once, a later one waits to be picked, and a sector
// cleared again says nothing more.
void test_cfg_a_title_is_won_once() {
    Game g{StartMode::Hatched, "paypup"};
    const int before = g.log().size();
    g.unlockTitle(2);
    CHECK(g.operatorRecord().world.equippedTitle == 2 && g.log().size() == before + 1);
    CHECK(newestLogIs(g, LogEventType::CombatWon, "TITLE UNLOCKED"));
    g.unlockTitle(0);
    CHECK(g.operatorRecord().world.equippedTitle == 2 && g.log().size() == before + 2);
    g.unlockTitle(0);
    CHECK(g.log().size() == before + 2);
}

// The Factory Reset's two scopes differ, and each does exactly what its screen
// says: RESET PET lays a fresh egg and leaves the operator's history standing,
// WIPE EVERYTHING clears that history too (and returns the radio consents to their
// out-of-box OFF). A picker whose options behaved alike would be a lie.
void test_cfg_factory_reset_scopes_differ() {
    // Three different storage shapes, so the wipe is shown to reach all of them:
    // a bitmask (Titles), a vector of registry pointers ('Pedia reveals), and the
    // persisted consent bools.
    auto seedProgress = [](Game& g) {
        g.unlockTitle(0);                     // a Title (auto-equips)
        g.markCreatureSeen("berserkernel");     // a 'Pedia reveal
        g.setAuditMode(AuditMode::Scan);
        g.setApEnabled(true);                      // two radio consents
        // ...and the player-level state a pet reset once restarted: the tag, the wallet
        // and a pet on the ARCH rack.
        CHECK(g.setHackerTag("NEO"));
        g.liveOperator().bits = 4321;
        enterArchNewEgg(g);
        pickFirstEggLine(g);
        CHECK(g.rackCount() == 1);
    };
    // Commit the reveal + the hold that follows it, exactly as the screen does.
    auto commitWipe = [](Game& g, int scope) {
        enterCfgTarget(g, CfgScreen::SysInfo);
        uint32_t t = 0;
        g.onButton(press(Button::B));
        g.tick(t += kFactoryRevealMs + kHeartbeatMs);   // hold-B -> the reset screen
        CHECK(g.cfgScreen() == CfgScreen::FactoryReset);
        for (int i = 0; i < scope; ++i) g.onButton(press(Button::A));   // cycle scope
        g.onButton(press(Button::B));
        g.tick(t += kFactoryCommitMs + kHeartbeatMs);   // hold-B -> commit
        pickFirstEggLine(g);
    };

    // RESET PET replaces the Pet and leaves the Operator alone: a new pet, same player.
    // Reloaded from the store too, so what it keeps is shown to reach the save.
    { MemSaveStore store;
      Game g{StartMode::Hatched, "paypup", &store};
      seedProgress(g);
      CHECK(g.operatorRecord().world.equippedTitle == 0 && facedInCombat(g, "berserkernel"));
      commitWipe(g, /*scope=*/0);
      CHECK(g.pet() != nullptr && g.petRecord().inEggPhase()); // ...a fresh egg all the same
      CHECK(g.settingsRecord().audit != AuditMode::Off && g.settingsRecord().ap);
      g.saveNow();
      Game r{StartMode::FreshHatch, "paypup", &store};
      for (const Game* x : {&g, &r}) {
          CHECK(x->operatorRecord().world.equippedTitle == 0);
          CHECK(facedInCombat(*x, "berserkernel"));
          CHECK(std::strcmp(x->operatorRecord().hackerTag, "NEO") == 0);
          // the wallet stands (a sweep on the way may add)
          CHECK(x->operatorRecord().bits >= 4321);
          CHECK(x->rackCount() == 1);
      } }

    // WIPE EVERYTHING clears them.
    { Game g{StartMode::Hatched};
      seedProgress(g);
      commitWipe(g, /*scope=*/1);
      CHECK(g.pet() != nullptr && g.petRecord().inEggPhase());
      CHECK(g.operatorRecord().world.equippedTitle == -1);
      CHECK(!facedInCombat(g, "berserkernel"));
      CHECK(g.settingsRecord().audit == AuditMode::Off);   // consents back to out-of-box OFF
      CHECK(!g.settingsRecord().ap && g.settingsRecord().link == LinkMode::Off);
      const Operator fresh;
      CHECK(std::strcmp(g.operatorRecord().hackerTag, fresh.hackerTag) == 0);
      CHECK(g.operatorRecord().bits == fresh.bits);
      CHECK(g.rackCount() == 0);
      // ...but the pet it just laid is still tallied as this device's own.
      CHECK(g.operatorRecord().shelves.raisedCreatures.size() >= 1); }
}

// Grayscale gate: every CFG screen reads with colour stripped (ink + structure).
// The list, both group screens, and every setting inside them.
void test_cfg_screens_grayscale() {
    Framebuffer fb(kActiveW, kActiveH);
    const int W = kActiveW, H = kActiveH;

    // List.
    { Game g{StartMode::Hatched}; enterSubmenuId(g, SubmenuId::Cfg);
      g.render(fb); CHECK(hasDarkInk(fb, 0, 0, W, H)); }

    const CfgRows rows = cfgRows();
    const int n = rows.n;
    for (int r = 0; r < n; ++r) {
        // The DEV reset row has no L3 viewer (it acts + stays on the list).
        if (rows[r].target == CfgScreen::ResetHatch) continue;
        Game g{StartMode::Hatched};
        enterCfgTarget(g, rows[r].target);
        CHECK(g.nav() == Game::Nav::Detail);
        g.render(fb);
        CHECK(hasDarkInk(fb, 0, 0, W, H));

        // ...and, for a group row, each setting it holds.
        const CfgRows sub = cfgGroupRows(rows[r].target);
        for (int s = 0; s < sub.n; ++s) {
            // CARE ALERTS is a switch, not a screen: it flips in place and stays on
            // the group (test_cfg_care_alerts_switch drives it).
            if (sub[s].target == CfgScreen::CareAlerts) continue;
            Game gs{StartMode::Hatched};
            enterCfgTarget(gs, sub[s].target);
            CHECK(gs.nav() == Game::Nav::Detail);
            CHECK(gs.cfgScreen() == sub[s].target);
            gs.render(fb);
            CHECK(hasDarkInk(fb, 0, 0, W, H));
        }
    }
}

// CFG > DEVICE > CARE ALERTS turns the carousel's "!" marks off and on in place, and
// both it and UI MODE beside it are DEVICE preferences: they survive a reboot (the save),
// and the save's own tail carries them, so an update that reads the blob keeps them too.
// A blob from before they were stored reads as what every device drew: ICONS+LABEL, ON.
void test_cfg_care_alerts_switch() {
    MemSaveStore store;
    const int W = kActiveW, H = kActiveH;
    int maint = 0;
    while (carouselSlots()[maint].id != SubmenuId::Maint) ++maint;
    const int x0 = (maint % kSlotCols) * kSlotW + kSlotW - 9;
    const int y0 = maint < kSlotCols ? 0 : kLivingBottom;
    {
        Game g{StartMode::Hatched, "paypup", &store};
        CHECK(g.settingsRecord().careAlerts);                               // on out of the box
        g.model().setFragmentation(kFragCautionMin);         // MAINT wants a "!"
        Framebuffer on(W, H), off(W, H);
        g.render(on);

        enterCfgTarget(g, CfgScreen::Device);
        CHECK(g.cfgScreen() == CfgScreen::Device);
        const int row = cfgGroupRows(CfgScreen::Device).indexOf(CfgScreen::CareAlerts);
        CHECK(row >= 0);
        for (int i = 0; i < row; ++i) g.onButton(press(Button::A));
        g.onButton(press(Button::B));                        // flip it
        CHECK(!g.settingsRecord().careAlerts);
        CHECK(g.cfgScreen() == CfgScreen::Device);           // ...in place
        Framebuffer dev(W, H);
        g.render(dev);                                       // the scrolled list draws
        CHECK(hasDarkInk(dev, 0, 0, W, H));

        while (g.nav() != Game::Nav::Idle && g.nav() != Game::Nav::Cursor) tapC(g);
        g.tick(kAutoDefocusMs + 1);
        CHECK(g.nav() == Game::Nav::Idle);
        g.render(off);
        bool lit = false;                                    // nothing in MAINT's gutter
        const float track = luminance(palColor(Pal::TRACK));
        for (int y = y0; y < y0 + kTrackH; ++y)
            for (int x = x0; x < x0 + 9; ++x)
                if (luminance(off.get(x, y)) > track + 0.15f) lit = true;
        CHECK(!lit);

        g.setUiMode(UiMode::TextOnly);
        g.tick(kAutoDefocusMs + 1 + kSaveAutosaveMs + kHeartbeatMs);   // autosave
    }
    Game again{StartMode::Hatched, "paypup", &store};        // a reboot onto the save
    CHECK(!again.settingsRecord().careAlerts);
    CHECK(again.settingsRecord().uiMode == UiMode::TextOnly);

    SaveData d;                                              // the codec, both ways
    d.settings.uiMode = static_cast<uint8_t>(UiMode::IconsOnly);
    d.settings.careAlerts = 0;
    SaveData back;
    CHECK(deserializeSave(serializeSave(d), back));
    CHECK(back.settings.uiMode == static_cast<uint8_t>(UiMode::IconsOnly));
    CHECK(back.settings.careAlerts == 0);
    // The pre-v67 reading.
    CHECK(SaveData{}.settings.careAlerts == 1 && SaveData{}.settings.uiMode == 0);
}

// CFG > DEVICE > TIPS lists every card this device has shown and reads one again on
// B, landing back on the list. A card not yet shown is not listed.
void test_cfg_tips_replay() {
    Game g{StartMode::Hatched};                        // the seam counts them all as seen
    enterCfgTarget(g, CfgScreen::Tips);
    CHECK(g.nav() == Game::Nav::Detail && g.cfgScreen() == CfgScreen::Tips);
    const std::vector<Tip> tips = g.replayableTips();
    CHECK(tips.size() == 7);
    for (Tip t : tips) CHECK(textWidth(Game::tipTitle(t)) <= kActiveW - 30);
    Framebuffer fb(kActiveW, kActiveH);
    g.render(fb);
    CHECK(hasDarkInk(fb, 0, 0, kActiveW, kActiveH));

    g.onButton(press(Button::A));                      // second row
    g.onButton(press(Button::B));
    CHECK(g.nav() == Game::Nav::TipCard && g.tipCardScreen().tip() == tips[1]);
    for (int i = 0; i < 8 && g.nav() == Game::Nav::TipCard; ++i)
        g.onButton(press(Button::B));
    CHECK(g.nav() == Game::Nav::Detail && g.cfgScreen() == CfgScreen::Tips);
    g.onButton(press(Button::C));
    CHECK(g.cfgScreen() == CfgScreen::Device);         // back to its group

    Game fresh{StartMode::Hatched};
    enterCfgTarget(fresh, CfgScreen::Tips);
    fresh.liveOperator().reveals.tipsSeen = {};
    CHECK(fresh.replayableTips().empty());
    CHECK(says(fresh, "- NONE SHOWN YET -", Pal::INK_DIM) && hints(fresh, "C BACK", Pal::INK));
    tapA(fresh);
    tapB(fresh);
    CHECK(fresh.cfgScreen() == CfgScreen::Tips && fresh.nav() == Game::Nav::Detail);
    fresh.markTipSeen(Tip::FirstWalk);
    CHECK(fresh.replayableTips().size() == 1);
}

// SD RECHECK is the A press on System Info, not a list row: it acts on the SD
// line that screen already reports through.
void test_cfg_sysinfo_sd_recheck() {
    Game g{StartMode::Hatched};
    enterCfgTarget(g, CfgScreen::SysInfo);
    CHECK(g.cfgScreen() == CfgScreen::SysInfo);
    CHECK(!g.deviceStatus().sdRecheckRequested());
    g.onButton(press(Button::A));                 // ask the device tier to re-mount
    CHECK(g.deviceStatus().sdRecheckRequested());
    CHECK(g.nav() == Game::Nav::Detail);          // ...and stay to watch the SD line
    g.clearSdRecheck();                            // (the device tier's half)
    tapC(g);
    CHECK(g.nav() == Game::Nav::Submenu);
}

// SYSTEM INFO reports the device and the player as they stand.
void test_sysinfo_reads_the_live_record() {
    Game g{StartMode::Hatched};
    enterCfgTarget(g, CfgScreen::SysInfo);
    CHECK(!shows(g, "SHAKES"));
    g.setRadioOwner(RadioOwner::Link);
    g.setPowerStatus({/*present=*/true, /*charging=*/true, /*percent=*/57});
    g.setUiMode(UiMode::TextOnly);
    g.setAuditMode(AuditMode::ScanCapture);
    g.liveOperator().networksSeen = 123;
    g.liveOperator().cant.handshakesSeen = 45;
    const Framebuffer fb = rendered(g);
    const std::pair<const char*, const char*> lines[] = {
        {"RADIO", radioOwnerName(RadioOwner::Link)}, {"BATT", "CHG 57%"}, {"UI", "TEXT ONLY"},
        {"NETS", "123"}, {"SHAKES", "45"}};
    for (const auto& [label, value] : lines)
        CHECK(beside(fb, label, Pal::INK_DIM, value, Pal::INK));
}

// SYSTEM INFO's hidden reveal covers the lines it lands on, so what they say cannot show
// through it.
void test_sysinfo_reveal_covers_the_page_under_it() {
    const auto under = [](const char* title, float hold) {
        Framebuffer fb(kActiveW, kActiveH);
        SysInfoView v;
        v.fwVersion = "";
        v.equippedTitle = title;
        v.captureEnabled = true;
        v.handshakesSeen = static_cast<int>(std::strlen(title));
        v.holdFrac = hold;
        drawSysInfo(fb, v);
        std::vector<Rgb565> px;
        for (int y = 160; y < kActiveH; ++y)
            for (int x = 0; x < kActiveW; ++x) px.push_back(fb.get(x, y));
        return px;
    };
    CHECK(under("NONE", 0.0f) != under("SIREN SLAYER", 0.0f));
    CHECK(under("NONE", 0.5f) == under("SIREN SLAYER", 0.5f));
}

// A value as long as the longest background name keeps its own column: the label gives way
// instead of being printed under it.
void test_cfg_row_label_yields_to_a_long_value() {
    const CfgRows rows = cfgGroupRows(CfgScreen::Device);
    const int n = rows.n;
    CfgDeviceView v;
    v.cursor = rows.indexOf(CfgScreen::Background);
    const char* longest = "";
    for (const BackgroundDef& b : kBackgrounds)
        if (textWidth(b.name) > textWidth(longest)) longest = b.name;
    v.background = longest;
    Framebuffer page(kActiveW, kActiveH);
    drawCfgDevice(page, v);

    const int rowY = kRowTop + (v.cursor - listScrollTop(v.cursor, n, kVisibleRows)) * kRowH;
    const int textY = rowY + (kRowH - kFontH) / 2;
    const int valueX = kActiveW - kMargin - textWidth(longest);
    Framebuffer alone(kActiveW, kActiveH);
    alone.clear(palColor(Pal::PAPER));
    drawRowSelection(alone, rowY, kRowH);
    drawText(alone, valueX, textY, longest, palColor(Pal::INK_DIM));
    for (int y = textY; y < textY + kFontH; ++y)
        for (int x = valueX; x < kActiveW - kMargin; ++x)
            CHECK(page.get(x, y) == alone.get(x, y));
}

// A list that scrolls shows that it does: DEVICE holds more rows than fit.
void test_cfg_device_shows_its_scrollbar() {
    CHECK(cfgGroupRows(CfgScreen::Device).n > kVisibleRows);
    Framebuffer fb(kActiveW, kActiveH);
    drawCfgDevice(fb, CfgDeviceView{});
    CHECK(fb.get(kActiveW - 3, kRowTop) == palColor(Pal::INK_DIM));    // the thumb, at the top
    CHECK(fb.get(kActiveW - 3, kRowTop + kVisibleRows * kRowH - 1) == palColor(Pal::TRACK));
}

// The panel dims, then goes dark, and one press brings it all the way back from either.
void test_panel_dims_then_goes_dark() {
    PanelPower p(PanelTimes{20000, 30000}, PanelTimes{60000, 90000});
    uint32_t t = 0xFFFFF000u;   // the clock may wrap while it waits
    p.noteActivity(t);
    CHECK(!p.tick(t + 19999, PanelWatch::None) && p.state() == PanelState::Lit);
    CHECK(p.tick(t + 20000, PanelWatch::None) && p.state() == PanelState::Dimmed);
    CHECK(!p.tick(t + 20001, PanelWatch::None));                        // told once
    CHECK(p.noteActivity(t += 25000) == PanelState::Dimmed);
    CHECK(p.state() == PanelState::Lit);

    CHECK(!p.tick(t += 60000, PanelWatch::Read) && p.state() == PanelState::Lit);   // held awake
    p.tick(t + 20000, PanelWatch::None);
    CHECK(p.tick(t += 30000, PanelWatch::None) && p.dark());            // counted from the hold ending
    CHECK(!p.tick(t += 5000, PanelWatch::Read) && p.dark());             // a hold does not wake it
    CHECK(p.noteActivity(t) == PanelState::Dark);
    CHECK(p.state() == PanelState::Lit && !p.tick(t + 1, PanelWatch::None));

    // A walk is watched for longer, and then goes dark too.
    p.noteActivity(t);
    CHECK(!p.tick(t + 59999, PanelWatch::Walk));
    CHECK(p.tick(t + 60000, PanelWatch::Walk) && p.state() == PanelState::Dimmed);
    CHECK(p.tick(t + 90000, PanelWatch::Walk) && p.dark());

    PanelPower always(PanelTimes{0, 0}, PanelTimes{0, 0});
    CHECK(!always.tick(0x7FFFFFFFu, PanelWatch::None) && always.state() == PanelState::Lit);
}

// The processor only sleeps when nothing needs it, and never past the next thing booked.
void test_idle_sleep_wakes_for_what_is_booked() {
    constexpr uint32_t kLongest = 120000;
    IdleReadings r;
    CHECK(idleSleepMs(r, kLongest) == 0);                    // a lit panel
    r.panelDark = true;
    CHECK(idleSleepMs(r, kLongest) == kLongest);
    for (bool IdleReadings::*busy : {&IdleReadings::radioInUse, &IdleReadings::usbHost,
                                     &IdleReadings::soundPlaying}) {
        IdleReadings b = r;
        b.*busy = true;
        CHECK(idleSleepMs(b, kLongest) == 0);
    }
    r.msToRadio = 9000;
    CHECK(idleSleepMs(r, kLongest) == 9000);
    r.msToDeadline = 2000;                                   // an update's restart
    CHECK(idleSleepMs(r, kLongest) == 2000);
    r.msToDeadline = 0;
    CHECK(idleSleepMs(r, kLongest) == 0);
}

// A battery screen is read as it comes up and then at its pace. The radio is watched whether
// or not the panel is lit, or a capture in a pocket runs the pack flat.
void test_battery_is_read_for_whoever_needs_it() {
    constexpr uint32_t kEvery = 60000;
    BatterySampler s(kEvery);
    BatteryReaders nobody, info, face, radio;
    info.sysInfo = true;
    face.hackerFace = true;
    radio.radioInUse = true;
    uint32_t t = 100000;
    CHECK(!s.due(nobody, t));
    CHECK(s.due(info, t));                                   // just come up
    CHECK(!s.due(info, t + kEvery - 1));
    CHECK(s.due(info, t += kEvery));
    CHECK(s.due(face, t + 1));                               // a different one
    CHECK(!s.due(nobody, t += 1));
    CHECK(s.due(face, t + 2));                               // back again

    t += 2;
    CHECK(!s.due(radio, t + kEvery - 1));                    // it comes and goes with sweeps
    CHECK(s.due(radio, t += kEvery));
    CHECK(!s.due(radio, t + 1));
}

// Only the exact line, early in the boot and once, may erase the card.
void test_serial_format_ask_is_exact_and_brief() {
    const auto send = [](SerialFormatAsk& a, const char* text) {
        bool asked = false;
        for (const char* p = text; *p; ++p) asked = a.feed(*p) || asked;
        return asked;
    };
    SerialFormatAsk a;
    CHECK(!send(a, "MALSD FORMAT"));                         // the line has not ended
    CHECK(send(a, "\r"));
    CHECK(!send(a, "\nMALSD FORMA\nMALSD FORMAT X\nmalsd format\n"));
    CHECK(!send(a, "a line far too long to be it MALSD FORMAT\n"));
    CHECK(send(a, "MALSD FORMAT\n"));                        // ...and the next is read afresh
    CHECK(a.allowed(SerialFormatAsk::kWindowMs));
    a.spend();
    CHECK(!a.allowed(1000));
    SerialFormatAsk late;
    CHECK(!late.allowed(SerialFormatAsk::kWindowMs + 1));
    CHECK(!late.allowed(5));                                 // the boot clock wrapped
}

// The host build's UI key steps through all three carousel looks and comes back round.
void test_the_ui_key_steps_through_every_mode() {
    Game g{StartMode::Hatched};
    const UiMode first = g.settingsRecord().uiMode;
    std::set<UiMode> seen;
    for (int i = 0; i < 3; ++i) {
        g.cycleUiMode();
        seen.insert(g.settingsRecord().uiMode);
    }
    CHECK(seen.size() == 3 && g.settingsRecord().uiMode == first);
}
