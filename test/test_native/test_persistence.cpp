// test_persistence.cpp: native gates for the save format, its migrations and ARCH.
#include "test_gates.h"

#include <functional>

#include "version.h"

#include "core/content/creatures/creature_lines.h"
#include "core/content/content_backgrounds.h"   // kBackgrounds: a pick the round trip can name
#include "core/content/content_themes.h"
#include "core/render/palette.h"                // palThemeByName: the settings gates name a set

// The LOADOUT hub's back-out chain, and EXPL's nested list.
void test_loadout_expl_nav() {
    Framebuffer fb(kActiveW, kActiveH);
    // MODS opens on the hub; MOVES is one row in, and its move picker one more. C
    // walks all three back out in order (picker -> slot list -> hub -> carousel),
    // so the hub costs exactly one press and never swallows the one that leaves.
    { Game g{StartMode::Hatched}; enterLoadoutTab(g, 1);
      CHECK(g.nav() == Game::Nav::Submenu);
      g.render(fb); CHECK(hasDarkInk(fb, 0, 0, kActiveW, kActiveH));
      tapB(g);                                       // slot 1 -> move picker
      CHECK(g.nav() == Game::Nav::Detail);
      g.render(fb); CHECK(hasDarkInk(fb, 0, 0, kActiveW, kActiveH));
      tapC(g);                  // back to the slot list
      CHECK(g.nav() == Game::Nav::Submenu);
      tapC(g);                  // back to the hub: still L2
      CHECK(g.nav() == Game::Nav::Submenu);
      g.render(fb); CHECK(hasDarkInk(fb, 0, 0, kActiveW, kActiveH));
      tapC(g);
      CHECK(g.nav() == Game::Nav::Cursor); }

    // PRACTISE has no list of its own: the hub row opens straight into the tier pick
    // (L3), and C from there returns to the hub rather than to an empty level.
    { Game g{StartMode::Hatched}; enterLoadoutTab(g, 2);
      CHECK(g.nav() == Game::Nav::Detail);
      g.render(fb); CHECK(hasDarkInk(fb, 0, 0, kActiveW, kActiveH));
      tapC(g);
      CHECK(g.nav() == Game::Nav::Submenu);
      tapC(g);
      CHECK(g.nav() == Game::Nav::Cursor); }

    // EXPL opens on the picker's STORY row. B opens the area list, B drills into area 0, and B arms
    // its first sub-area, which returns to the habitat. Any sub-area of an OPEN area can be armed,
    // and area 1's stay locked until area 0 clears.
    { Game g{StartMode::Hatched}; enterSubmenuId(g, SubmenuId::Expl);
      CHECK(g.nav() == Game::Nav::Submenu);
      g.render(fb); CHECK(hasDarkInk(fb, 0, 0, kActiveW, kActiveH));
      g.onButton(press(Button::B));                  // STORY -> the area list
      g.onButton(press(Button::B));                  // drill into area 0
      g.onButton(press(Button::B));                  // arm sub-area 1 (index 0)
      CHECK(g.nav() == Game::Nav::Idle);
      CHECK(g.exploreWalk().active && g.exploreWalk().sector == 0 && g.exploreWalk().sub == 0);
      // Re-open with explore-mode RUNNING: EXPL resumes inside area 0 with the cursor
      // already on the armed sub-area (no drill press), so A advances straight to
      // sub-area 2 and B arms it.
      enterSubmenuId(g, SubmenuId::Expl);
      g.onButton(press(Button::A));                  // sub-area 1 -> sub-area 2
      g.onButton(press(Button::B));                  // arm explore on sub-area 2
      CHECK(g.nav() == Game::Nav::Idle && g.exploreWalk().sub == 1);
      bool fl[kExplSectors] = {g.operatorRecord().world.areaCleared(0),
                               g.operatorRecord().world.areaCleared(1)};
      CHECK(!ladderAreaOpen(1, fl)); }               // area 1 locked until area 0 clears
}

// ===========================================================================
// Persistence
// ===========================================================================

// The save blob round-trips: every field survives serialize -> deserialize.
void test_save_roundtrip() {
    SaveData a;
    std::strcpy(a.active.id, "paypup");
    a.active.hunger = 42; a.active.frag = 13; a.active.happy = 88; a.active.mistakes = 3;
    a.active.debuffs = 2; a.active.ghost = 1; a.active.timeInStageMs = 123456; a.active.generation = 4;
    a.op.bits = 777; std::strcpy(a.op.hackerTag, "L33T_HAXX0R");
    a.op.lifetimeUptimeMs = 99999; a.op.lifetimeSteps = 12; a.op.petsRaised = 4;
    a.items.push_back(SaveStack{"dyno_nuggets", 3});
    a.items.push_back(SaveStack{"yubi_cookie", 1});
    a.active.equippedMods[0] = SaveId{"firewall_patch"};
    SaveLogEntry le; le.type = static_cast<uint8_t>(LogEventType::ItemUsed);
    std::strcpy(le.text, "USED YUBI-COOKIE"); a.log.push_back(le);
    SaveStoredPet sp; std::strcpy(sp.id, "cryptoshell");
    sp.hunger = 60; sp.generation = 2; sp.defragCount = 9;  // v16: rack pet's tally
    a.op.rack.push_back(sp);
    a.active.ownedMoves.push_back(SaveId{"packet_storm"});
    a.active.ownedMoves.push_back(SaveId{"fork_bomb"});
    a.active.equippedMoves[0] = SaveId{"packet_storm"};
    a.active.combatXp = 35; a.active.combatLevel = 2;
    a.op.sectorCleared = {1, 0};                 // v8: sector 0 cleared, sector 1 not
    a.active.bootHatchRemainMs = 424242;             // v9: an egg mid-incubation
    a.op.titlesUnlocked = 0x3; a.op.equippedTitle = 1;  // v10: both Titles, sector 1 equipped
    a.op.bossUnlocked = {1, 1};                   // v12: both sectors' bosses unlocked
    a.op.subCleared = {0x07, 0x00};               // v13: area 0 subs 1-3 cleared, area 1 none
    a.op.subBossUnlocked = {0x0F, 0x01};          // v13: area 0 subs 1-4 unlocked, area 1 sub 1
    a.settings.brightness = 2;                          // v14: a non-default backlight level
    a.active.defragCount = 12;                        // v16: the active pet's defrag tally
    a.op.bwUpgradeCount = 5;                       // v19: Hacker SHOP bandwidth upgrades bought
    a.settings.apEnabled = 1;                            // v20: 'Pedia local-AP toggle

    SaveData b;
    CHECK(deserializeSave(serializeSave(a), b));
    CHECK(std::strcmp(b.active.id, "paypup") == 0);
    CHECK(b.active.hunger == 42 && b.active.frag == 13 && b.active.happy == 88 && b.active.mistakes == 3);
    CHECK(b.active.debuffs == 2 && b.active.ghost == 1);
    CHECK(b.active.timeInStageMs == 123456u && b.active.generation == 4);
    CHECK(b.op.bits == 777 && std::strcmp(b.op.hackerTag, "L33T_HAXX0R") == 0);
    CHECK(b.op.lifetimeUptimeMs == 99999u && b.op.lifetimeSteps == 12u && b.op.petsRaised == 4);
    CHECK(b.items.size() == 2 && std::strcmp(b.items[0].id, "dyno_nuggets") == 0 &&
          b.items[0].qty == 3);
    CHECK(std::strcmp(b.active.equippedMods[0].id, "firewall_patch") == 0 && b.active.equippedMods[1].id[0] == '\0');
    CHECK(b.log.size() == 1 && std::strcmp(b.log[0].text, "USED YUBI-COOKIE") == 0);
    CHECK(b.op.rack.size() == 1 && std::strcmp(b.op.rack[0].id, "cryptoshell") == 0 &&
          b.op.rack[0].generation == 2);
    CHECK(b.active.ownedMoves.size() == 2 && std::strcmp(b.active.ownedMoves[0].id, "packet_storm") == 0);
    CHECK(std::strcmp(b.active.equippedMoves[0].id, "packet_storm") == 0 &&
          b.active.equippedMoves[1].id[0] == '\0');
    CHECK(b.active.combatXp == 35 && b.active.combatLevel == 2);
    CHECK(b.op.sectorCleared.size() == 2 && b.op.sectorCleared[0] == 1 &&
          b.op.sectorCleared[1] == 0);
    CHECK(b.active.bootHatchRemainMs == 424242u);
    CHECK(b.op.titlesUnlocked == 0x3u && b.op.equippedTitle == 1);
    CHECK(b.op.bossUnlocked.size() == 2 && b.op.bossUnlocked[0] == 1 &&
          b.op.bossUnlocked[1] == 1);
    CHECK(b.op.subCleared.size() == 2 && b.op.subCleared[0] == 0x07 && b.op.subCleared[1] == 0x00);
    CHECK(b.op.subBossUnlocked.size() == 2 && b.op.subBossUnlocked[0] == 0x0F &&
          b.op.subBossUnlocked[1] == 0x01);
    CHECK(b.settings.brightness == 2);                  // v14: the backlight level round-trips
    CHECK(b.active.defragCount == 12);                          // v16: active defrag tally
    CHECK(b.op.rack.size() == 1 && b.op.rack[0].defragCount == 9);  // v16: rack pet tally
    CHECK(b.op.bwUpgradeCount == 5);                         // v19: SHOP bandwidth upgrades
    CHECK(b.settings.apEnabled == 1);                              // v20: 'Pedia AP toggle round-trips
}

// the CFG Brightness row cycles a discrete level and B applies it to the
// live, persisted setting; setBrightness clamps out-of-range input.
void test_cfg_brightness_apply() {
    Game g{StartMode::Hatched};
    CHECK(g.settingsRecord().brightness == kBrightnessDefault);  // starts brightest
    // Clamp guards.
    g.setBrightness(-5);  CHECK(g.settingsRecord().brightness == 0);
    g.setBrightness(999); CHECK(g.settingsRecord().brightness == kBrightnessLevels - 1);

    // Drive it through the CFG UI: CFG -> DEVICE -> BRIGHTNESS, cycle once, apply.
    g.setBrightness(0);                            // known start
    enterCfgTarget(g, CfgScreen::Brightness);      // the picker starts on the applied 0
    CHECK(g.nav() == Game::Nav::Detail);
    g.onButton(press(Button::A));                  // cycle 0 -> 1
    g.onButton(press(Button::B));                  // apply -> back to DEVICE
    CHECK(g.cfgScreen() == CfgScreen::Device);
    CHECK(g.settingsRecord().brightness == 1);  // the live level changed + persists
}

// equip + persist: a Title equipped via the CFG picker survives a reboot, and
// Titles are player-level (a pet reset keeps them, like sector-clear flags).
void test_zone_titles_equip_via_cfg_and_persist() {
    MemSaveStore store;
    {
        Game g(StartMode::Hatched, "paypup", &store);
        // No Titles yet -> nothing equipped, "NONE" shown.
        CHECK(g.operatorRecord().world.equippedTitle == -1);
        CHECK(std::strcmp(g.equippedTitleName(), "NONE") == 0);
        // Grant both (the real path is a sector clear; debug mirrors the grant).
        g.unlockTitle(0);
        CHECK(g.operatorRecord().world.equippedTitle == 0);            // first Title auto-equips
        g.unlockTitle(1);
        CHECK(g.operatorRecord().world.equippedTitle == 0);  // a later grant doesn't re-equip

        // Equip sector 1's Title through the CFG Titles picker.
        enterCfgTarget(g, CfgScreen::Titles);     // the picker starts on equipped=0
        CHECK(g.nav() == Game::Nav::Detail);
        g.onButton(press(Button::A));             // cycle 0 -> 1 (next unlocked)
        g.onButton(press(Button::B));             // apply -> back to the list
        CHECK(g.nav() == Game::Nav::Submenu);
        CHECK(g.operatorRecord().world.equippedTitle == 1);
        CHECK(std::strcmp(g.equippedTitleName(), sectorTitle(1)) == 0);
        g.tick(kSaveAutosaveMs + kHeartbeatMs);   // persist the equip
    }
    {
        // Reboot over the same store: unlocks + the equip are restored.
        Game g(StartMode::FreshHatch, "paypup", &store);
        pickFirstEggLine(g);
        CHECK(g.operatorRecord().world.titleUnlocked(0) &&
              g.operatorRecord().world.titleUnlocked(1));
        CHECK(g.operatorRecord().world.equippedTitle == 1);
        CHECK(std::strcmp(g.equippedTitleName(), sectorTitle(1)) == 0);
        // Player-level: a pet reset keeps the earned Titles (like sectorCleared).
        g.resetToHatch();
        CHECK(g.operatorRecord().world.titleUnlocked(0) &&
              g.operatorRecord().world.titleUnlocked(1));
        CHECK(g.operatorRecord().world.equippedTitle == 1);
    }
}

// picker ring: A cycles NONE + unlocked Titles only, skipping locked ones.
void test_zone_titles_picker_skips_locked() {
    Game g{StartMode::Hatched};
    g.unlockTitle(1);                        // unlock ONLY sector 1 (0 stays locked)
    CHECK(g.operatorRecord().world.equippedTitle == 1);  // auto-equipped the first earned
    enterCfgTarget(g, CfgScreen::Titles);         // the picker focus starts on 1
    g.onButton(press(Button::A));                 // 1 -> wraps past locked 0 to NONE(-1)
    g.onButton(press(Button::B));                 // equip NONE
    CHECK(g.operatorRecord().world.equippedTitle == -1);
    CHECK(std::strcmp(g.equippedTitleName(), "NONE") == 0);
}

// A missing / bad-magic / too-old / truncated blob deserializes as empty.
void test_save_version_and_empty() {
    SaveData out;
    CHECK(!deserializeSave({}, out));                       // empty -> false
    CHECK(out.active.id[0] == '\0');                         // left defaulted
    std::vector<uint8_t> junk = {'X', 'X', 'X', 'X', 1, 0};
    CHECK(!deserializeSave(junk, out));                     // bad magic
    SaveData a; std::strcpy(a.active.id, "paypup");
    auto blob = serializeSave(a);
    blob[4] = 0; blob[5] = 0;                               // below kOldestAcceptedVersion
    CHECK(!deserializeSave(blob, out));
    auto trunc = serializeSave(a); trunc.resize(10);        // cut mid-stream
    CHECK(!deserializeSave(trunc, out));
    CHECK(out.active.id[0] == '\0');
}

// A blob from a NEWER build still loads. This is the OTA rollback: an image boots on
// trial, rewrites the save at its own version, and the bootloader can then put the
// previous firmware back underneath it. Rejecting that blob would deserialize as empty
// (a fresh hatch with the pet, the rack and the records gone), so the reader takes the
// prefix it understands and drops only the tail it doesn't.
void test_save_from_a_newer_build_still_loads() {
    SaveData a;
    std::strcpy(a.active.id, "paypup");
    a.active.hunger = 61; a.active.happy = 43; a.op.bits = 777;
    auto blob = serializeSave(a);

    // Stamp it a version ahead and append a tail this build knows nothing about: the
    // exact shape every version bump here adds.
    const uint16_t future = kSaveVersion + 1;
    blob[4] = static_cast<uint8_t>(future);
    blob[5] = static_cast<uint8_t>(future >> 8);
    for (int i = 0; i < 32; ++i) blob.push_back(static_cast<uint8_t>(0xA5));

    SaveData out;
    CHECK(deserializeSave(blob, out));
    CHECK(std::strcmp(out.active.id, "paypup") == 0);        // the pet survives a rollback
    CHECK(out.active.hunger == 61);
    CHECK(out.active.happy == 43);
    CHECK(out.op.bits == 777);
}

// A v75 blob with every field of the active pet set (built from a SaveData by the v75
// codec). Each field sits where the version that added it put it, which is what lets an
// older build read the pet after an OTA rollback.
static const char* const kActivePetV75Blob =
    "4d414c314b007061797075700000000000000000000000000000000000002a00"
    "00000d0000005800000003000000020000000140e20100040000000000000000"
    "0000000000000000000000000000000000000000040000000000000003006669"
    "726577616c6c5f70617463680000000000000000000000000000000000000000"
    "0000000000000000000000000000636c6f636b5f73706565645f626f6f737400"
    "000000000000000000000300717569636b5f6a61620000000000000000000000"
    "000000007061636b65745f73746f726d000000000000000000000000666f726b"
    "5f626f6d6200000000000000000000000000000004007061636b65745f73746f"
    "726d000000000000000000000000000000000000000000000000000000000000"
    "0000000000000000000000000000000000000000000000000000000000000000"
    "0000000000000000000000000000000000000000000023000000030000000000"
    "0000000000000000000000000000000000000000000000000000ffffffff0400"
    "01000000000000000200000000000000000000000000030000000a0000000000"
    "070000000000000000000000000000000c000000000000000000000000010101"
    "0000000004000102000000000000000000000000000000000000000000000000"
    "000001000028db0b000000000000000000000900000000000000000000000000"
    "0000000000000000000000000000000000000000000000000000000000000000"
    "0000000000000000000000000000000000000000000000000000000000000000"
    "0000000000000000008813000000000000000000000000000002000000000000"
    "0000000000000000000000000000000000000000000001000000000000000000"
    "0000010000001900000000000000000000000000000204010000000002007370"
    "616d000000000000000000000000000000000000000064796e6f5f6e75676765"
    "7473000000000000000000000000040000000000000000000000000000000000"
    "00000000000000000000000000000001020200000000017370616d0000000000"
    "0000000000000000000000000000000100000000000064003200102700000000";

static std::vector<uint8_t> activePetV75Blob() {
    std::vector<uint8_t> out;
    for (const char* p = kActivePetV75Blob; p[0] && p[1]; p += 2)
        out.push_back(static_cast<uint8_t>(std::stoi(std::string(p, 2), nullptr, 16)));
    return out;
}

// The v75 blob reads into SaveData::active and activeArmed field by field, and writes
// back with the same bytes up to its end, except the retired v15 list, which goes out
// empty: the record moved in SaveData, not on the wire.
void test_save_active_pet_reads_from_a_v75_blob() {
    const std::vector<uint8_t> blob = activePetV75Blob();
    CHECK(blob.size() > 6 && blob[4] == 75 && blob[5] == 0);
    SaveData d;
    CHECK(deserializeSave(blob, d));
    const SaveStoredPet& a = d.active;
    CHECK(std::strcmp(a.id, "paypup") == 0);
    CHECK(a.hunger == 42 && a.frag == 13 && a.happy == 88 && a.mistakes == 3);
    CHECK(a.debuffs == 2 && a.ghost == 1);
    CHECK(a.timeInStageMs == 123456u && a.generation == 4);
    CHECK(std::strcmp(a.equippedMods[0].id, "firewall_patch") == 0);
    CHECK(a.equippedMods[1].id[0] == '\0');
    CHECK(std::strcmp(a.equippedMods[2].id, "clock_speed_boost") == 0);
    CHECK(a.ownedMoves.size() == 3 && std::strcmp(a.ownedMoves[2].id, "fork_bomb") == 0);
    CHECK(std::strcmp(a.equippedMoves[0].id, "packet_storm") == 0);
    CHECK(a.equippedMoves[1].id[0] == '\0');
    CHECK(a.combatXp == 35 && a.combatLevel == 3);
    CHECK(a.statPoints[0] == 1 && a.statPoints[1] == 0 && a.statPoints[2] == 2);
    CHECK(a.slotKinds[0] == 1 && a.slotKinds[1] == 2 && a.slotKinds[2] == 0);
    CHECK(a.defragCount == 12);
    CHECK(a.shieldActive == 1 && a.shieldSpent == 1 && a.yubiSpent == 1);
    CHECK(a.bestDeepWebDepth == 9 && a.bestDarkWebDepth == 4);
    CHECK(a.dyingElapsedMs == 5000u);
    CHECK(a.bandwidthRegenBonusMin == 2);
    CHECK(a.statBonus[0] == 1 && a.statBonus[3] == 1 && a.xpRateBonusPct == 25);
    CHECK(a.usbBranch == 2 && a.usbSoak == 4 && a.usbHold == 1);
    CHECK(a.foodsEaten.size() == 2 && std::strcmp(a.foodsEaten[1].id, "dyno_nuggets") == 0);
    CHECK(std::strcmp(a.favouriteFood, "spam") == 0 && a.favouriteFound == 1);
    CHECK(a.bondBp[0] == 100 && a.bondBp[1] == 50 && a.bondBp[2] == 10000);
    CHECK(a.usbDivert == 1);
    CHECK(d.activeArmed.backupShieldUntilMs == 777000u);

    // The v15 list as the blob holds it: ten u16 counts behind their length, after the
    // brightness word. Everything past it still reading right is the checks above.
    const uint8_t counts[] = {3, 0, 0, 0, 10, 0, 0, 0, 0, 0, 7, 0};
    std::vector<uint8_t> want = blob;
    const auto run = std::search(want.begin(), want.end(), std::begin(counts), std::end(counts));
    CHECK(run != want.end());
    if (run == want.end()) return;
    *(run + 4) = 0;
    want.erase(run + 6, run + 6 + 10 * 2);

    // Past the version word, a newer writer only ever appends.
    const std::vector<uint8_t> again = serializeSave(d);
    CHECK(again.size() >= want.size());
    CHECK(std::equal(want.begin() + 6, want.end(), again.begin() + 6));
}

// ...and boots into the Pet record through Pet::thawed, with the armed part the save
// keeps.
void test_save_active_pet_loads_from_a_v75_blob() {
    MemSaveStore store;
    store.save(activePetV75Blob());
    Game g(StartMode::FreshHatch, "malbear", &store);
    const Pet& p = g.petRecord();
    CHECK(p.creature && std::strcmp(p.creature->id, "paypup") == 0);
    CHECK(p.model.hunger() == 42 && p.model.fragmentation() == 13 && p.model.happiness() == 88);
    CHECK(p.model.careMistakes() == 3 && p.model.hasGhost());
    CHECK(p.generation == 4 && p.level == 3 && p.xp == 35);
    CHECK(p.statPoints[0] == 1 && p.statPoints[2] == 2);
    CHECK(p.slotKinds[0] == SlotKind::Attack && p.slotKinds[1] == SlotKind::Defend);
    CHECK(p.moves.owns("quick_jab") && p.moves.owns("packet_storm") && p.moves.owns("fork_bomb"));
    CHECK(p.moves.equipped(0) && std::strcmp(p.moves.equipped(0), "packet_storm") == 0);
    CHECK(p.mods.equipped(0) && std::strcmp(p.mods.equipped(0), "firewall_patch") == 0);
    CHECK(p.mods.equipped(1) == nullptr);
    CHECK(p.mods.equipped(2) && std::strcmp(p.mods.equipped(2), "clock_speed_boost") == 0);
    CHECK(p.defragCount == 12 && p.bestDepth[kDeepWebZone] == 9 && p.bestDepth[kDarkWebZone] == 4);
    CHECK(p.dying.elapsedMs == 5000u && !p.dying.armed());
    CHECK(p.grants.restorePoint == RestorePoint::Armed && p.grants.yubiSpent);
    // It was saved when the port took several, and keeps the one that would not come out.
    CHECK(p.usb.holds(UsbDevice::Halt) && p.usb.soakFactor == 1);
    CHECK(p.upgrades.bandwidthRegenMin == 2 && p.upgrades.xpRatePct == 25);
    CHECK(p.upgrades.statBonus[0] == 1 && p.upgrades.statBonus[3] == 1);
    CHECK(p.upgrades.favouriteFood && std::strcmp(p.upgrades.favouriteFood->id, "spam") == 0);
    CHECK(p.upgrades.favouriteFound);
    CHECK(p.upgrades.bondBp[0] == 100 && p.upgrades.bondBp[2] == 10000);
    CHECK(p.foodsEaten.size() == 2);
    CHECK(p.armed.backupShield.saved() == 777000u);
}

// One field of a record, and an edit that moves it off its default. The edit may first set
// what the field needs around it, which `needs` sets alone.
template <class Record>
struct SavedField {
    const char* name;
    void (*set)(Record&, const ContentRegistry&);
    void (*needs)(Record&, const ContentRegistry&) = nullptr;
};

// Every field, one at a time: moving it changes what is written, and reading that back
// writes the same again. The first half is what notices a field the writer dropped. A
// second save drops it too, so comparing one save with the next cannot.
template <class Record, class Write, class Read, size_t N>
void checkEveryFieldIsSaved(const Record& blank, const SavedField<Record> (&fields)[N],
                            Write write, Read read) {
    const ContentRegistry reg = ContentRegistry::embedded();
    for (const SavedField<Record>& f : fields) {
        Record without = blank;
        if (f.needs) f.needs(without, reg);
        Record with = without;
        f.set(with, reg);
        const SaveData written = write(with, reg);
        const bool noticed = serializeSave(written) != serializeSave(write(without, reg));
        SaveData off;
        const bool decoded = deserializeSave(serializeSave(written), off);
        const bool same = serializeSave(write(read(off, reg), reg)) == serializeSave(written);
        if (!noticed || !decoded || !same)
            std::printf("  %s: %s\n", f.name, noticed ? "does not load back" : "is not saved");
        CHECK(noticed && decoded && same);
    }
}

// The active pet: what is stored with it, and the armed part only the active one keeps.
void test_every_pet_field_is_saved() {
    using R = const ContentRegistry&;
    static const SavedField<Pet> fields[] = {
        {"creature", [](Pet& p, R r) { p.creature = r.creature("kalico"); }},
        {"hunger", [](Pet& p, R) { p.model.setHunger(41); }},
        {"fragmentation", [](Pet& p, R) { p.model.setFragmentation(17); }},
        {"happiness", [](Pet& p, R) { p.model.setHappiness(33); }},
        {"care mistakes", [](Pet& p, R) { p.model.setCareMistakes(2); }},
        {"debuffs", [](Pet& p, R) { p.model.setDebuffs(1); }},
        {"ghost", [](Pet& p, R) { p.model.setGhost(true); }},
        {"generation", [](Pet& p, R) { p.generation = 6; }},
        {"defrags", [](Pet& p, R) { p.defragCount = 5; }},
        {"DeepWeb depth", [](Pet& p, R) { p.bestDepth[kDeepWebZone] = 8; }},
        {"DarkWeb depth", [](Pet& p, R) { p.bestDepth[kDarkWebZone] = 7; }},
        {"regen upgrade", [](Pet& p, R) { p.upgrades.bandwidthRegenMin = 2; }},
        {"stat upgrade", [](Pet& p, R) { p.upgrades.statBonus[3] = 1; }},
        {"XP upgrade", [](Pet& p, R) { p.upgrades.xpRatePct = 25; }},
        {"first bond", [](Pet& p, R) { p.upgrades.bondBp[0] = 40; }},
        {"last bond", [](Pet& p, R) { p.upgrades.bondBp[kBondSources - 1] = 50; }},
        {"favourite dish", [](Pet& p, R r) { p.upgrades.favouriteFood = r.item("spam"); }},
        {"favourite found", [](Pet& p, R) { p.upgrades.favouriteFound = true; }},
        {"favourite cabinet",
         [](Pet& p, R) { p.upgrades.favouriteCabinet = &arcadeGames()[1]; }},
        {"cabinet found", [](Pet& p, R) { p.upgrades.cabinetFound = true; }},
        {"dishes eaten", [](Pet& p, R r) { p.foodsEaten.push_back(r.item("spam")); }},
        {"shield up", [](Pet& p, R) { p.grants.restorePoint = RestorePoint::Armed; }},
        {"shield spent", [](Pet& p, R) { p.grants.restorePoint = RestorePoint::Spent; }},
        {"Yubi-Cookie spent", [](Pet& p, R) { p.grants.yubiSpent = true; }},
        {"USB branch", [](Pet& p, R) { p.usb = {UsbDevice::Bad}; }},
        {"USB soak", [](Pet& p, R) { p.usb = UsbPatch::soak(4); }},
        {"USB hold", [](Pet& p, R) { p.usb = {UsbDevice::Halt}; }},
        {"level", [](Pet& p, R) { p.level = 9; }},
        {"XP", [](Pet& p, R) { p.xp = 21; }},
        {"stat points", [](Pet& p, R) { p.statPoints[2] = 3; }},
        {"slot kinds", [](Pet& p, R) { p.slotKinds[1] = SlotKind::Defend; }},
        {"moves owned", [](Pet& p, R) { p.moves.grant("fork_bomb"); }},
        {"moves worn", [](Pet& p, R) { p.moves.equip(1, "fork_bomb"); },
         [](Pet& p, R) { p.moves.grant("fork_bomb"); }},
        {"mods worn", [](Pet& p, R) { p.mods.setEquipped(1, "raid_mirror"); }},
        {"time in stage", [](Pet& p, R) { p.stageEnteredMs = 4000; }},
        {"incubation", [](Pet& p, R) { p.bootHatchRemainMs = 9000; }},
        {"dying window", [](Pet& p, R) { p.dying.elapsedMs = 700; }},
        {"divert", [](Pet& p, R) { p.usb = {UsbDevice::Ambig}; }},
        {"Backup Drive", [](Pet& p, R) { p.armed.backupShield = Deadline::loaded(99000); }},
        {"patch buff", [](Pet& p, R) { p.armed.patchBuff = Deadline::loaded(88000); }},
    };
    constexpr uint32_t kNow = 10000;
    Pet blank;
    blank.moves.grant(blank.moves.defaultMove());   // as every pet owns it
    checkEveryFieldIsSaved(
        blank, fields,
        [](const Pet& p, R) {
            SaveData d;
            d.active = p.stored(kNow);
            d.activeArmed = p.armed.saved();
            return d;
        },
        [](const SaveData& d, R r) {
            Pet p = Pet::thawed(d.active, r, kNow);
            p.armed = PetArmed::loaded(d.activeArmed);
            return p;
        });
}

// What is armed for the next dive is not kept through a reboot, and a Backup Drive and a
// divert are.
void test_a_reboot_keeps_the_drive_and_drops_the_dive_arming() {
    MemSaveStore store;
    uint32_t until = 0;
    {
        Game g{StartMode::Hatched, "paypup", &store};
        for (const char* id : {"backup_drive", "ambig_usb", "deep_learning_module"}) {
            g.inventory().add(id, 1);
            useItem(g, id);
        }
        CHECK(g.backupShieldArmed() && g.petRecord().usb.holds(UsbDevice::Ambig));
        CHECK(g.petRecord().armed.gear[kDeepWebZone].next.depthMultiplier == 2);
        until = g.petRecord().armed.backupShield.saved();
        CHECK(g.saveNow());
    }
    Game g(StartMode::FreshHatch, "malbear", &store);
    CHECK(g.backupShieldArmed() && g.petRecord().usb.holds(UsbDevice::Ambig));
    CHECK(g.petRecord().armed.backupShield.saved() == until);
    CHECK(g.petRecord().armed.gear[kDeepWebZone].next.depthMultiplier == 1);
}

// Settings are set once and forgotten: a change is on flash inside the save debounce, so it
// outlives the battery being pulled, and an update leaves every one where it was.
void test_settings_survive_power_loss_and_updates() {
    MemSaveStore store;
    {
        Game g{StartMode::Hatched, "malbear", &store};
        g.tick(1000);
        g.setLinkMode(LinkMode::Responsive);
        g.setUiMode(UiMode::IconsOnly);
        g.setCareAlerts(false);
        g.setBrightness(1);
        g.setSoundMode(SoundMode::AlertsOnly);
        g.setVolume(1);
        g.setAuditMode(AuditMode::Scan);
        g.setApEnabled(true);
        g.tick(1000 + kHeartbeatMs);
        g.tick(1000 + kHeartbeatMs + kSaveDebounceMs);
    }                                                // no saveNow: the power just went
    const auto kept = [&store] {
        const Game g(StartMode::FreshHatch, "malbear", &store);
        const Settings& s = g.settingsRecord();
        return s.link == LinkMode::Responsive && s.uiMode == UiMode::IconsOnly &&
               !s.careAlerts && s.brightness == 1 && s.soundMode == SoundMode::AlertsOnly &&
               s.volume == 1 && s.audit == AuditMode::Scan && s.ap;
    };
    CHECK(kept());
    SaveData d;
    CHECK(deserializeSave(store.load(), d));
    d.firmwareCode = kFirmwareVersionCode - 1;       // as the build before this one left it
    CHECK(store.save(serializeSave(d)));
    CHECK(kept());

    d.settings.linkMode = 200;                       // a mode from some later build
    CHECK(Settings::loaded(d.settings).link == LinkMode::Off);
}

// FRESH PATCH (save v76): a boot that reads a save an older build wrote has just been
// updated, and the pet carries a timed power bonus; a save this build wrote grants
// nothing. The deadline survives a reboot inside the window, and lapses on awake time.
void test_fresh_patch_after_an_update() {
    MemSaveStore store;
    {
        Game g{StartMode::Hatched, "malbear", &store};
        CHECK(!g.patchBuffArmed());
        CHECK(g.saveNow());
    }
    {
        Game g(StartMode::FreshHatch, "malbear", &store);
        CHECK(!g.patchBuffArmed());                      // the same build: no update
        CHECK(!g.saveSchedule().dirty());                // and reading a save owes no write
    }
    // The same blob, as the build before this one wrote it.
    SaveData d;
    CHECK(deserializeSave(store.load(), d));
    CHECK(d.firmwareCode == kFirmwareVersionCode);
    d.firmwareCode = kFirmwareVersionCode - 1;
    CHECK(store.save(serializeSave(d)));
    uint32_t deadline = 0;
    {
        Game g(StartMode::FreshHatch, "malbear", &store);
        CHECK(g.patchBuffArmed());
        CHECK(std::strstr(g.log().at(0).text, "FRESH PATCH") != nullptr);
        CHECK(g.saveSchedule().dirty());                 // owed, or the next boot grants again
        deadline = g.petRecord().armed.patchBuff.saved();
        CHECK(deadline == g.lifetimeUptimeMs() + kPatchBuffMs);
        enterSimBattle(g);
        Game plain{StartMode::Hatched, "malbear"};
        enterSimBattle(plain);
        CHECK(g.combat().player().powerMultPct ==
              plain.combat().player().powerMultPct + kPatchBuffPowerPct);
        CHECK(g.saveNow());
    }
    d.active = {};                                       // stored, and the next egg not yet laid
    MemSaveStore vacated;
    CHECK(vacated.save(serializeSave(d)));
    Game between(StartMode::FreshHatch, "malbear", &vacated);
    CHECK(!between.patchBuffArmed());
    for (int i = 0; i < between.log().size(); ++i)
        CHECK(!std::strstr(between.log().at(i).text, "FRESH PATCH"));

    Game g(StartMode::FreshHatch, "malbear", &store);
    CHECK(g.petRecord().armed.patchBuff.saved() == deadline);   // kept, not granted again
    CHECK(g.patchBuffArmed());
    g.tick(kPatchBuffMs);                            // the window runs out
    CHECK(!g.patchBuffArmed());
}

// A new egg is a whole new Pet: nothing of the pet before it carries over, and it owns
// its own line's moves. The device's first egg keeps the sample mods; a later one has none.
void test_new_egg_is_a_fresh_pet_record() {
    {
        Game g{StartMode::FreshHatch};
        pickFirstEggLine(g);
        const Pet& p = g.petRecord();
        CHECK(g.petRecord().inEggPhase());
        CHECK(p.mods.equipped(0) && std::strcmp(p.mods.equipped(0), "firewall_patch") == 0);
        CHECK(p.mods.equipped(1) && std::strcmp(p.mods.equipped(1), "clock_speed_boost") == 0);
    }
    Game g{StartMode::Hatched, "paypup"};
    for (const char* id : {"restore_point", "yubi_cookie", "backup_drive", "ambig_usb",
                           "bad_usb", "tiramisudo", "deep_learning_module"}) {
        g.inventory().add(id, 1);
        useItem(g, id);
    }
    g.tasteFoods(3);
    g.livePet().upgrades.favouriteFood = g.content().item("spam");
    g.livePet().upgrades.favouriteCabinet = &arcadeGames()[1];
    g.livePet().bestDepth[kDarkWebZone] = 5;
    g.livePet().moves.grant("buffer_overflow");
    CHECK(g.petRecord().armed.gear[kDeepWebZone].next.depthMultiplier == 2);

    enterArchNewEgg(g);
    pickFirstEggLine(g);
    const Pet& p = g.petRecord();
    CHECK(g.petRecord().inEggPhase() && p.line);
    CHECK(p.generation == 2 && g.rackCount() == 1);
    CHECK(p.level == 0 && p.xp == 0);
    for (int i = 0; i < kLevelStatCount; ++i) CHECK(p.statPoints[i] == 0);
    CHECK(!p.moves.owns("buffer_overflow"));
    CHECK(p.moves.owned() == MoveLoadout::startingForLine(g.content(), p.line->id).owned());
    for (int i = 0; i < kModSlots; ++i) CHECK(p.mods.equipped(i) == nullptr);
    CHECK(p.upgrades.bandwidthRegenMin == 0 && p.upgrades.xpRatePct == 0);
    CHECK(!p.upgrades.favouriteFood && !p.upgrades.favouriteFound);
    CHECK(!p.upgrades.favouriteCabinet && !p.upgrades.cabinetFound);
    CHECK(p.foodsEaten.empty());
    CHECK(p.grants.restorePoint == RestorePoint::Unused && !p.grants.yubiSpent);
    CHECK(p.usb.empty() && p.usb.soakFactor == 1);
    CHECK(!p.armed.backupShield.isSet());
    CHECK(p.armed.gear[kDeepWebZone].next.depthMultiplier == 1 && !p.armed.lockoutActive);
    CHECK(p.bestDepth[kDeepWebZone] == 0 && p.bestDepth[kDarkWebZone] == 0);
    CHECK(p.defragCount == 0 && p.dying.elapsedMs == 0);
}

// A v75 blob with every Operator field set, written by the build before SaveData grouped
// them into SaveOperator. Kept as bytes so the gate below reads what that build wrote.
static const char* const kOperatorV75Blob =
    "4d414c314b007061797075700000000000000000000000000000000000000000"
    "000000000000000000000000000000000000000000000000000000697a00005a"
    "455230434f4f4c000000000006120f00e1100000060000000000010066697265"
    "77616c6c5f706174636800000000000000000000030000000000000000000000"
    "0000000000000000000000000000000000000000000000000000000000000000"
    "0000000000000000000000000000000000000000000000000000000000000000"
    "0000000004000000000000000000000000000000000000000000000000000000"
    "0000000000000000000000000000000000000000000000000000000000000000"
    "0000000000000000000000000000000000000000000000000000000000000000"
    "000000000000000000000000000000004d000000040000000000000000000000"
    "00000000000000000000ffffffff040000000000000000000000000000000000"
    "0000000000000300000000000000000000000100030000000700000000000000"
    "02030101040000000000020070686973686c6574000000000000000000000000"
    "000000006b616c69636f0000000000000000000000000000000000000f0f0101"
    "050000000000090000000b0000000d0000000000000000000001050100000b00"
    "0100000002000300000004000100010001000100010000000000000000007368"
    "656c6c5f736d61736865727300000000000000000000f6e5d4c3b2a10000484f"
    "4d45424153450000000000000000000000000000000000000000000000000000"
    "0000000300030010030001001015000000000000000000000000000800000002"
    "0042500200737461636b65720000000000000000000000000000000000667261"
    "6767657200000000000000000000000000000000000a00000004000000060000"
    "000100000003001b000300000000000005000501000080000000000000000200"
    "840300007800000002000000050000000c000000000000000000000000000000"
    "0000000000000000000003000000000000000000010000020000000000000000"
    "0000000000000000000000000000000000000000000000000100070400110100"
    "0000010202000008000100000000000000000000000000000000000000000000"
    "00000000000000000000000000000000000000";

static std::vector<uint8_t> blobFromHex(const char* hex) {
    std::vector<uint8_t> out;
    for (const char* p = hex; p[0] && p[1]; p += 2)
        out.push_back(static_cast<uint8_t>(std::stoi(std::string(p, 2), nullptr, 16)));
    return out;
}

static std::vector<uint8_t> operatorV75Blob() { return blobFromHex(kOperatorV75Blob); }

// The v75 blob reads into SaveData::op field by field, and writes back with the same bytes
// up to its end: the fields moved in SaveData, not on the wire.
void test_save_operator_reads_from_a_v75_blob() {
    const std::vector<uint8_t> blob = operatorV75Blob();
    CHECK(blob.size() > 6 && blob[4] == 75 && blob[5] == 0);
    SaveData d;
    CHECK(deserializeSave(blob, d));
    const SaveOperator& o = d.op;
    CHECK(o.petsRaised == 6 && o.lifetimeUptimeMs == 987654u && o.lifetimeSteps == 4321u);
    CHECK(o.bits == 31337 && std::strcmp(o.hackerTag, "ZER0COOL") == 0);
    CHECK(std::strcmp(o.crewId, "shell_smashers") == 0);
    CHECK(o.homeNetworkKey == 0xA1B2C3D4E5F6ull && std::strcmp(o.homeNetworkName, "HOMEBASE") == 0);
    CHECK(o.networksSeen == 77 && o.hackerRank == 4);
    CHECK(o.ownedMods.size() == 1 && std::strcmp(o.ownedMods[0].id, "firewall_patch") == 0);
    CHECK(o.ownedModReqLevels.size() == 1 && o.ownedModReqLevels[0] == 3);
    CHECK(saveModCount(o.ownedModCounts, 0) == 2 && saveModCount(o.ownedModCounts, 1) == 4);
    CHECK(saveModCount(o.ownedModCounts, 3) == 5);
    CHECK(o.bwUpgradeCount == 7 && o.fragAmountTier == 2 && o.fragTriggerTier == 3);
    CHECK(o.itemTabsUnlocked == 1 && o.bulkOpenUnlocked == 1);
    CHECK(o.rackSlotUpgradeCount == 9 && o.scrapingClusterLevel == 11 && o.dataMiningLevel == 13);
    CHECK(o.mergeHubUnlocked == 1 && o.recipesUnlocked == 0x105u);
    CHECK(o.recipeOwned.size() == 5 && o.recipeOwned[0] == 0x05 && o.recipeOwned[4] == 0x80);
    CHECK(o.rigLevelsExt.size() == 11 && o.rigLevelsExt[2] == 2 && o.rigLevelsExt[5] == 4);
    CHECK(o.rigServicesOff == (1u << 9) && o.rigServicesAsk == (1u << 19));
    CHECK(o.seenCreatures.size() == 2 && std::strcmp(o.seenCreatures[1].id, "kalico") == 0);
    CHECK(o.malbeastSeen == (std::vector<uint8_t>{0x0F, 0x0F}));
    CHECK(o.malbeastDefeated == (std::vector<uint8_t>{0x01, 0x01}));
    CHECK(o.achievementsMask == 0x5u);
    CHECK(o.achievementEarned.size() == 3 && o.achievementEarned[2] == 0x10);
    CHECK(o.achievementNotified.size() == 3 && o.achievementNotified[0] == 0x01);
    CHECK(o.storyRead.size() == 1 && o.storyRead[0] == 0x07);
    CHECK(o.tipsSeen.size() == 4 && o.tipsSeen[0] == 0x11 && o.tipsSeen[1] == 0x01);
    CHECK(o.bossWins == 21 && o.stackerWins == 8 && o.tourneyWins == 2);
    CHECK(o.pvpWins == 5 && o.mergesCooked == 12);
    CHECK(o.arcadeIds.size() == 2 && std::strcmp(o.arcadeIds[1].id, "fragger") == 0);
    CHECK(o.arcadePlays[0] == 10 && o.arcadeWins[0] == 6 && o.arcadeBest[0] == 900);
    CHECK(o.arcadePlays[1] == 4 && o.arcadeWins[1] == 1 && o.arcadeBest[1] == 120);
    CHECK(o.quoteStates.size() == 3 && o.quoteStates[0] == 0x1B);
    CHECK(o.backgroundPick == 3);

    // Past the version word, a newer writer only ever appends.
    const std::vector<uint8_t> again = serializeSave(d);
    CHECK(again.size() >= blob.size());
    CHECK(std::equal(blob.begin() + 6, blob.end(), again.begin() + 6));
}

// ...and boots into the Operator record through Operator::loaded.
void test_save_operator_loads_from_a_v75_blob() {
    MemSaveStore store;
    store.save(operatorV75Blob());
    Game g(StartMode::FreshHatch, "malbear", &store);
    const Operator& o = g.operatorRecord();
    const ContentRegistry& reg = g.content();
    CHECK(std::strcmp(o.hackerTag, "ZER0COOL") == 0 && o.bits == 31337);
    CHECK(o.petsRaised == 6 && o.uptimeBase == 987654u && o.lifetimeSteps == 4321u);
    CHECK(o.networksSeen == 77 && o.hackerRank == 4);
    CHECK(o.crewIndex == crewIndexById("shell_smashers") && o.crewIndex >= 0);
    CHECK(o.homeNetworkKey == 0xA1B2C3D4E5F6ull && std::strcmp(o.homeNetworkName, "HOMEBASE") == 0);
    // Wire 0 names no mod in this build, so its copies have nowhere to land.
    CHECK(reg.modByWire(0) == nullptr && o.modPool.owned().size() == 2);
    CHECK(o.modPool.countOf(reg.modByWire(1)->id) == 4);
    CHECK(o.modPool.countOf(reg.modByWire(3)->id) == 5);
    CHECK(o.rig.level[kRigRowBandwidth] == 7 && o.rig.level[kRigRowFragReduce] == 2);
    CHECK(o.rig.level[kRigRowFragTrigger] == 3 && o.rig.owned(kRigRowItemTabs));
    CHECK(o.rig.owned(kRigRowBulkOpen) && o.rig.level[kRigRowRackSlot] == 9);
    CHECK(o.rig.level[kRigRowScraping] == 11 && o.rig.level[kRigRowDataMining] == 13);
    CHECK(o.rig.owned(kRigRowMergeHub) && o.rig.level[kRigRowDiskMaintenance] == 2);
    CHECK(o.rig.level[kRigRowAutoDiveGear] == 1);
    CHECK(o.rig.serviceOwned(kRigRowAutoBackup) && !o.rig.featureActive(kRigRowAutoBackup));
    CHECK(o.rig.serviceMode(kRigRowAutoDiveGear) == ServiceMode::Ask);
    CHECK(o.rig.recipesOwned.saved()[0] == 0x05 && o.rig.recipesOwned.saved()[4] == 0x80);
    CHECK(o.reveals.seenCreatures.size() == 2);
    CHECK(o.reveals.malbeastsSeen.size() == 8 && o.reveals.malbeastsSeen.has(11));
    CHECK(o.reveals.malbeastsDefeated.size() == 2 && o.reveals.malbeastsDefeated.has(8));
    CHECK(o.reveals.achEarned.saved()[0] == 0x03 && o.reveals.achEarned.saved()[2] == 0x10);
    CHECK(o.reveals.achNotified.saved()[0] == 0x01 && o.reveals.storyRead.saved()[0] == 0x07);
    CHECK(o.reveals.tipsSeen.saved()[0] == 0x11 && o.reveals.tipsSeen.saved()[1] == 0x01);
    CHECK(o.tallies.bossWins == 21 && o.tallies.stackerWins == 8);
    CHECK(o.tallies.tourneyWins == 2 && o.tallies.pvpWins == 5 && o.tallies.mergesCooked == 12);
    const int stacker = arcadeGameIndexById("stacker");
    const int fragger = arcadeGameIndexById("fragger");
    CHECK(o.tallies.arcade[stacker].plays == 10 && o.tallies.arcade[stacker].best == 900);
    CHECK(o.tallies.arcade[fragger].wins == 1 && o.tallies.arcade[fragger].best == 120);
    CHECK(o.tallies.quoteStates[0] == 0x1B && o.tallies.quoteStates[2] == 0x03);
}

// A v75 blob from the same build with the rest of the player-level fields set: the ARCH
// rack and records, the SHAKES count, world progress, the shelves and the Cant. Its
// bossWins is 0, so loading seeds it from the clears.
static const char* const kOperatorWorldV75Blob =
    "4d414c314b007061797075700000000000000000000000000000000000003200"
    "0000000000003200000000000000000000000000000000030000000000000000"
    "0000000000000000000000000000000000000000000000000000000003000000"
    "0000000000000000000000000000000000000000000000000000000000000000"
    "0000000000000000000000000000000000000000000000000000000000000000"
    "0000000000000000020070686973686c65740000000000000000000000000000"
    "00003c0000000a00000046000000010000000000000000010000006b616c6963"
    "6f00000000000000000000000000000000000028000000000000000000000000"
    "0000000000000000020000000000040000000000000000000000000000000000"
    "0000000000000000000000000000000000000000000000000000000000000000"
    "0000000000000000000000000000000000000000000000000000000000000000"
    "00000000000000000000000000000000000000000000000002006d616c626561"
    "7200000000000000000000000000000000000101000000627275696e666f7263"
    "6500000000000000000000000000000002000000000000000000000000000900"
    "0000000004000100010000000000050000000200000004000000000000000000"
    "000000000000000004000101000004001f051f0004001f0a1f00030000000000"
    "0000000002000000000000000000000000000000000000000000000004000000"
    "0000000000000000000000000200040000000000000004000000000000000000"
    "0000000000000000000002000000000000000000000002000000000000000000"
    "0000000000000000000000000000000000000002000000000000000000000000"
    "0000000000000000000000000000000000000000000000000000000000000000"
    "0000000000000000000000000000000000000000000000000000000000000000"
    "0000000000000000000000000000000000000000000000000000000000000000"
    "0000000000000000000000000000000000000000000000000000000000000000"
    "0000000000000000000000000000000000000000000000000000000000000000"
    "0000000000000000000000000000000000000000000000000000000000000000"
    "0000000000000000000000000000000000000000000000000000000000000000"
    "0000000000000000000000000000000000000000000000000000000000000000"
    "0000000000000000000000000000000000000000000000000000000000000000"
    "0000000000000000000000000000000000000000000000000000000000000000"
    "0000000000000000000000000000000000000000020000000000000000000000"
    "0000020006000000000000000000000000000000000000000000000000000000"
    "0000000000000000000000000000000000000000000000000000000000000000"
    "0000000000000000000000000000000100636f6e6b697474656e617465000000"
    "0000000000000000000000000000000000020064796e6f5f6e75676765747300"
    "0000000000000000000000726f6c6c6261636b00000000000000000000000000"
    "000000020070686973686c657400000000000000000000000000000000636f6e"
    "6b697474656e6174650000000000000000000000000c00000005000000000000"
    "0002000000000000000000000000000000000000000000000002000000000000"
    "0000000000000000000000000000000000000000000000000000000000000000"
    "0000000000000000000000000000020000000000000000000000000000000000"
    "0000000000000000000000000000000000000000000000000015000000040000"
    "0000010000000000000000000000000000000000000000000000000000000000"
    "0000000000000000000000010202000000000100000000000000000000000000"
    "0000000000000000000000000200000000000000000000000000000000000000"
    "0000000000000000000000000000000000000000000000000000000000000000"
    "0000020000000000000000000000020000000000000000000000000002000000"
    "0000000000000100000000000000000000000000010000000000";

// It reads into SaveData::op field by field, and writes back with the same bytes up to
// its end.
void test_save_operator_world_reads_from_a_v75_blob() {
    const std::vector<uint8_t> blob = blobFromHex(kOperatorWorldV75Blob);
    CHECK(blob.size() > 6 && blob[4] == 75 && blob[5] == 0);
    SaveData d;
    CHECK(deserializeSave(blob, d));
    const SaveOperator& o = d.op;
    CHECK(o.rack.size() == 2 && std::strcmp(o.rack[0].id, "phishlet") == 0);
    CHECK(o.rack[0].combatLevel == 4 && o.rack[0].bestDeepWebDepth == 6);
    CHECK(std::strcmp(o.rack[1].id, "kalico") == 0 && o.rack[1].statPoints[1] == 2);
    CHECK(o.records.size() == 2 && std::strcmp(o.records[0].id, "malbear") == 0);
    CHECK(o.records[0].status == 1 && o.records[1].generation == 2);
    CHECK(o.handshakesSeen == 9);
    CHECK(o.sectorCleared.size() == 4 && o.sectorCleared[0] == 1 && o.sectorCleared[2] == 1);
    CHECK(o.titlesUnlocked == 0x5u && o.equippedTitle == 2);
    CHECK(o.bossUnlocked.size() == 4 && o.bossUnlocked[1] == 1);
    CHECK(o.subCleared.size() == 4 && o.subCleared[1] == 0x05);
    CHECK(o.subBossUnlocked.size() == 4 && o.subBossUnlocked[1] == 0x0A);
    CHECK(o.raisedCreatures.size() == 1 &&
          std::strcmp(o.raisedCreatures[0].id, "conkittenate") == 0);
    CHECK(o.collectedItems.size() == 2 && std::strcmp(o.collectedItems[1].id, "rollback") == 0);
    CHECK(o.speciesDiveIds.size() == 2 && std::strcmp(o.speciesDiveIds[0].id, "phishlet") == 0);
    CHECK(o.speciesDiveDepths.size() == 2 && o.speciesDiveDepths[0] == 12);
    CHECK(o.cantSigils == 0x15u && o.shakesSpent == 4);

    const std::vector<uint8_t> again = serializeSave(d);
    CHECK(again.size() >= blob.size());
    CHECK(std::equal(blob.begin() + 6, blob.end(), again.begin() + 6));
}

// ...and boots into the record's parts, with the steps that read outside the record
// (the rack and records folded into the raised species, the active pet tallied) applied.
void test_save_operator_world_loads_from_a_v75_blob() {
    MemSaveStore store;
    store.save(blobFromHex(kOperatorWorldV75Blob));
    Game g(StartMode::FreshHatch, "malbear", &store);
    const Operator& o = g.operatorRecord();
    const ContentRegistry& reg = g.content();
    CHECK(o.world.sectorCleared[0] && !o.world.sectorCleared[1] && o.world.sectorCleared[2]);
    CHECK(o.world.subCleared[1][0] && !o.world.subCleared[1][1] && o.world.subCleared[1][2]);
    CHECK(o.world.subBossUnlocked[1][1] && o.world.subBossUnlocked[1][3]);
    CHECK(!o.world.subBossUnlocked[1][0]);
    CHECK(o.world.titlesUnlocked == 0x5u && o.world.equippedTitle == 2);
    CHECK(o.shelves.collectedItems.size() == 2 && o.shelves.itemCollected("rollback"));
    CHECK(o.shelves.deepestDive("phishlet") == 12 && o.shelves.deepestDive("conkittenate") == 5);
    const char* raised[] = {"conkittenate", "phishlet", "kalico", "malbear", "bruinforce",
                            "paypup"};
    CHECK(o.shelves.raisedCreatures.size() == 6);
    for (size_t i = 0; i < 6 && i < o.shelves.raisedCreatures.size(); ++i)
        CHECK(o.shelves.raisedCreatures[i] == reg.creature(raised[i]));
    CHECK(o.cant.sigils == 0x15u && o.cant.handshakesSeen == 9 && o.cant.shakesSpent == 4);
    CHECK(g.operatorRecord().cant.shakesUnspent() == 5);
    CHECK(o.arch.rack.size() == 2 && std::strcmp(o.arch.rack[1].id, "kalico") == 0);
    CHECK(o.arch.records.size() == 2 && std::strcmp(o.arch.records[1].id, "bruinforce") == 0);
}

void test_every_operator_field_is_saved() {
    using R = const ContentRegistry&;
    static const SavedField<Operator> fields[] = {
        {"hacker tag", [](Operator& o, R) { std::strcpy(o.hackerTag, "R00TKIT"); }},
        {"networks", [](Operator& o, R) { o.networksSeen = 12; }},
        {"rank", [](Operator& o, R) { o.hackerRank = 2; }},
        {"home network", [](Operator& o, R) { o.homeNetworkKey = 0x0102030405ull; }},
        {"pets raised", [](Operator& o, R) { o.petsRaised = 3; }},
        {"uptime", [](Operator& o, R) { o.uptimeBase = 5000; }},
        {"steps", [](Operator& o, R) { o.lifetimeSteps = 77; }},
        {"bits", [](Operator& o, R) { o.bits = 4242; }},
        {"home network name", [](Operator& o, R) { std::strcpy(o.homeNetworkName, "LAN"); }},
        {"crew", [](Operator& o, R) { o.crewIndex = crewIndexById("shell_smashers"); },
         [](Operator& o, R) { o.homeNetworkKey = 5; }},
        {"spare mods", [](Operator& o, R r) { o.modPool.grant(r.modByWire(1)->id, 1); }},
        {"services off", [](Operator& o, R) { o.rig.servicesOff = 1u << kRigRowContinuousBackup; }},
        {"services asking", [](Operator& o, R) { o.rig.servicesAsk = 1u << kRigRowAutoDiveGear; }},
        {"recipes", [](Operator& o, R) { o.rig.recipesOwned.load({0, 0x42}); }},
        {"creatures seen",
         [](Operator& o, R r) { o.reveals.seenCreatures.push_back(r.creature("kalico")); }},
        {"malbeasts seen", [](Operator& o, R) { o.reveals.malbeastsSeen.add(kWildMalbeastCount - 1); }},
        {"malbeasts beaten", [](Operator& o, R) { o.reveals.malbeastsDefeated.add(kWildMalbeastCount - 2); }},
        {"achievements", [](Operator& o, R) { o.reveals.achEarned.load({0, 0x81}); }},
        {"achievements told", [](Operator& o, R) { o.reveals.achNotified.load({0, 0x01}); }},
        {"story", [](Operator& o, R) { o.reveals.storyRead.load({0x03}); }},
        {"tips", [](Operator& o, R) { o.reveals.tipsSeen.load({0, 0x02}); }},
        {"boss wins", [](Operator& o, R) { o.tallies.bossWins = 6; }},
        {"Stacker wins", [](Operator& o, R) { o.tallies.stackerWins = 6; }},
        {"bracket wins", [](Operator& o, R) { o.tallies.tourneyWins = 6; }},
        {"duel wins", [](Operator& o, R) { o.tallies.pvpWins = 6; }},
        {"dishes cooked", [](Operator& o, R) { o.tallies.mergesCooked = 6; }},
        {"flags taken", [](Operator& o, R) { o.tallies.flagsTaken = 6; }},
        {"flags defended", [](Operator& o, R) { o.tallies.flagsDefended = 6; }},
        {"flags held", [](Operator& o, R) { o.tallies.flagsHeld = 6; }},
        {"arcade plays", [](Operator& o, R) { o.tallies.arcade[1].plays = 3; }},
        {"arcade wins", [](Operator& o, R) { o.tallies.arcade[1].wins = 2; },
         [](Operator& o, R) { o.tallies.arcade[1].plays = 3; }},
        {"arcade best", [](Operator& o, R) { o.tallies.arcade[1].best = 55; },
         [](Operator& o, R) { o.tallies.arcade[1].plays = 3; }},
        {"hot cabinet", [](Operator& o, R) { o.tallies.hotCabinet = 2; }},
        {"quotes", [](Operator& o, R) { o.tallies.quoteStates[0] = 0x0C; }},
        {"background", [](Operator& o, R) { o.backgroundPick = kBackgrounds[1].scene; }},
        {"auto-progress", [](Operator& o, R) { o.autoProgress = false; }},
        {"encounter bypass", [](Operator& o, R) { o.useEncounterBypass = false; }},
        {"auto-redive", [](Operator& o, R) { o.gear[kDeepWebZone].autoRestart = true; }},
        {"dive bell", [](Operator& o, R r) { o.gear[kDeepWebZone].start = {GearPickKind::Item, r.item("spam")}; }},
        {"dive device", [](Operator& o, R) { o.gear[kDeepWebZone].device = {GearPickKind::Best, nullptr}; }},
        {"auto-recrawl", [](Operator& o, R) { o.gear[kDarkWebZone].autoRestart = true; }},
        {"crawl spool", [](Operator& o, R r) { o.gear[kDarkWebZone].start = {GearPickKind::Item, r.item("spam")}; }},
        {"crawl harness", [](Operator& o, R) { o.gear[kDarkWebZone].device = {GearPickKind::Best, nullptr}; }},
        {"areas cleared", [](Operator& o, R) { o.world.sectorCleared[1] = true; },
         [](Operator& o, R) { o.tallies.bossWins = 40; }},   // a clear implies one
        {"sub-areas cleared", [](Operator& o, R) { o.world.subCleared[2][3] = true; },
         [](Operator& o, R) { o.tallies.bossWins = 40; }},   // a clear implies one
        {"bosses open", [](Operator& o, R) { o.world.subBossUnlocked[2][4] = true; }},
        {"titles", [](Operator& o, R) { o.world.titlesUnlocked = 0x2; }},
        {"title worn", [](Operator& o, R) { o.world.equippedTitle = 1; },
         [](Operator& o, R) { o.world.titlesUnlocked = 0x2; }},
        {"items collected",
         [](Operator& o, R r) { o.shelves.collectedItems.push_back(r.item("rollback")); }},
        {"species depths",
         [](Operator& o, R r) { o.shelves.speciesDives.push_back({r.creature("phishlet"), 8}); }},
        {"species raised",
         [](Operator& o, R r) { o.shelves.raisedCreatures.push_back(r.creature("malbear")); }},
        {"sigils", [](Operator& o, R) { o.cant.sigils = 0x3; }},
        {"handshakes", [](Operator& o, R) { o.cant.handshakesSeen = 7; }},
        {"handshakes spent", [](Operator& o, R) { o.cant.shakesSpent = 2; },
         [](Operator& o, R) { o.cant.handshakesSeen = 7; }},
        {"flag locks",
         [](Operator& o, R) { o.cant.flagLocks.push_back({9, Deadline::loaded(60000)}); }},
        {"rack",
         [](Operator& o,
            R) { SaveStoredPet p; std::strcpy(p.id, "kalico"); o.arch.rack.push_back(p); }},
        {"records",
         [](Operator& o,
            R) { SaveRecord c; std::strcpy(c.id, "paypup"); o.arch.records.push_back(c); }},
    };
    const auto write = [](const Operator& o, R r) {
        SaveData d;
        d.op = o.saved(r, 0);
        return d;
    };
    const auto read = [](const SaveData& d, R r) {
        return Operator::loaded(d.op, r);
    };
    checkEveryFieldIsSaved(Operator{}, fields, write, read);

    const ContentRegistry reg = ContentRegistry::embedded();
    for (int row = 0; row < kRigUpgradeCount; ++row) {
        Operator o;
        o.rig.level[row] = 1;
        SaveData d;
        CHECK(deserializeSave(serializeSave(write(o, reg)), d));
        CHECK(read(d, reg).rig.level[row] == 1);
    }
}

// A v75 blob with every device setting set, written by the build before SaveData grouped
// them into SaveSettings. Its theme is a chip set, and the blob's collected shelf holds
// that chip, so the theme is unlocked when it loads.
static const char* const kSettingsV75Blob =
    "4d414c314b007061797075700000000000000000000000000000000000003200"
    "0000000000000000000000000000000000000000000000010000000000000000"
    "0000000000000000000000000000000000000000000000000000000003000000"
    "0000000000000000000000000000000000000000000000000000000000000000"
    "0000000000000000000000000000000000000000000000000000000000000000"
    "0000000000000000000000000400000000000000000000000000000000000000"
    "0000000000000000000000000000000000000000000000000000000000000000"
    "0000000000000000000000000000000000000000000000000000000000000000"
    "0000000000000000000000000000000000000000000000000000000000000000"
    "000000000000000000000000000000000000ffffffff04000000000000000000"
    "0000000000000000000000000000010000000000000000000000000000000000"
    "0000000000000000040000000000000000000000000000000000000000000000"
    "0000000000000000000000000000000000000000000000000000000000000000"
    "0000000000000000000000000000000000000000000000000000000000000000"
    "0000000000000000000000000000000000000000000000000000000000000000"
    "0000000000000000000100616d6265725f747562650000000000000000000000"
    "0000000000000000000000000000000000000000000000000000000000000000"
    "0000000000000000000000000000000000000000000000000000000000000000"
    "000000000000000000000000000000000000010000000000000000000000616d"
    "6265720000000000000000000000000000000000000000000000020001040000"
    "0000000000000000000000000000000000000000000000000000000000000000"
    "000000000000000000000000";

// It reads into SaveData::settings field by field, and writes back with the same bytes
// up to its end.
void test_save_settings_reads_from_a_v75_blob() {
    const std::vector<uint8_t> blob = blobFromHex(kSettingsV75Blob);
    CHECK(blob.size() > 6 && blob[4] == 75 && blob[5] == 0);
    SaveData d;
    CHECK(deserializeSave(blob, d));
    const SaveSettings& s = d.settings;
    CHECK(s.brightness == 1 && std::strcmp(s.theme, "amber") == 0);
    CHECK(s.uiMode == 2 && s.careAlerts == 0);
    CHECK(s.soundMode == 1 && s.volume == 4 && s.exploreSound == 0);
    const std::vector<uint8_t> again = serializeSave(d);
    CHECK(again.size() >= blob.size());
    CHECK(std::equal(blob.begin() + 6, blob.end(), again.begin() + 6));
}

// ...and boots into the Settings record, with the theme applied.
void test_save_settings_loads_from_a_v75_blob() {
    MemSaveStore store;
    store.save(blobFromHex(kSettingsV75Blob));
    Game g(StartMode::FreshHatch, "malbear", &store);
    const Settings& s = g.settingsRecord();
    CHECK(s.brightness == 1 && s.uiMode == UiMode::TextOnly && !s.careAlerts);
    CHECK(s.soundMode == SoundMode::AlertsOnly && s.volume == 4 && !s.exploreSound);
    CHECK(s.theme == palThemeByName("amber") && palThemeIndex() == s.theme);
    setPalTheme(0);
}

void test_every_setting_is_saved() {
    using R = const ContentRegistry&;
    static const SavedField<Settings> fields[] = {
        {"brightness", [](Settings& s, R) { s.brightness = 0; }},
        {"UI mode", [](Settings& s, R) { s.uiMode = UiMode::IconsOnly; }},
        {"care alerts", [](Settings& s, R) { s.careAlerts = false; }},
        {"sound mode", [](Settings& s, R) { s.soundMode = SoundMode::All; }},
        {"volume", [](Settings& s, R) { s.volume = 1; }},
        {"walk sound", [](Settings& s, R) { s.exploreSound = false; }},
        {"theme", [](Settings& s, R) { s.theme = palThemeByName("high-contrast"); }},
        {"scan", [](Settings& s, R) { s.audit = AuditMode::Scan; }},
        {"capture", [](Settings& s, R) { s.audit = AuditMode::ScanCapture; }},
        {"access point", [](Settings& s, R) { s.ap = true; }},
        {"link", [](Settings& s, R) { s.link = LinkMode::Responsive; }},
    };
    checkEveryFieldIsSaved(
        Settings{}, fields,
        [](const Settings& s, R) {
            SaveData d;
            d.settings = s.saved();
            return d;
        },
        [](const SaveData& d, R) { return Settings::loaded(d.settings); });
}

// A value from a corrupt or newer blob reads as one this build has.
void test_settings_clamp_what_they_load() {
    SaveSettings bad;
    bad.brightness = 99;
    bad.uiMode = 7;
    bad.soundMode = 9;
    bad.volume = 200;
    std::strcpy(bad.theme, "no-such-set");
    const Settings r = Settings::loaded(bad);
    CHECK(r.brightness == kBrightnessLevels - 1 && r.uiMode == UiMode::IconsLabel);
    CHECK(r.soundMode == SoundMode::Off && r.volume == kVolumeLevels - 1 && r.theme == 0);
    Settings c;
    CHECK(!c.setVolume(kVolumeDefault) && c.setVolume(-3) && c.volume == 0);
}

// A walk is the pet's that set out on it, so a swap in ARCH ends it: an egg swapped in does
// not walk, and a pet is not credited with a depth another one reached.
void test_a_swap_ends_the_walk() {
    for (const char* incoming : {"cryptoshell", "malbear"}) {
        Game g{StartMode::Hatched, "paypup"};
        g.stockRack(incoming);
        g.startExplore(0, 0);
        CHECK(g.exploreWalk().active);
        enterArchStoredPet(g, incoming);
        archConfirmAction(g);
        CHECK(g.pet() && std::strcmp(g.pet()->id, incoming) == 0);
        CHECK(!g.exploreWalk().active);
    }
}

// Boot-from-save vs Hatch: an empty store hatches; once a pet is raised + saved,
// a fresh Game over the same store boots straight onto the raised pet, restored.
void test_boot_from_save_vs_hatch() {
    MemSaveStore store;
    CHECK(store.bytes().empty());
    {
        Game g(StartMode::FreshHatch, "paypup", &store);   // empty save -> line-select
        pickFirstEggLine(g);                               // pick Ransomware -> egg at idle
        CHECK(g.nav() == Game::Nav::Idle);
        CHECK(g.pet() && std::strcmp(g.pet()->id,
                                     "cryptoshell") == 0 && g.petRecord().inEggPhase());
        CHECK(!store.bytes().empty());                     // the laid egg persisted
        uint32_t t = 1000; g.tick(t);
        g.tick(t += kBootHatchMs + kHeartbeatMs);          // wait out incubation -> Process
        // Random hatch: the CryptoShell egg -> a random ransomware Process
        // (Paypup or Conkittenate), so assert the STAGE, not a specific species.
        CHECK(g.pet() && g.pet()->stage == Stage::Process);
        CHECK(g.petRecord().generation == 1);
        g.model().setHunger(33);
        g.inventory().remove("dyno_nuggets", 1);           // 3 -> 2
        g.tick(t += kSaveAutosaveMs + kHeartbeatMs);        // periodic autosave
    }
    {
        Game g(StartMode::FreshHatch, "paypup", &store);   // would lay an egg if empty
        pickFirstEggLine(g);                               // no-op: booted from the save
        CHECK(g.nav() == Game::Nav::Idle);                 // booted from save instead
        CHECK(g.pet() && g.pet()->stage == Stage::Process);  // the hatched pet round-tripped
        CHECK(!g.petRecord().inEggPhase());  // restored as a hatched Process pet
        CHECK(g.petRecord().generation == 1);
        CHECK(g.model().hunger() == 33);                   // vitals restored
        CHECK(g.inventory().count("dyno_nuggets") == 2);   // inventory restored
    }
}

// A reboot brings back the ACTIVE pet's level, and not only its care stats.
void test_reboot_preserves_active_creature_level() {
    MemSaveStore store;
    int lvl = 0, xp = 0;
    {
        Game g{StartMode::Hatched, "paypup", &store};
        g.addCombatXp(1200);
        lvl = g.petRecord().level;
        xp = g.petRecord().xp;
        CHECK(lvl >= 1);
        g.tick(kSaveAutosaveMs + kHeartbeatMs);   // force the periodic autosave to fire
    }
    {
        Game g{StartMode::Hatched, "paypup", &store};
        CHECK(g.petRecord().level == lvl);
        CHECK(g.petRecord().xp == xp);
    }
}

// The dev / Factory reset wipes the raised pet and lays a fresh egg in its place:
// the store holds no raised pet, and the next boot resumes the fresh egg.
void test_persistence_reset_clears_store() {
    MemSaveStore store;
    { Game g(StartMode::Hatched, "paypup", &store);
      g.tick(kSaveAutosaveMs + kHeartbeatMs); }            // autosave a raised pet
    CHECK(!store.bytes().empty());
    { Game g(StartMode::Hatched, "paypup", &store);
      CHECK(g.nav() == Game::Nav::Idle);                   // loaded from save
      g.resetToHatch();
      pickFirstEggLine(g);                       // reset re-enters line-select; pick Ransomware
      // The wipe replaced the raised pet with a freshly-laid egg (persisted, v9):
      // the store is rewritten, not emptied (a laid egg is durable).
      CHECK(g.pet() && std::strcmp(g.pet()->id,
                                   "cryptoshell") == 0 && g.petRecord().inEggPhase()); }
    { Game g(StartMode::FreshHatch, "paypup", &store);
      CHECK(g.nav() == Game::Nav::Idle);                   // boots the persisted egg
      CHECK(g.pet() && std::strcmp(g.pet()->id, "cryptoshell") == 0 && g.petRecord().inEggPhase());
      // the same player's second pet (RESET PET keeps them)
      CHECK(g.petRecord().generation == 2); }
}

// HackerTag on-device editor: A cycles a cell, B advances, the OK cell
// saves; the edited tag persists.
void test_hackertag_editor() {
    MemSaveStore store;
    Game g(StartMode::Hatched, "paypup", &store);
    enterCfgTarget(g, CfgScreen::HackerTag);               // open the editor
    CHECK(g.nav() == Game::Nav::Detail);
    g.onButton(press(Button::A));                          // cell 0: 'N' -> 'O'
    for (int i = 0; i < kHackerTagMax; ++i) g.onButton(press(Button::B));  // caret -> OK
    g.onButton(press(Button::B));                          // OK -> save
    CHECK(g.nav() == Game::Nav::Submenu);
    CHECK(std::strcmp(g.operatorRecord().hackerTag, "OETRUNNER_99") == 0);
    // Persists across a reboot.
    g.tick(kSaveAutosaveMs + kHeartbeatMs);
    Game g2(StartMode::Hatched, "paypup", &store);
    CHECK(std::strcmp(g2.operatorRecord().hackerTag, "OETRUNNER_99") == 0);
}

// ARCH Store + Deploy: Store sets the active pet aside into the rack and
// fires the new-egg Hatch; Deploy swaps a stored pet back in (slot-neutral).
void test_arch_store_and_deploy() {
    Game g{StartMode::Hatched, "paypup"};                  // active = Paypup, gen 1
    CHECK(g.rackCount() == 0 && g.petRecord().generation == 1);

    enterArchNewEgg(g);                                    // ARCH's NEW EGG row
    pickFirstEggLine(g);                                   // vacated -> line-select; pick Ransomware
    CHECK(g.nav() == Game::Nav::Idle);                     // active vacated -> new egg at idle
    CHECK(g.rackCount() == 1 && g.pet() && g.petRecord().inEggPhase());
    CHECK(std::strcmp(g.pet()->id, "cryptoshell") == 0);
    CHECK(g.petRecord().generation == 2);                            // lifetime ordinal advanced

    enterArchStoredPet(g, "paypup");
    archConfirmAction(g);                                  // Deploy -> confirm -> commit
    CHECK(g.nav() == Game::Nav::Idle);
    CHECK(g.pet() && std::strcmp(g.pet()->id, "paypup") == 0);   // Paypup is active again
    CHECK(g.petRecord().generation == 1);  // its own generation rode along
    CHECK(g.rackCount() == 1);                             // slot-neutral: CryptoShell stored
}

// ARCH is a PICKER over groups: NEW EGG, ACTIVE, one row per creature family, then RECORDS. The
// rack is too deep for one flat list.
void test_arch_picker_groups_the_rack_by_line() {
    Game g{StartMode::Hatched, "paypup"};        // ransomware
    g.stockRack("tadpoll");                  // phishing
    g.stockRack("cryptoshell");              // ransomware

    enterSubmenuId(g, SubmenuId::Arch);
    CHECK(g.archScreen().view() == ArchView::Picker);
    const auto tiles = buildArchPickerRows(ContentRegistry::embedded(), g.pet(),
                                           g.operatorRecord().arch.rack,
                                           g.operatorRecord().arch.records);
    // NEW EGG leads, ACTIVE follows, SELL and RECORDS trail: the families sit between.
    CHECK(tiles.size() == static_cast<size_t>(4 + kCreatureLineCount));
    CHECK(tiles.front().group.kind == ArchGroup::Kind::NewEgg);
    CHECK(tiles[1].group.kind == ArchGroup::Kind::Active && tiles[1].count == 1);
    CHECK(tiles.back().group.kind == ArchGroup::Kind::Records);
    // Two ransomware pets are on the shelf but only ONE of them is stored: the active
    // one belongs to ACTIVE, which is the split the whole picker is for.
    int ransom = 0, phish = 0;
    for (const ArchPickRow& t : tiles) {
        if (t.group.kind != ArchGroup::Kind::Line) continue;
        if (std::strcmp(t.label, "RANSOMWARE") == 0) ransom = t.count;
        if (std::strcmp(t.label, "PHISHING") == 0) phish = t.count;
    }
    CHECK(ransom == 1 && phish == 1);

    // And the rows behind a family are that family's, resolved to real creatures.
    enterArchStoredPet(g, "tadpoll");
    CHECK(g.nav() == Game::Nav::Detail);
    CHECK(g.archFocusedPetId() && std::strcmp(g.archFocusedPetId(), "tadpoll") == 0);
    CHECK(g.archScreen().group().kind == ArchGroup::Kind::Line);
}

// NEW EGG is a ROW on the picker, not an action buried in the active pet's record. It
// still costs the same thing it always did (the pet you are raising goes to the rack),
// which is what its own L3 says before anything is committed.
void test_arch_new_egg_row_stores_then_hatches() {
    Game g{StartMode::Hatched, "paypup"};
    CHECK(g.rackCount() == 0);
    enterSubmenuId(g, SubmenuId::Arch);
    CHECK(g.archScreen().pickRow() == 0);                  // it opens ON the row
    g.onButton(press(Button::B));                 // -> the NEW EGG confirm screen
    CHECK(g.nav() == Game::Nav::Detail);
    CHECK(g.archScreen().group().kind == ArchGroup::Kind::NewEgg);
    Framebuffer fb(kActiveW, kActiveH);
    g.render(fb);
    CHECK(hasDarkInk(fb, 0, 0, kActiveW, kActiveH));   // it reads in grayscale

    // Cancel keeps the pet exactly where it was: a confirm that defaults to Cancel is
    // the whole reason this is a screen and not a button.
    g.onButton(press(Button::B));                 // -> confirm prompt (default Cancel)
    g.onButton(press(Button::B));                 // commit Cancel
    CHECK(g.rackCount() == 0 && g.pet() && !g.petRecord().inEggPhase());

    g.onButton(press(Button::B));                 // -> confirm again
    g.onButton(press(Button::A));                 // Cancel -> Confirm
    g.onButton(press(Button::B));                 // commit
    pickFirstEggLine(g);
    CHECK(g.rackCount() == 1 && g.petRecord().inEggPhase());
    CHECK(std::strcmp(g.operatorRecord().arch.rack[0].id, "paypup") == 0);   // set aside, not lost
}

// A full rack has nowhere to set the active pet aside, so both ways of doing it say so and ask
// nothing. With a slot free, both ask.
void test_arch_a_full_rack_sets_nobody_aside() {
    Game g{StartMode::Hatched, "paypup"};
    const auto opensAPrompt = [&g] {
        g.onButton(press(Button::B));
        return says(g, "CONFIRM", Pal::INK);
    };
    for (int i = 0; i < kRackSlots - 1; ++i) g.stockRack("goliauth");
    enterArchActivePet(g);
    CHECK(!says(g, "- NO FREE RACK SLOT -", Pal::INK_DIM));
    CHECK(opensAPrompt());

    g.stockRack("goliauth");
    enterArchActivePet(g);
    CHECK(says(g, "- NO FREE RACK SLOT -", Pal::INK_DIM));
    CHECK(!opensAPrompt());

    archBackToIdle(g);
    enterSubmenuId(g, SubmenuId::Arch);
    g.onButton(press(Button::B));                 // the picker opens on NEW EGG
    CHECK(says(g, "- NO FREE RACK SLOT -", Pal::INK_DIM));
    CHECK(!opensAPrompt());

    g.stockRack("goliauth");                      // one past full is turned away
    CHECK(g.rackCount() == kRackSlots && g.pet() && !g.petRecord().inEggPhase());
}

// A Daemon's sale price: flat to par, so no level gates a sale, then the Rig Shop's
// kLogStep shape over the levels past it, and never lower for a higher level.
void test_daemon_sale_bits_flat_to_par_then_log_steps() {
    CHECK(daemonSaleBits(0) == kDaemonSaleBits);
    CHECK(daemonSaleBits(kDaemonSaleParLevel) == kDaemonSaleBits);
    CHECK(daemonSaleBits(kDaemonSaleParLevel + 1) == kDaemonSaleBits);
    CHECK(daemonSaleBits(kDaemonSaleParLevel + 2) == 2 * kDaemonSaleBits);
    CHECK(daemonSaleBits(kDaemonSaleParLevel + 8) == 8 * kDaemonSaleBits);
    CHECK(daemonSaleBits(kDaemonSaleParLevel + 40) == 32 * kDaemonSaleBits);
    for (int l = 1; l <= kModEquipLevelMax; ++l)
        CHECK(daemonSaleBits(l) >= daemonSaleBits(l - 1));
}

// SELL is its own row on the picker, just above the RECORDS it feeds, and it lists every
// STORED Daemon whatever its family, not the earlier stages, and not the active pet.
void test_arch_sell_counter_lists_only_stored_daemons() {
    Game g{StartMode::Hatched, "extorgi"};
    g.stockRack("paypup");
    g.stockRack("goliauth");
    g.stockRack("coaxeel");
    const auto tiles = buildArchPickerRows(ContentRegistry::embedded(), g.pet(),
                                           g.operatorRecord().arch.rack,
                                           g.operatorRecord().arch.records);
    CHECK(tiles.size() == static_cast<size_t>(4 + kCreatureLineCount));
    CHECK(tiles[tiles.size() - 2].group.kind == ArchGroup::Kind::Sell);
    CHECK(tiles[tiles.size() - 2].count == 2);

    enterArchSellList(g);
    CHECK(g.archScreen().view() == ArchView::List && g.archRowCount() == 2);
    Framebuffer fb(kActiveW, kActiveH);
    g.render(fb);
    CHECK(hasDarkInk(fb, 0, 0, kActiveW, kActiveH));
}

// The Bits sale: priced on the stored pet's level, and the Daemon leaves a RETIRED
// record behind. With no twin active and nothing to fix, the patches are shown closed.
void test_arch_sell_for_bits_leaves_a_retired_record() {
    Game g{StartMode::Hatched, "paypup"};
    g.stockRack("goliauth", kDaemonSaleParLevel + 8);
    const int before = g.operatorRecord().bits;
    enterArchSale(g, "goliauth");
    CHECK(g.nav() == Game::Nav::Detail);
    const ArchSaleSheet sh = g.archSaleSheet();
    CHECK(sh.daemon && std::strcmp(sh.daemon->id, "goliauth") == 0);
    CHECK(sh.focus == SaleOffer::Bits && sh.offers[0].available);
    CHECK(!sh.offers[static_cast<int>(SaleOffer::Reimage)].available);
    CHECK(!sh.offers[static_cast<int>(SaleOffer::Hotfix)].available);
    Framebuffer fb(kActiveW, kActiveH);
    g.render(fb);
    CHECK(hasDarkInk(fb, 0, 0, kActiveW, kActiveH));

    archConfirmAction(g);
    CHECK(g.operatorRecord().bits == before + 8 * kDaemonSaleBits);
    CHECK(g.rackCount() == 0);
    CHECK(g.operatorRecord().arch.records.size() == 1);
    CHECK(std::strcmp(g.operatorRecord().arch.records[0].id, "goliauth") == 0);
    CHECK(g.operatorRecord().arch.records[0].status == static_cast<uint8_t>(RecordStatus::Retired));
    CHECK(g.nav() == Game::Nav::Submenu);         // back at the (now empty) counter
}

// A closed offer is on the A cycle, so its row can say what it wants, but B on it opens
// no confirm and sells nothing.
void test_arch_sell_closed_offer_cannot_be_taken() {
    Game g{StartMode::Hatched, "paypup"};
    g.stockRack("goliauth");
    enterArchSale(g, "goliauth");
    for (int i = 0; i < 2; ++i) {
        g.onButton(press(Button::A));             // -> Reimage, then Hotfix
        g.onButton(press(Button::B));
        CHECK(!g.archSaleSheet().confirmOpen);
    }
    g.onButton(press(Button::A));                 // wraps to Bits
    CHECK(g.archSaleSheet().focus == SaleOffer::Bits);
    CHECK(g.rackCount() == 1 && g.operatorRecord().arch.records.empty());
}

// HOTFIX spends the Daemon on the active pet's care errors, whatever species it is.
void test_arch_sell_hotfix_clears_the_active_pets_errors() {
    Game g{StartMode::Hatched, "paypup"};
    g.model().setCareMistakes(4);
    g.stockRack("goliauth");
    const int bits = g.operatorRecord().bits;
    enterArchSale(g, "goliauth");
    g.onButton(press(Button::A));
    g.onButton(press(Button::A));
    CHECK(g.archSaleSheet().focus == SaleOffer::Hotfix);
    archConfirmAction(g);
    CHECK(g.model().careMistakes() == 0);
    CHECK(g.operatorRecord().bits == bits);                      // one payout per sale
    CHECK(g.rackCount() == 0 && g.operatorRecord().arch.records.size() == 1);
}

// REIMAGE: a second Extorgi sends the active one back to Barkmail with a clean error
// log and everything else it earned, so the Script->Daemon branch can be raised again.
void test_arch_sell_reimages_an_active_twin_back_to_its_script() {
    Game g{StartMode::Hatched, "extorgi"};
    g.addCombatXp(1200);
    const int lvl = g.petRecord().level;
    CHECK(lvl >= 1);
    g.model().setCareMistakes(3);
    g.livePet().moves.equip(0, "mbr_wipe");       // a Daemon's move, which a Script cannot hold
    g.stockRack("extorgi");
    enterArchSale(g, "extorgi");
    g.onButton(press(Button::A));
    CHECK(g.archSaleSheet().focus == SaleOffer::Reimage);
    CHECK(g.archSaleSheet().offers[static_cast<int>(SaleOffer::Reimage)].available);
    archConfirmAction(g);

    CHECK(g.pet() && std::strcmp(g.pet()->id, "barkmail") == 0);
    CHECK(g.model().careMistakes() == 0);
    CHECK(std::strcmp(g.petRecord().moves.equipped(0), "payload_drop") == 0);
    CHECK(g.petRecord().level == lvl);
    CHECK(g.petRecord().moves.equipped(MoveLoadout::slotsForStage(Stage::Script)) == nullptr);
    CHECK(g.slotKind(MoveLoadout::slotsForStage(Stage::Script)) == SlotKind::Unset);
    CHECK(g.hasNextEvolution());
    CHECK(g.rackCount() == 0 && g.operatorRecord().arch.records.size() == 1);
    CHECK(g.nav() == Game::Nav::Idle);
}

// A Daemon reached by a Trojan divert reimages to the Script it was diverted OFF, which
// hands it back its old family as well as its branch.
void test_arch_reimage_sends_a_diverted_daemon_home() {
    Game g{StartMode::Hatched, "coaxeel"};
    g.stockRack("coaxeel");
    enterArchSale(g, "coaxeel");
    g.onButton(press(Button::A));
    archConfirmAction(g);
    CHECK(g.pet() && std::strcmp(g.pet()->id, "rootgrub") == 0);
    CHECK(std::strcmp(g.pet()->line, "worm") == 0);
    CHECK(g.petRecord().moves.owns("mass_mailer") && !g.petRecord().moves.owns("logic_bomb"));
}

// Reached from an ARCH Store, line-select lets C back out: the pet is on the shelf, where deploying
// it again is one confirm away.
void test_line_select_backs_out_to_arch_when_the_rack_has_a_pet() {
    Game g{StartMode::Hatched, "paypup"};
    // Two unlocked lines, so the hatch actually STOPS on the choice: with one line
    // startHatch skips the modal outright and there is nothing to cancel out of.
    g.unlockAchievement(ach::kDeepWebDepth8);     // unlocks Phishing
    enterArchNewEgg(g);
    CHECK(g.inLineSelect() && g.rackCount() == 1 && !g.pet());

    tapC(g);                                      // back out: no egg laid
    CHECK(!g.inLineSelect());
    CHECK(g.nav() == Game::Nav::Submenu && g.archScreen().view() == ArchView::Picker);
    CHECK(g.rackCount() == 1 && !g.pet());        // still parked between the two rooms

    // C from the picker returns to the choice rather than dropping the player into a
    // habitat with nothing living in it: the two rooms are the only two rooms.
    tapC(g);
    CHECK(g.inLineSelect());
    tapC(g);
    CHECK(g.nav() == Game::Nav::Submenu);

    // Deploying with no active pet is a plain thaw: the pet comes back and the slot is
    // freed, rather than the swap a Deploy normally is. Walked from the picker the gate
    // is already standing on: backing out to the carousel is exactly what this state
    // does not offer.
    archOpenStoredPet(g, "paypup");
    archConfirmAction(g);
    CHECK(g.pet() && std::strcmp(g.pet()->id, "paypup") == 0);
    CHECK(g.rackCount() == 0);                    // freed, not left holding a copy
}

// ...and with an EMPTY rack the old rule stands exactly as it was: there is nowhere to go
// back to, so the choice can't be cancelled.
void test_line_select_cannot_be_cancelled_with_an_empty_rack() {
    Game g;                                       // fresh save
    g.unlockAchievement(ach::kDeepWebDepth8);     // a real choice to be stuck on
    g.resetToHatch();
    CHECK(g.inLineSelect() && g.rackCount() == 0);
    tapC(g);
    CHECK(g.inLineSelect());                      // C is still inert here
    pickFirstEggLine(g);
    CHECK(g.pet() != nullptr);
}

// STAT surfaces the persisted generation + the lifetime footer.
void test_stat_footer_and_generation() {
    Game g{StartMode::Hatched, "cryptoshell"};
    CHECK(g.petRecord().generation == 1);
    enterSubmenuId(g, SubmenuId::Stat);
    Framebuffer fb(kActiveW, kActiveH);
    g.render(fb);                                           // vitals page (name + gen)
    CHECK(hasDarkInk(fb, 0, 0, kActiveW, kActiveH));
    g.onButton(press(Button::A));                          // page to the Hacker-Log
    g.render(fb);
    CHECK(hasDarkInk(fb, 0, 150, kActiveW, kActiveH));      // lifetime footer band renders
}

// Grayscale gate: the ARCH record with a populated rack (Deploy variant) reads
// without colour, and the inline confirm overlay does too.
void test_arch_rack_grayscale() {
    Game g{StartMode::Hatched, "paypup"};
    g.stockRack("cryptoshell");
    enterSubmenuId(g, SubmenuId::Arch);
    Framebuffer fb(kActiveW, kActiveH);
    g.render(fb); CHECK(hasDarkInk(fb, 0, 0, kActiveW, kActiveH));   // the group picker
    enterArchStoredPet(g, "cryptoshell");                  // its record (Deploy)
    g.render(fb); CHECK(hasDarkInk(fb, 0, 0, kActiveW, kActiveH));
    g.onButton(press(Button::B));                          // Deploy -> confirm overlay
    g.render(fb); CHECK(hasDarkInk(fb, 0, 0, kActiveW, kActiveH));
}

// A one-frame creature draws still, since idleFrame() never indexes a frame the sheet lacks. A
// longer sheet animates with no change here.
void test_idle_frame_single_frame_safe() {
    SpriteData one{}; one.frames = 1;            // a single-frame placeholder
    for (int b = 0; b < 24; ++b) CHECK(idleFrame(one, b) == 0);   // always valid + static

    SpriteData two{}; two.frames = 2;            // breathe, but no blink frame
    bool saw0 = false, saw1 = false;
    for (int b = 0; b < 24; ++b) {
        const int f = idleFrame(two, b);
        CHECK(f >= 0 && f < 2);                  // never the absent blink frame
        saw0 |= (f == 0); saw1 |= (f == 1);
    }
    CHECK(saw0 && saw1);                          // both breathe frames used

    const SpriteData& pay = ASSET_SPR_PET_PAYPUP;  // rich sheet: blink reachable
    bool sawBlink = false;
    for (int b = 0; b < 24; ++b) {
        const int f = idleFrame(pay, b);
        CHECK(f >= 0 && f < pay.frames);
        sawBlink |= (f == 2);
    }
    CHECK(sawBlink);
}

// --- Resting motion (core/model/idle_wander.h) -----------------------------

// Run a mover for a while and describe where it went. `beats` are heartbeats, so
// these figures are what the habitat would actually have drawn over that stretch.
struct WanderTrace {
    int minX = 0, maxX = 0, minY = 0, maxY = 0;
    int onShelfBeats = 0;      // heartbeats spent with the feet on the floor
    int lowBeats = 0;          // ...spent in the bottom third of the box
    int highBeats = 0;         // ...and in the top third
    int movingBeats = 0;       // ...spent going somewhere on either axis
    int movedYBeats = 0;       // ...spent changing height
    int longestStill = 0;      // the longest unbroken stretch parked between trips
};
static WanderTrace traceWander(Locomotion loco, int beats) {
    IdleWander w;
    WanderTrace t;
    int lastX = 0, lastY = 0, still = 0;
    for (int i = 0; i < beats; ++i) {
        w.step(loco);
        const int x = w.offsetX(), y = w.offsetY();
        t.minX = std::min(t.minX, x); t.maxX = std::max(t.maxX, x);
        t.minY = std::min(t.minY, y); t.maxY = std::max(t.maxY, y);
        if (y == 0) ++t.onShelfBeats;
        if (y <= kWanderRiseMax / 3) ++t.lowBeats;
        if (y >= kWanderRiseMax * 2 / 3) ++t.highBeats;
        if (x != lastX || y != lastY) { ++t.movingBeats; still = 0; }
        else t.longestStill = std::max(t.longestStill, ++still);
        if (y != lastY) ++t.movedYBeats;
        lastX = x; lastY = y;
    }
    return t;
}

// A chase moves the way the creature does from its first beat: what flies or swims climbs to what
// it is after, and a floor mover stays on the shelf.
void test_idle_wander_chases_in_its_own_way() {
    for (Locomotion loco : {Locomotion::Walk, Locomotion::Fly, Locomotion::Swim,
                            Locomotion::Ground, Locomotion::Static}) {
        const bool rises = loco == Locomotion::Fly || loco == Locomotion::Swim;
        IdleWander w;
        for (int i = 0; i < 40; ++i) w.chase(loco, 6, 9, Facing::Left);
        CHECK(w.offsetX() == 6 && w.offsetY() == (rises ? 9 : 0));
        CHECK(w.heading() == Facing::Left);
        w.chase(Locomotion::Walk, 6, 9, Facing::Left);   // grown into something that walks
        CHECK(w.offsetY() == 0);
    }
}

// The box is the whole safety contract: the sprite is drawn from this offset, so a
// mover that walks out of it walks off the canvas. Every locomotion is bounded by
// the same box no matter how long it runs, and none of them ever go BELOW the shelf.
void test_idle_wander_stays_inside_the_living_box() {
    for (Locomotion loco : {Locomotion::Walk, Locomotion::Fly, Locomotion::Swim,
                            Locomotion::Ground, Locomotion::Static}) {
        const WanderTrace t = traceWander(loco, 4000);
        CHECK(t.minX >= -kWanderHalfSpanX && t.maxX <= kWanderHalfSpanX);
        CHECK(t.minY >= 0 && t.maxY <= kWanderRiseMax);
        // ...and every mover that moves at all uses both sides of the box rather than
        // one. Static is the exception by definition: it is the row an egg declares to
        // say it goes nowhere, so "nowhere" is what it has to keep doing.
        if (loco == Locomotion::Static) CHECK(t.movingBeats == 0);
        else CHECK(t.maxX > 0 && t.minX < 0);
    }
}

// A walker ambles and stands still, a flier is almost always in the air, and a swimmer drifts on
// both axes and holds station.
//
// The habitat plays "walk" while the wander travels, so longestStill asks whether a mover rests
// long enough to play its idle through.
void test_idle_wander_reads_differently_per_locomotion() {
    const int beats = 4000;

    const WanderTrace walk = traceWander(Locomotion::Walk, beats);
    CHECK(walk.onShelfBeats == beats);        // never once off the floor
    CHECK(walk.movedYBeats == 0);
    CHECK(walk.movingBeats > 0);              // but it does get about
    CHECK(walk.movingBeats < beats / 2);      // ...spending most of its time parked

    const WanderTrace fly = traceWander(Locomotion::Fly, beats);
    CHECK(fly.onShelfBeats * 100 < beats);    // touches down on under 1% of beats
    CHECK(fly.lowBeats * 10 < beats);         // and is rarely even near the floor
    CHECK(fly.maxY == kWanderRiseMax);        // it is the top of the box it lives in
    CHECK(fly.movingBeats > beats / 2);       // hardly ever still
    CHECK(fly.longestStill < 8);              // and never long enough to pose

    const WanderTrace swim = traceWander(Locomotion::Swim, beats);
    CHECK(swim.onShelfBeats * 100 < beats);   // nothing pulls it down...
    CHECK(swim.highBeats * 10 > beats);       // ...and nothing holds it up either:
    CHECK(swim.lowBeats * 10 > beats);        // it uses the whole depth of the box
    CHECK(swim.movingBeats > beats / 3);      // it does spend its time drifting...
    CHECK(swim.movingBeats < beats * 2 / 3);  // ...but it is not the flier: it stops
    CHECK(swim.movedYBeats > beats / 5);      // and the drift is on both axes
    // Long enough parked for a four-frame idle at holdBeats=2 to run its whole loop.
    CHECK(swim.longestStill >= 8);
}

// A crawler is the floor-mover a walker only nearly is. It shares the shelf, but it
// also gives up the 2px shelf bob the habitat draws on top of the drift, which is
// the whole of the difference, and the reason the Worm line needed its own row.
void test_idle_wander_crawler_never_leaves_the_floor() {
    const int beats = 4000;
    const WanderTrace crawl = traceWander(Locomotion::Ground, beats);
    CHECK(crawl.onShelfBeats == beats);
    CHECK(crawl.movedYBeats == 0);
    CHECK(crawl.movingBeats > 0);            // it does still get about, slowly

    CHECK(!IdleWander::bobs(Locomotion::Ground));
    CHECK(IdleWander::bobs(Locomotion::Walk));   // ...where a walker still lifts
}

// The habitat has ONE call site and no reset hook, so the component has to notice a
// new occupant itself, otherwise a walker that evolved into a swimmer would keep
// its feet glued to the shelf until a reboot.
void test_idle_wander_rehomes_when_the_mover_changes() {
    IdleWander w;
    for (int i = 0; i < 200; ++i) w.step(Locomotion::Walk);
    CHECK(w.offsetY() == 0);

    w.step(Locomotion::Swim);                 // a different creature entirely
    CHECK(w.offsetX() == 0 && w.offsetY() == 0);   // back on the anchor to start from
    bool leftTheFloor = false;
    for (int i = 0; i < 200; ++i) { w.step(Locomotion::Swim); leftTheFloor |= w.offsetY() > 0; }
    CHECK(leftTheFloor);

    w.park();
    CHECK(w.offsetX() == 0 && w.offsetY() == 0);
}

// The worm flourish (core/model/idle_fork.h): rare, the extras arrive one at a time,
// and all of them die on the same beat. A worm forks and keeps its copies; a line
// without Replication does neither.
void test_idle_fork_runs_whole_and_only_for_replicators() {
    IdleFork f;
    for (int i = 0; i < 1000; ++i) { f.step(false); CHECK(f.stage() == ForkStage::Rest); }

    int rest = 0;
    while (f.stage() == ForkStage::Rest) { f.step(true); ++rest; }
    CHECK(rest == kIdleForkRestBeats);
    int shown = 0;
    while (f.stage() == ForkStage::Spawn) {
        CHECK(f.extras() >= shown && f.extras() <= shown + 1);
        shown = f.extras();
        f.step(true);
    }
    CHECK(shown == kIdleForkExtras);
    CHECK(f.stage() == ForkStage::Look);
    while (f.stage() == ForkStage::Look) f.step(true);
    for (int b = 0; b < kIdleForkDieBeats; ++b) {
        CHECK(f.stage() == ForkStage::Die);
        CHECK(f.extras() == kIdleForkExtras);
        f.step(true);
    }
    CHECK(f.stage() == ForkStage::Rest);
    CHECK(f.extras() == 0);

    Game worm{StartMode::Hatched, "nodeatode"};
    Game other{StartMode::Hatched, "paypup"};
    CHECK(worm.idleCompanionCount() == 1);
    CHECK(other.idleCompanionCount() == 0);
    uint32_t t = 0;
    bool wormForked = false, otherForked = false;
    for (int i = 0; i < kIdleForkRestBeats + 2; ++i) {
        worm.tick(t += kHeartbeatMs);
        other.tick(t);
        wormForked |= worm.home().fork().stage() != ForkStage::Rest;
        otherForked |= other.home().fork().stage() != ForkStage::Rest;
    }
    CHECK(wormForked);
    CHECK(!otherForked);
}

// The relay (core/model/idle_relay.h): after its rest the byte hops once per copy, in
// order, each copy chomps on the beats right after its catch, and then it rests again.
// No copies, no relay.
void test_idle_relay_hops_in_order_and_chomps_on_catch() {
    IdleRelay none;
    for (int i = 0; i < 500; ++i) { none.step(0); CHECK(none.hop() == -1); }

    IdleRelay r;
    int rest = 0;
    while (r.hop() == -1) { r.step(3); ++rest; }
    CHECK(rest == kIdleRelayRestBeats);
    for (int h = 0; h < 3; ++h) {
        for (int b = 0; b < kIdleRelayHopBeats; ++b) {
            CHECK(r.hop() == h);
            CHECK(r.beatInHop() == b);
            CHECK(r.chomping() == (h > 0 && b < kIdleRelayChompBeats ? h - 1 : -1));
            r.step(3);
        }
    }
    for (int b = 0; b < kIdleRelayChompBeats; ++b) {
        CHECK(r.hop() == -1);
        CHECK(r.chomping() == 2);
        r.step(3);
    }
    CHECK(r.chomping() == -1);
    for (int i = 0; i < kIdleRelayRestBeats - 1; ++i) { r.step(3); CHECK(r.hop() == -1); }
}

// The disguise (core/model/idle_disguise.h): rare; the glitch shows the creature torn,
// then the prop torn; the prop gives itself away with its eyes; the next disguise is a
// different prop. A Trojan holds still while disguised and a line without the flag
// never disguises.
void test_idle_disguise_swaps_tells_and_holds_still() {
    IdleDisguise none;
    for (int i = 0; i < 1000; ++i) { none.step(false); CHECK(!none.showsProp() && !none.torn()); }

    IdleDisguise d;
    int rest = 0;
    while (d.stage() == DisguiseStage::Rest) { d.step(true); ++rest; }
    CHECK(rest == kIdleDisguiseRestBeats);
    const int firstSlot = d.slot();
    CHECK(d.torn() && !d.showsProp());          // the creature tears first...
    d.step(true);
    CHECK(d.torn() && d.showsProp());           // ...then the prop arrives torn
    d.step(true);
    bool eyes = false;
    while (d.stage() == DisguiseStage::Hidden) {
        CHECK(d.showsProp() && !d.torn());
        eyes |= d.propFrame() == 3;
        d.step(true);
    }
    CHECK(eyes);
    CHECK(d.torn() && d.showsProp());
    d.step(true);
    CHECK(d.torn() && !d.showsProp());
    d.step(true);
    CHECK(d.stage() == DisguiseStage::Rest);
    CHECK(d.slot() != firstSlot);

    Game trojan{StartMode::Hatched, "keyloggerhead"};
    Game other{StartMode::Hatched, "paypup"};
    uint32_t t = 0;
    bool trojanHid = false, otherHid = false, movedWhileHidden = false;
    int heldX = 0;
    for (int i = 0; i < kIdleDisguiseRestBeats + kIdleDisguiseHiddenBeats; ++i) {
        trojan.tick(t += kHeartbeatMs);
        other.tick(t);
        otherHid |= other.home().disguise().showsProp();
        if (trojan.home().disguise().stage() == DisguiseStage::Hidden) {
            if (!trojanHid) heldX = trojan.home().wander().offsetX();
            trojanHid = true;
            movedWhileHidden |= trojan.home().wander().offsetX() != heldX;
        }
    }
    CHECK(trojanHid);
    CHECK(!otherHid);
    CHECK(!movedWhileHidden);
}

// The harvest (core/model/idle_harvest.h): rare, the streams come before the hold, and
// only a line whose resting trick it is ever does it.
void test_idle_harvest_streams_then_holds_for_harvesters_only() {
    IdleHarvest h;
    int rest = 0;
    while (h.stage() == HarvestStage::Rest) { h.step(true); ++rest; }
    CHECK(rest == kIdleHarvestRestBeats);
    for (int b = 0; b < kIdleHarvestStreamBeats; ++b) {
        CHECK(h.stage() == HarvestStage::Stream);
        h.step(true);
    }
    for (int b = 0; b < kIdleHarvestHoldBeats; ++b) {
        CHECK(h.stage() == HarvestStage::Hold);
        h.step(true);
    }
    CHECK(h.stage() == HarvestStage::Rest);

    Game ransom{StartMode::Hatched, "paypup"};
    Game other{StartMode::Hatched, "keyloggerhead"};
    uint32_t t = 0;
    bool ransomHeld = false, otherHeld = false;
    for (int i = 0; i < kIdleHarvestRestBeats + kIdleHarvestStreamBeats + 1; ++i) {
        ransom.tick(t += kHeartbeatMs);
        other.tick(t);
        ransomHeld |= ransom.home().harvest().stage() == HarvestStage::Hold;
        otherHeld |= other.home().harvest().stage() != HarvestStage::Rest;
    }
    CHECK(ransomHeld);
    CHECK(!otherHeld);
}

// The mail skim (core/model/idle_feeding.h): after its rest one scrap of each kind sinks
// in, from alternate edges, and the pet's mouth is on every one it bites, however its
// kind moves; then the squat and the login, and it rests again.
void test_idle_feeding_catches_every_scrap() {
    for (const Locomotion loco : {Locomotion::Swim, Locomotion::Ground, Locomotion::Static}) {
        IdleFeeding f;
        IdleWander w;
        const auto beat = [&] {
            f.step(true, w.offsetX(), w.offsetY());
            if (const Mail* m = f.target())
                w.chase(loco, IdleFeeding::standX(*m), IdleFeeding::standY(*m),
                        IdleFeeding::facing(*m));
        };
        for (int skim = 0; skim < 12; ++skim) {
            for (int i = 0; i < kIdleFeedRestBeats; ++i) { beat(); CHECK(!f.active()); }
            int bites = 0;
            bool kinds[kMailKinds] = {};
            beat();
            CHECK(f.feeding());
            for (int i = 0; i < 200 && f.feeding(); ++i) {
                const int px = w.offsetX(), py = w.offsetY();
                beat();
                if (!f.biting()) continue;
                const Mail& m = f.letter(bites);
                if (m.state != MailState::Bitten || m.biteBeat > 0) continue;
                const int mouth = px + (IdleFeeding::facing(m) == Facing::Right ? 1 : -1) *
                                           kIdleFeedMouthForwardPx;
                CHECK(std::abs(mouth - m.x) <= kIdleFeedMouthReachPx);
                CHECK(m.y >= py && m.y <= py + kIdleFeedMouthRisePx);
                CHECK(bites == 0 || (m.x < 0) != (f.letter(bites - 1).x < 0));
                kinds[static_cast<int>(m.kind)] = true;
                ++bites;
            }
            CHECK(bites == kIdleFeedLetters);
            CHECK(kinds[0] && kinds[1] && kinds[2]);
            CHECK(f.stage() == FeedStage::Squat && !f.squatted());
            while (f.stage() == FeedStage::Squat) beat();
            CHECK(f.squatted() && f.loginStep() == LoginStep::User);
            while (f.stage() == FeedStage::Login) beat();
        }
    }

    IdleFeeding none;
    for (int i = 0; i < 1000; ++i) { none.step(false, 0, 0); CHECK(!none.active()); }

    Game phish{StartMode::Hatched, "tadpoll"};
    Game other{StartMode::Hatched, "paypup"};
    uint32_t t = 0;
    bool phishFed = false, otherFed = false;
    for (int i = 0; i < 2 * kIdleFeedRestBeats; ++i) {
        phish.tick(t += kHeartbeatMs);
        other.tick(t);
        phishFed |= phish.home().feeding().feeding();
        otherFed |= other.home().feeding().feeding();
    }
    CHECK(phishFed);
    CHECK(!otherFed);
}

// The lure (core/model/idle_lure.h) takes turns with the skim: it never runs while a
// skim does, it comes round for a skimming line only, and its pet holds still while the
// bait is out.
void test_idle_lure_takes_turns_with_the_skim() {
    Game phish{StartMode::Hatched, "tadpoll"};
    Game other{StartMode::Hatched, "paypup"};
    uint32_t t = 0;
    bool lured = false, otherLured = false, held = true;
    int lastX = 0;
    for (int i = 0; i < 2 * kIdleFeedRestBeats; ++i) {
        phish.tick(t += kHeartbeatMs);
        other.tick(t);
        const bool on = phish.home().lure().active();
        CHECK(!(on && phish.home().feeding().active()));
        if (on && lured) held &= phish.home().wander().offsetX() == lastX;
        lured |= on;
        lastX = phish.home().wander().offsetX();
        otherLured |= other.home().lure().active();
    }
    CHECK(lured);
    CHECK(held);
    CHECK(!otherLured);
}

// The bait is not the same show every time: the cursor goes for each tag, from each edge.
void test_idle_lure_varies_its_catch() {
    IdleLure lure;
    bool tags[kIdleLureTags] = {};
    bool left = false, right = false;
    for (int i = 0; i < 20 * kIdleLureRestBeats; ++i) {
        lure.step(true);
        if (lure.stage() != LureStage::Click) continue;
        tags[lure.target()] = true;
        left |= lure.edge() < 0;
        right |= lure.edge() > 0;
    }
    for (const bool caught : tags) CHECK(caught);
    CHECK(left && right);
}

// A shapeshifter's vanish (core/model/idle_vanish.h) and mimic (core/model/idle_mimic.h)
// both come round, never at once and never over a colour drift, and only for that line.
void test_idle_shapeshift_takes_turns_with_the_drift() {
    Game shifter{StartMode::Hatched, "morphopus"};
    Game other{StartMode::Hatched, "paypup"};
    uint32_t t = 0;
    bool vanished = false, mimicked = false, otherShifted = false;
    for (int i = 0; i < 3 * kIdleVanishRestBeats; ++i) {
        shifter.tick(t += kHeartbeatMs);
        other.tick(t);
        const bool v = shifter.home().vanish().active(), m = shifter.home().mimic().active();
        CHECK(!(v && m));
        CHECK(!((v || m) && shifter.home().camo().level() > 0));
        vanished |= v;
        mimicked |= m;
        otherShifted |= other.home().vanish().active() || other.home().mimic().active();
    }
    CHECK(vanished);
    CHECK(mimicked);
    CHECK(!otherShifted);
}

// The seam, at the engine: a raised pet drifts around its shelf as the heartbeat
// runs, and an egg does not. An egg sits where it was laid, with its incubation
// countdown drawn directly above it.
void test_habitat_moves_a_pet_and_parks_an_egg() {
    Game g{StartMode::Hatched};
    uint32_t t = 0;
    CHECK(g.nav() == Game::Nav::Idle);
    bool moved = false;
    for (int i = 0; i < 200 && !moved; ++i) {
        g.tick(t += kHeartbeatMs);
        moved = g.home().wander().offsetX() != 0;
    }
    CHECK(moved);

    Game egg{StartMode::FreshHatch};
    for (int i = 0; i < 200; ++i) {
        egg.tick(t += kHeartbeatMs);
        CHECK(egg.home().wander().offsetX() == 0 && egg.home().wander().offsetY() == 0);
    }
}

// ===========================================================================
// Sim-Battle + combat integration
// ===========================================================================

// The clocks start again from zero every 49.7 days. A deadline set just before that still
// falls when it should, and one that has passed never comes due again.
void test_deadline_holds_across_a_clock_wrap() {
    const uint32_t before = 0u - 1000u;
    Deadline d = Deadline::in(before, 5000);
    CHECK(d.leftMs(before) == 5000 && d.leftMs(before + 1000) == 4000);
    CHECK(d.pending(before + 4999) && !d.pending(before + 5000));
    CHECK(!d.pending(before + 0x80000000u));
    CHECK(Deadline::in(before, 1000).isSet());         // landing on 0 is still a deadline
    d.lapse(before + 4999);
    CHECK(d.isSet());
    d.lapse(before + 5000);
    CHECK(!d.isSet() && !d.pending(before));
}

// The same wrap, lived through by a whole game: the pet goes on getting hungry, and what is
// armed on it lasts its hour and no longer.
void test_a_pet_lives_through_a_clock_wrap() {
    Game g{StartMode::Hatched, "paypup"};
    uint32_t t = 0u - 10u * 60u * 1000u;               // ten minutes short of the wrap
    g.tick(0x7FFFFFFFu);                               // one jump reaches half the clock
    g.tick(t);
    g.model().setHunger(100);
    g.livePet().armed.backupShield = Deadline::in(g.lifetimeUptimeMs(), 60u * 60u * 1000u);
    g.livePet().armed.patchBuff = g.livePet().armed.backupShield;
    for (int m = 1; m < 60; ++m) {
        g.tick(t += 60u * 1000u);
        if (m < 59) CHECK(g.backupShieldArmed());
    }
    CHECK(g.model().hunger() < 100);
    g.tick(t += 2u * 60u * 1000u);
    CHECK(!g.backupShieldArmed() && !g.petRecord().armed.backupShield.isSet());
    CHECK(!g.petRecord().armed.patchBuff.isSet());
}

// Whatever the player would hate to lose is marked for saving as it happens, rather than
// left to the next autosave. A fight is not here: it writes its own save as it ends.
void test_a_lasting_change_owes_a_save() {
    using Step = std::function<void(Game&)>;
    const auto press = [](Button b) { return [b](Game& g) { g.onButton(::press(b)); }; };
    const auto tap = [](Game& g) { tapB(g); };
    const auto onHomeNetwork = [](Game& g) { g.setHomeNetwork(0x112233445566ull, "HOME"); };
    const auto inCrew = [&](Game& g) { onHomeNetwork(g); CHECK(g.joinCrew(0)); };
    const auto arenaRow = [](Game& g) {
        g.liveOperator().world.sectorCleared[0] = true;
        enterSubmenuId(g, SubmenuId::Expl);
        explPickCategory(g, ExplCat::Arena);
    };
    constexpr uint32_t kBitsOnlySeed = 1;   // an untiered cache's one draw misses
    const auto itemsHeld = [](const Game& g) {
        int n = 0;
        for (const Inventory::Stack& s : g.inventory().stacks()) n += s.qty;
        return n;
    };
    const auto wifiOutcome = [](WifiOutcome want) {
        return [want](Game& g) {
            for (int i = 0; i < 50; ++i) {
                walkToWifiEvent(g);
                if (g.wifiEvent()->outcome == want) return;
                resolveWifiEventToIdle(g);
            }
        };
    };
    const struct {
        const char* what;
        Step before, change;
    } kRows[] = {
        {"XP", nullptr, [](Game& g) { g.addCombatXp(1); }},
        {"a species seen", nullptr, [](Game& g) { g.markCreatureSeen("tadpoll"); }},
        {"a species raised", nullptr, [](Game& g) { g.markCreatureRaised("tadpoll"); }},
        {"a filled loadout", nullptr, [](Game& g) { g.fillLoadout(); }},
        {"a title earned", nullptr, [](Game& g) { g.unlockTitle(1); }},
        {"a title worn",
         [](Game& g) { g.unlockTitle(1); enterCfgTarget(g, CfgScreen::Titles); },
         press(Button::B)},
        {"a tag", nullptr, [](Game& g) { CHECK(g.setHackerTag("ACE")); }},
        {"a background", nullptr,
         [](Game& g) { CHECK(g.setBackgroundPick(SceneId::None)); }},
        {"a theme",
         [](Game& g) {
             for (const ThemeDef& t : kThemes)
                 if (t.earnedById) g.inventory().add(t.earnedById, 1);
             g.tick(kHeartbeatMs);   // the sweep folds the bag into the shelf
         },
         [](Game& g) {
             const int worn = g.settingsRecord().theme;
             for (int p = 0; g.settingsRecord().theme == worn && p < kThemeCount; ++p)
                 g.setThemePick(p);
             CHECK(g.settingsRecord().theme != worn);
             setPalTheme(worn);
         }},
        {"a home network", nullptr, onHomeNetwork},
        {"a crew changed", inCrew, [](Game& g) { CHECK(g.joinCrew(1)); }},
        {"a crew left", inCrew, [](Game& g) { g.leaveCrew(); }},
        {"a cache opened",
         [](Game& g) { g.inventory().add("sealed_cache_common", 1); },
         [](Game& g) { openCache(g, "sealed_cache_common"); }},
        {"a stack opened",
         [](Game& g) { g.inventory().add("sealed_cache_common", 3); },
         [](Game& g) { bulkOpenCaches(g, "sealed_cache_common"); }},
        {"a cache holding only Bits",
         [](Game& g) {
             g.inventory().add("sealed_cache", 1);
             g.seedRng(kBitsOnlySeed);
         },
         [&](Game& g) {
             const int held = itemsHeld(g);
             openCache(g, "sealed_cache");
             CHECK(itemsHeld(g) == held - 1);
         }},
        {"a ticket spent",
         [](Game& g) {
             g.inventory().add("decryptogram", 1);
             enterHackerSlot(g, HackerSlotId::Vault);
         },
         press(Button::B)},
        {"a mod fitted",
         [](Game& g) {
             enterLoadoutTab(g, 0);
             for (Button b : {Button::A, Button::A, Button::B, Button::B})
                 g.onButton(::press(b));
         },
         press(Button::B)},
        {"a move taken out", [&](Game& g) { enterLoadoutTab(g, 1); tap(g); }, tap},
        {"a move put in",
         [&](Game& g) {
             g.livePet().moves.unequip(0);
             enterLoadoutTab(g, 1);
             tap(g);
             tapA(g);
             tap(g);
         },
         press(Button::B)},
        {"an automatic defrag",
         [](Game& g) {
             g.liveOperator().bits = 99999;
             g.buyRigUpgrade(kRigRowDiskMaintenance);
             g.model().setFragmentation(100);
         },
         [](Game& g) { g.returnToExplore(); }},
        {"a bracket drawn", arenaRow, press(Button::B)},
        {"a bracket dismissed",
         [&](Game& g) { arenaRow(g); tap(g); g.eliminateFromTourney(); },
         press(Button::B)},
        {"a guardian's loot", wifiOutcome(WifiOutcome::OpenCache), press(Button::B)},
        {"an ally", wifiOutcome(WifiOutcome::FriendlyVisit), press(Button::B)},
        {"a shop's sale",
         [](Game& g) {
             g.liveOperator().bits = 99999;
             enterWalk(g);
             for (int i = 0; i < 2000 && g.nav() != Game::Nav::Shop; ++i) {
                 if (g.nav() == Game::Nav::Idle) pingExplore(g);
                 else if (g.nav() == Game::Nav::ModShop) tapC(g);
                 else if (g.nav() == Game::Nav::Combat) g.tick(g.nowMs() + kHeartbeatMs);
                 else tapB(g);
             }
             CHECK(g.nav() == Game::Nav::Shop);
         },
         tap},
    };
    for (const auto& row : kRows) {
        MemSaveStore store;
        Game g(StartMode::Hatched, "paypup", &store);
        if (row.before) row.before(g);
        CHECK(g.saveNow());
        CHECK(!g.saveSchedule().dirty());
        row.change(g);
        if (!g.saveSchedule().dirty()) std::printf("  no save owed for %s\n", row.what);
        CHECK(g.saveSchedule().dirty());
    }
}
