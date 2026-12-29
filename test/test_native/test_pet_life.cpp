// test_pet_life.cpp: native gates for a pet's life: which path it is on and what it becomes,
// the move slots it fills on the way, what comes out of its egg, and what neglect costs.
//
// The growth rules are asked of the Pet record (core/model/pet.h), with no game around it.
#include "test_gates.h"

#include <algorithm>

#include "core/model/pet.h"

namespace {

const ContentRegistry& reg() {
    static const ContentRegistry r = ContentRegistry::embedded();
    return r;
}
Pet petOf(const char* id) {
    Pet p;
    p.creature = reg().creature(id);
    return p;
}
bool is(const CreatureDef* c, const char* id) { return c && std::strcmp(c->id, id) == 0; }
bool holds(const Pet& p, int slot, const char* move) {
    const char* id = p.moves.equipped(slot);
    return move ? id && std::strcmp(id, move) == 0 : !id;
}

// Through the reveal, onto the new form.
void evolveNow(Game& g, uint32_t& t) {
    g.forceEvolution();
    advanceToReveal(g, t);
    g.onButton(press(Button::B));
}
void starve(Game& g, uint32_t& t) {
    g.model().setHunger(0);
    g.tick(t += kHeartbeatMs);
}
bool logged(const Game& g, const char* text) {
    for (int i = 0; i < g.log().size(); ++i)
        if (std::strcmp(g.log().at(i).text, text) == 0) return true;
    return false;
}
// The egg's clock run out, by the same acceleration a found network gives it.
void hatchNow(Game& g, uint32_t& t) {
    g.accelerateEggHatch(kBootHatchMs);
    g.tick(t += kHeartbeatMs);
}

}  // namespace

// --- Gate: a pet's path, and so its next form, is the USB's before it is its care's ---
void test_pet_path_and_successor() {
    Pet p = petOf("malbear");
    CHECK(is(p.successor(reg()), "bruinforce"));
    p.model.setCareMistakes(kCareGoodMax + 1);
    CHECK(is(p.successor(reg()), "berserkernel"));
    p.usb = {UsbDevice::Signed};
    CHECK(p.pathBranch() == CareBranch::Good && is(p.successor(reg()), "bruinforce"));
    p.model.setCareMistakes(kCareDying);
    CHECK(p.pathBranch() == CareBranch::Dying);
    CHECK(is(petOf("paypup").successor(reg()), "barkmail"));   // one way on, whatever the care
    CHECK(!petOf("bruinforce").successor(reg()) && !Pet{}.successor(reg()));

    // A divert onto a Daemon reads the same path.
    Pet grub = petOf("rootgrub");
    CHECK(is(grub.trojanDivert(reg()), grub.creature->evolvesToTrojanId));
    grub.usb = {UsbDevice::Bad};
    CHECK(is(grub.trojanDivert(reg()), grub.creature->evolvesToTrojanBadId));
    CHECK(!petOf("paypup").trojanDivert(reg()) && !Pet{}.trojanDivert(reg()));
    Pet fish = petOf("phishlet");                  // one way to divert, whatever the path
    fish.model.setCareMistakes(kCareGoodMax + 1);
    CHECK(is(fish.trojanDivert(reg()), "keyloggerhead"));
}

// --- Gate: the wait for the next form, and what stops it ever arriving ---
void test_pet_wait_for_the_next_stage() {
    Pet p = petOf("paypup");
    p.stageEnteredMs = 500;
    CHECK(p.nextStageInMs(reg(), 500) == kEvolveProcessToScriptMs);
    CHECK(!p.readyToEvolve(reg(), 499 + kEvolveProcessToScriptMs));
    CHECK(p.readyToEvolve(reg(), 500 + kEvolveProcessToScriptMs));
    CHECK(p.nextStageInMs(reg(), 500 + 2 * kEvolveProcessToScriptMs) == 0);   // not wrapped
    p.model.setCareMistakes(kCareDying);
    CHECK(!p.readyToEvolve(reg(), 500 + kEvolveProcessToScriptMs));
    p.model.setCareMistakes(0);
    p.usb = {UsbDevice::Halt};
    CHECK(!p.hasNextStage(reg()) && !p.readyToEvolve(reg(), 500 + kEvolveProcessToScriptMs));

    // An egg's boundary is its hatch, on its own clock, and never an evolution.
    Pet egg = petOf("cryptoshell");
    egg.bootHatchRemainMs = 7000;
    egg.usb = {UsbDevice::Halt};
    CHECK(egg.hasNextStage(reg()) && egg.nextStageInMs(reg(), 0) == 7000);
    egg.bootHatchRemainMs = 0;
    CHECK(!egg.readyToEvolve(reg(), 2 * kEvolveScriptToDaemonMs));
    CHECK(petOf("bruinforce").nextStageInMs(reg(), 0) == 0);
}

// --- Gate: a slot keeps the kind it opened with, and holds only a move the pet can use there ---
void test_pet_slots_settle() {
    // A save from before slot kinds: a Defend move in an Attack slot moves to one it fits.
    Pet p = petOf("paypup");                       // Attack, Defend
    p.moves = MoveLoadout::startingForLine(reg(), "ransomware");
    p.moves.equip(0, "aes_lockbox");
    p.settleSlots(reg());
    CHECK(holds(p, 0, "payload_drop") && holds(p, 1, "aes_lockbox"));
    CHECK(p.slotKinds[0] == SlotKind::Attack && p.slotKinds[1] == SlotKind::Defend);
    CHECK(p.slotKinds[2] == SlotKind::Unset && holds(p, 2, nullptr));   // not open yet

    // The player's own choice stands, and so does a kind already stamped.
    p.moves.equip(0, "screen_locker");
    p.creature = reg().creature("malbear");        // would type slot 1 Attack
    p.settleSlots(reg());
    CHECK(holds(p, 0, "screen_locker") && p.slotKinds[1] == SlotKind::Defend);
    CHECK(p.slotKinds[2] == SlotKind::Defend);

    // A Defend slot stays open rather than take an Attack.
    Pet lone = petOf("paypup");
    lone.moves.grant("packet_storm");
    lone.moves.grant("fork_bomb");
    lone.settleSlots(reg());
    CHECK(holds(lone, 0, "packet_storm") && holds(lone, 1, nullptr));

    // A new line types its slots afresh.
    p.slotKinds[0] = SlotKind::Defend;
    p.learnLine(reg());
    CHECK(p.slotKinds[0] == SlotKind::Attack && holds(p, 0, "payload_drop"));

    // Nothing fits: the innate is no move to slot, another line's or a later stage's no use.
    Pet q = petOf("paypup");
    q.moves.grant("quick_jab");
    q.moves.grant("smish_hook");
    q.moves.grant("double_extortion");
    q.settleSlots(reg());
    CHECK(holds(q, 0, nullptr) && holds(q, 1, nullptr));
    Pet none;
    none.settleSlots(reg());
    CHECK(none.slotKinds[0] == SlotKind::Unset);
}

// --- Gate: STAT names the path the pet will take, a USB in the port included ---
void test_stat_path_reads_the_usb_port() {
    Game g{StartMode::Hatched, "malbear"};
    enterSlot(g, SubmenuId::Stat);
    CHECK(says(g, "GOOD", Pal::CALM));
    g.livePet().usb = {UsbDevice::Bad};
    CHECK(says(g, "BAD", Pal::WARN) && !says(g, "GOOD", Pal::CALM));
}

// --- Gate: an Ambig-USB makes the next divert certain, and is spent by one boundary ---
void test_ambig_usb_forces_the_divert_once() {
    // The same seed goes its own way without the USB and diverts with it.
    bool forced = false;
    for (uint32_t seed = 1; seed < 40 && !forced; ++seed) {
        uint32_t t = 0, u = 0;
        Game plain{StartMode::Hatched, "phishlet"};
        plain.seedRng(seed);
        evolveNow(plain, t);
        if (!is(plain.pet(), "clickbait")) continue;
        Game armed{StartMode::Hatched, "phishlet"};
        armed.seedRng(seed);
        armed.livePet().usb = {UsbDevice::Ambig};
        evolveNow(armed, u);
        CHECK(is(armed.pet(), "keyloggerhead"));
        forced = true;
        // The new line's kit, in slots typed afresh.
        CHECK(armed.petRecord().moves.owns("backdoor_breach"));
        CHECK(!armed.petRecord().moves.owns("smish_hook"));
        CHECK(armed.slotKind(2) == SlotKind::Attack);
    }
    CHECK(forced);
    uint32_t t = 0;
    Game g{StartMode::Hatched, "paypup"};         // nowhere to divert to: spent all the same
    g.livePet().usb = {UsbDevice::Ambig};
    evolveNow(g, t);
    CHECK(is(g.pet(), "barkmail") && g.petRecord().usb.empty());
    enterSlot(g, SubmenuId::Stat);                // only ever from rest
    g.forceEvolution();
    CHECK(g.nav() == Game::Nav::Submenu);
}

// --- Gate: evolving keeps what the pet learned, is told on return, and is saved at once ---
void test_evolution_keeps_the_kit_and_is_saved() {
    MemSaveStore store;
    Game g(StartMode::Hatched, "paypup", &store);
    uint32_t t = 0;
    g.livePet().moves.grant("packet_storm");
    g.livePet().moves.equip(0, "packet_storm");
    evolveNow(g, t);
    CHECK(holds(g.petRecord(), 0, "packet_storm"));
    CHECK(is(g.awayTally().evolved, "barkmail"));
    CHECK(is(Game(StartMode::Hatched, "paypup", &store).pet(), "barkmail"));

    // A Bad-USB sent it rogue, whatever its record says.
    Game rogue{StartMode::Hatched, "malbear"};
    rogue.livePet().usb = {UsbDevice::Bad};
    evolveNow(rogue, t);
    CHECK(is(rogue.pet(), "berserkernel") && earned(rogue, ach::kGoneRogue));
}

// --- Gate: what hatches is a whole new Process, on its own clock, told and saved ---
void test_hatching_starts_a_process() {
    MemSaveStore store;
    Game g(StartMode::FreshHatch, "paypup", &store);
    RecordingSound snd;
    g.setSoundOut(&snd);
    g.setSoundMode(SoundMode::All);
    pickFirstEggLine(g);
    uint32_t t = kBootHatchMs / 2;
    g.tick(t);
    g.model().setHunger(10);
    hatchNow(g, t);
    CHECK(g.petRecord().moves.equipped(1));                   // both slots are filled
    CHECK(g.pet()->stage == Stage::Process);
    CHECK(g.model().hunger() == PetModel{}.hunger());
    CHECK(g.evolveRemainMs() == kEvolveProcessToScriptMs);   // none of the egg's time counts
    CHECK(g.awayTally().hatched == g.pet());
    CHECK(snd.count(Sound::Hatch) == 1);
    CHECK(Game(StartMode::Hatched, "tadpoll", &store).pet()->stage == Stage::Process);
}

// --- Gate: a pet that comes back from a save or the rack has its slots settled ---
void test_returning_pets_settle_their_slots() {
    MemSaveStore store;
    {
        Game g(StartMode::Hatched, "paypup", &store);
        Pet& p = g.livePet();
        for (SlotKind& k : p.slotKinds) k = SlotKind::Unset;   // from before slot kinds
        p.moves.unequip(1);
        p.moves.equip(0, "aes_lockbox");
        g.tick(1000);
        g.tick(1000 + kSaveAutosaveMs);
    }
    const Game back(StartMode::Hatched, "tadpoll", &store);
    CHECK(holds(back.petRecord(), 0, "payload_drop") && holds(back.petRecord(), 1, "aes_lockbox"));

    Game g{StartMode::Hatched};
    g.stockRack("barkmail");                       // its record holds no slot kinds
    enterArchStoredPet(g, "barkmail");
    archConfirmAction(g);                          // Deploy
    CHECK(is(g.pet(), "barkmail"));
    CHECK(g.slotKind(0) == SlotKind::Attack && g.slotKind(2) == SlotKind::Defend);
}

// --- Gate: an egg can hatch any open species of its line, and every line has one open ---
void test_eggs_hatch_across_their_line() {
    std::vector<const CreatureDef*> met;
    for (uint32_t seed = 1; seed < 200; seed += 7) {
        Game g;
        pickFirstEggLine(g);
        g.seedRng(seed * 0x9E3779B9u);
        uint32_t t = 0;
        hatchNow(g, t);
        CHECK(std::strcmp(g.pet()->line, "ransomware") == 0);
        if (std::find(met.begin(), met.end(), g.pet()) == met.end()) met.push_back(g.pet());
    }
    int ransomware = 0;
    for (const CreatureDef* c : reg().allCreatures())
        ransomware += c->stage == Stage::Process && std::strcmp(c->line, "ransomware") == 0;
    CHECK(ransomware > 1 && static_cast<int>(met.size()) == ransomware);

    for (const EggLineDef* line : reg().allEggLines()) {
        bool open = false;
        for (const CreatureDef* c : reg().allCreatures())
            open = open || (c->stage == Stage::Process && !c->gatedBy &&
                            std::strcmp(c->line, line->id) == 0);
        CHECK(open);
    }
}

// --- Gate: each line's first egg spends its own briefing ---
void test_each_line_briefs_its_own_board() {
    const struct { const char* line; Tip tip; } kBriefs[] = {
        {"ransomware", Tip::HatchDecrypt}, {"phishing", Tip::HatchClutch},
        {"worm", Tip::HatchIsolation}, {"metamorphic", Tip::HatchChroma}};
    for (const auto& b : kBriefs) {
        Game g{StartMode::Hatched};
        const EggLineDef* line = reg().eggLine(b.line);
        if (line->gatedBy) g.unlockAchievement(line->gatedBy);
        enterArchNewEgg(g);
        // Its own line is the last on offer: ransomware alone, or it and the one unlocked.
        if (g.inLineSelect()) {
            tapA(g);
            tapB(g);
        }
        CHECK(is(g.pet(), line->eggCreatureId) && g.gameBriefOpen());
        for (const auto& other : kBriefs) CHECK(g.tipSeen(other.tip) == (other.tip == b.tip));
    }
}

// --- Gate: a Lockout and its expiry are written down, and each costs what it says ---
void test_lockout_costs_and_record() {
    MemSaveStore store;
    Game g(StartMode::Hatched, "paypup", &store);
    RecordingSound snd;
    g.setSoundOut(&snd);
    g.setSoundMode(SoundMode::All);
    uint32_t t = 0;
    g.livePet().armed.gear[kDeepWebZone].next.depthMultiplier = 2;
    starve(g, t);
    CHECK(g.nav() == Game::Nav::ModalLockout);
    CHECK(g.petRecord().armed.gear[kDeepWebZone].next.depthMultiplier == DepthArming{}.depthMultiplier);
    g.model().setHappiness(80);
    // One reminder, near the end.
    snd.cues.clear();
    g.tick(t += kLockoutDurationMs - kLockoutReminderMs);
    CHECK(snd.count(Sound::Lockout) == 1);
    const int happy = g.model().happiness();
    g.tick(t += kLockoutReminderMs);
    CHECK(g.nav() == Game::Nav::Idle);
    g.tick(t += kHeartbeatMs);
    CHECK(g.home().playingEmote() == Emote::Cross);
    CHECK(g.model().happiness() <= happy - kLockoutHappyPenalty);
    CHECK(logged(g, fmt("WENT HUNGRY, HAPPY -%d", kLockoutHappyPenalty).c_str()));
    g.tick(t += kSaveDebounceMs);                     // the cost is written down soon after
    CHECK(Game(StartMode::Hatched, "tadpoll", &store).model().careMistakes() ==
          kLockoutExpiryMistakes);
    // The next one reminds again.
    starve(g, t);
    snd.cues.clear();
    g.tick(t += kLockoutDurationMs - kLockoutReminderMs);
    CHECK(snd.count(Sound::Lockout) == 1);
}

// --- Gate: a Lockout survives being switched off, and is one error however often that is ---
void test_a_reboot_never_charges_a_hunger_twice() {
    MemSaveStore store;
    {
        Game g(StartMode::Hatched, "paypup", &store);
        uint32_t t = 0;
        g.tick(t += kHeartbeatMs);
        CHECK(g.saveNow());
        starve(g, t);
        CHECK(g.model().careMistakes() == 0 && g.saveSchedule().dirty());
        CHECK(g.saveNow());
    }
    for (int boot = 0; boot < 2; ++boot) {
        Game g(StartMode::Hatched, "paypup", &store);
        uint32_t t = 0;
        g.tick(t += kHeartbeatMs);
        CHECK(g.nav() == Game::Nav::ModalLockout);    // still hungry, with the window anew
        CHECK(g.petRecord().armed.lockout.leftMs(t) == kLockoutDurationMs);
        CHECK(g.model().careMistakes() == 0);
        CHECK(g.saveNow());
        if (boot == 0) continue;
        g.tick(t += kLockoutDurationMs);
        CHECK(g.model().careMistakes() == kLockoutExpiryMistakes);
        starve(g, t);                                 // and the next hunger is a new error
        g.tick(t += kLockoutDurationMs);
        CHECK(g.model().careMistakes() == 2 * kLockoutExpiryMistakes);
    }
}

// --- Gate: a full pet nobody touches lasts about 40 hours, one error to a missed Lockout ---
void test_a_pet_left_alone_fails_about_forty_hours_in() {
    Game g{StartMode::Hatched, "spamwhale"};          // grown, so no evolution waits on a press
    g.model().setHunger(100);
    constexpr uint32_t kMinute = 60u * 1000u, kHour = 60u * kMinute;
    uint32_t t = 0;
    int missed = 0;
    while (g.nav() != Game::Nav::ModalCSF && t < 60 * kHour) {
        const int errors = g.model().careMistakes();
        g.tick(t += kMinute);
        if (g.model().careMistakes() == errors) continue;
        CHECK(g.model().careMistakes() == errors + 1);
        ++missed;
    }
    CHECK(missed == kCareDying);
    CHECK(t > 39 * kHour && t < 42 * kHour);
}

// --- Gate: paying a Lockout off keeps what the pet ate, and is written down every time ---
void test_paying_off_a_lockout() {
    MemSaveStore store;
    Game g(StartMode::Hatched, "paypup", &store);
    g.liveOperator().bits = 5 * kLockoutBitsCost;
    uint32_t t = 0;
    for (int i = 0; i < 2; ++i) {                     // the second earns no achievement
        starve(g, t);
        g.model().setHunger(kLockoutRecoveryHunger + 30);
        tapA(g);                                      // Feed -> Pay Bits
        tapB(g);
        CHECK(!g.petRecord().armed.lockoutActive);
        CHECK(g.model().hunger() == kLockoutRecoveryHunger + 30);
        g.tick(t += kSaveDebounceMs);
        CHECK(Game(StartMode::Hatched, "tadpoll", &store).operatorRecord().bits ==
              g.operatorRecord().bits);
        while (g.nav() != Game::Nav::Idle) tapB(g);   // the achievement's banner
    }
}

// --- Gate: the death screen is the end: no reboot, wait or Lockout takes the pet back ---
void test_the_death_screen_is_final() {
    MemSaveStore store;
    Game g(StartMode::Hatched, "bruinforce", &store);
    uint32_t t = 0;
    starve(g, t);
    CHECK(g.nav() == Game::Nav::ModalLockout);
    // The Lockout was live when the pet died: its deadline passes with nothing to say.
    g.livePet().dying.elapsedMs = kCsfDyingGraceMs - 1000;
    g.model().setCareMistakes(kCareDying);
    g.tick(t += 1);
    g.tick(t += 1000);
    CHECK(g.nav() == Game::Nav::ModalCSF);
    g.tick(t += kLockoutDurationMs);
    CHECK(g.nav() == Game::Nav::ModalCSF);
    g.tick(t += kSaveAutosaveMs);
    CHECK(g.nav() == Game::Nav::ModalCSF);

    Game after(StartMode::Hatched, "paypup", &store);
    CHECK(is(after.pet(), "bruinforce") && after.recordCount() == 0);
    uint32_t u = 0;
    after.tick(u += kHeartbeatMs);
    after.tick(u += kHeartbeatMs);
    CHECK(after.nav() == Game::Nav::ModalCSF);
}

// --- Gate: a new egg starts with nothing of the last pet's still running ---
void test_a_new_egg_ends_every_run() {
    {
        Game g{StartMode::Hatched};
        g.startPlayedMaint(MaintKind::Defrag, ArcadeDifficulty::Easy);
        CHECK(g.maintRun());
        g.resetToHatch();
        CHECK(!g.maintRun());
    }
    {
        Game g{StartMode::Hatched, "phishlet"};
        markEveryStoryRead(g);
        for (bool& cleared : g.liveOperator().world.subCleared[0]) cleared = true;
        g.startExplore(0, kExplSubAreas - 1);
        setAutoProgress(g, false);
        enterSubmenuId(g, SubmenuId::Expl);
        tapA(g);
        tapB(g);                                      // AREA BOSS
        CHECK(g.gauntlet());
        g.resetToHatch();
        CHECK(!g.gauntlet());
    }
    {
        Game g{StartMode::Hatched, "bruinforce"};
        const uint8_t bssid[6] = {2, 0, 0, 0, 0, 7};
        queueAndReachWifiEvent(g, bssid, "SOME_LAN");
        CHECK(g.wifiEvent());
        g.resetToHatch();
        CHECK(!g.wifiEvent());
    }
}

// What an egg hatches into is its line's to say, and the save names only the egg. A pet that has
// hatched has no egg line to read.
void test_a_saved_egg_keeps_its_line() {
    for (const EggLineDef* line : reg().allEggLines()) {
        const Pet egg = petOf(line->eggCreatureId);
        CHECK(Pet::thawed(egg.stored(0), reg(), 0).line == line);
    }
    CHECK(Pet::thawed(petOf("paypup").stored(0), reg(), 0).line == nullptr);
}
