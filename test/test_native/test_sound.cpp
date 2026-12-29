#include "test_gates.h"

void test_sound_table_is_indexed() {
    CHECK(soundDef(Sound::None) == nullptr && soundDurationMs(Sound::None) == 0);
    CHECK(soundDef(Sound::Count) == nullptr);
    for (int i = 1; i < static_cast<int>(Sound::Count); ++i) {
        const Sound s = static_cast<Sound>(i);
        const SoundDef* d = soundDef(s);
        CHECK(d != nullptr);
        if (!d) continue;
        CHECK(d->id == s);
        CHECK(d->name && d->name[0]);
        CHECK(d->noteCount > 0);
        CHECK(soundDurationMs(s) > 0);
    }
    int alerts = 0;
    for (int i = 1; i < static_cast<int>(Sound::Count); ++i)
        alerts += soundTier(static_cast<Sound>(i)) == SoundTier::Alert;
    CHECK(alerts == 6);
    CHECK(soundTier(Sound::Lockout) == SoundTier::Alert);
    CHECK(soundTier(Sound::Failing) == SoundTier::Alert);
    CHECK(soundTier(Sound::PetLost) == SoundTier::Alert);
}

void test_sound_mode_filters_tiers() {
    CHECK(soundModeAllows(SoundMode::All, SoundTier::Ui));
    CHECK(soundModeAllows(SoundMode::All, SoundTier::Alert));
    CHECK(!soundModeAllows(SoundMode::AlertsOnly, SoundTier::Ui));
    CHECK(!soundModeAllows(SoundMode::AlertsOnly, SoundTier::Event));
    CHECK(soundModeAllows(SoundMode::AlertsOnly, SoundTier::Alert));
    CHECK(!soundModeAllows(SoundMode::Off, SoundTier::Alert));

    RecordingSound out;
    Game g{StartMode::Hatched};
    g.setSoundOut(&out);
    CHECK(g.settingsRecord().soundMode == SoundMode::Off);
    CHECK(g.settingsRecord().volume == kVolumeDefault);
    g.onButton(press(Button::A));
    g.playSound(Sound::Lockout);
    CHECK(out.cues.empty());
    g.onButton(lift(Button::A));

    g.setSoundMode(SoundMode::All);
    g.onButton(press(Button::A));
    CHECK(out.cues.size() == 1 && out.cues[0].sound == Sound::KeyNext);
    CHECK(out.cues[0].volumePercent == volumePercent(kVolumeDefault));
    g.onButton(lift(Button::A));
    CHECK(out.cues.size() == 1);

    g.setVolume(kVolumeLevels - 1);
    g.playSound(Sound::Achievement);
    CHECK(out.cues.back().sound == Sound::Achievement && out.cues.back().volumePercent == 100);
    g.setVolume(kVolumeLevels + 3);
    CHECK(g.settingsRecord().volume == kVolumeLevels - 1);

    g.setSoundMode(SoundMode::AlertsOnly);
    out.cues.clear();
    g.playSound(Sound::KeyNext);
    g.playSound(Sound::BattleWin);
    g.playSound(Sound::Lockout);
    CHECK(out.cues.size() == 1 && out.cues[0].sound == Sound::Lockout);

    g.setSoundMode(SoundMode::Off);
    out.cues.clear();
    g.playSound(Sound::Lockout);
    g.onButton(press(Button::B));
    CHECK(out.cues.empty());
    g.previewVolume(0);
    CHECK(out.cues.size() == 1 && out.cues[0].sound == Sound::Preview &&
          out.cues[0].volumePercent == volumePercent(0));
}

// Each button answers with its own tone, and the chord with a fourth.
void test_sound_each_button_has_its_tone() {
    const struct { ButtonEvent ev; Sound tone; } keys[] = {
        {press(Button::A), Sound::KeyNext},
        {press(Button::B), Sound::KeyAccept},
        {press(Button::C), Sound::KeyBack},
        {chordAC(), Sound::KeyChord},
    };
    for (const auto& k : keys) {
        Game g{StartMode::Hatched};
        RecordingSound snd;
        g.setSoundOut(&snd);
        g.setSoundMode(SoundMode::All);
        g.onButton(k.ev);
        for (const auto& other : keys) CHECK(snd.count(other.tone) == (other.tone == k.tone));
    }
}

void test_sound_lockout_alert_and_reminder() {
    RecordingSound out;
    Game g{StartMode::Hatched};
    g.setSoundOut(&out);
    g.setSoundMode(SoundMode::AlertsOnly);
    g.model().setHunger(0);
    uint32_t t = kHeartbeatMs;
    g.tick(t);
    CHECK(g.petRecord().armed.lockoutActive);
    CHECK(out.count(Sound::Lockout) == 1);
    while (t + kHeartbeatMs < kHeartbeatMs + kLockoutDurationMs - kLockoutReminderMs)
        g.tick(t += kHeartbeatMs);
    CHECK(out.count(Sound::Lockout) == 1);
    while (g.petRecord().armed.lockoutActive) g.tick(t += kHeartbeatMs);
    CHECK(out.count(Sound::Lockout) == 2);
    CHECK(out.cues.size() == 2);
}

void test_sound_failing_alert_repeats_then_pet_lost() {
    RecordingSound out;
    Game g{StartMode::Hatched};
    g.setSoundOut(&out);
    g.setSoundMode(SoundMode::AlertsOnly);
    g.model().setCareMistakes(kCareDying);
    uint32_t t = kHeartbeatMs;
    g.tick(t);
    CHECK(out.count(Sound::Failing) == 1);
    const uint32_t step = 1000;
    while (t < kHeartbeatMs + kFailingAlertEveryMs - step) {
        g.model().setHunger(100);
        g.tick(t += step);
    }
    CHECK(out.count(Sound::Failing) == 1);
    g.tick(t += 2 * step);
    CHECK(out.count(Sound::Failing) == 2);
    while (g.nav() != Game::Nav::ModalCSF && t < 2 * kCsfDyingGraceMs) {
        g.model().setHunger(100);
        g.tick(t += step);
    }
    CHECK(g.nav() == Game::Nav::ModalCSF);
    CHECK(out.count(Sound::Failing) ==
          static_cast<int>((kCsfDyingGraceMs - 1) / kFailingAlertEveryMs) + 1);
    CHECK(out.count(Sound::PetLost) == 1);
    CHECK(out.cues.back().sound == Sound::PetLost);
}

void test_sound_evolution_jingle() {
    RecordingSound out;
    Game g{StartMode::Hatched, "paypup"};
    g.setSoundOut(&out);
    g.setSoundMode(SoundMode::All);
    g.tick(1000 + kEvolveProcessToScriptMs);
    CHECK(g.nav() == Game::Nav::ModalEvolve);
    CHECK(out.count(Sound::Evolve) == 1);

    RecordingSound quiet;
    Game h{StartMode::Hatched, "paypup"};
    h.setSoundOut(&quiet);
    h.setSoundMode(SoundMode::AlertsOnly);
    h.tick(1000 + kEvolveProcessToScriptMs);
    CHECK(h.nav() == Game::Nav::ModalEvolve);
    CHECK(quiet.cues.empty());
}

void test_cfg_sound_and_volume_persist() {
    MemSaveStore store;
    {
        RecordingSound out;
        Game g{StartMode::Hatched, "paypup", &store};
        g.setSoundOut(&out);

        enterCfgTarget(g, CfgScreen::Sound);
        CHECK(g.cfgScreen() == CfgScreen::Sound);
        g.onButton(press(Button::A));
        g.onButton(press(Button::C));
        CHECK(g.settingsRecord().soundMode == SoundMode::Off);
        CHECK(g.cfgScreen() == CfgScreen::Device);
        g.onButton(press(Button::B));
        CHECK(g.cfgScreen() == CfgScreen::Sound);
        g.onButton(press(Button::A));
        g.onButton(press(Button::A));
        g.onButton(press(Button::B));
        CHECK(g.settingsRecord().soundMode == SoundMode::AlertsOnly);
        CHECK(g.cfgScreen() == CfgScreen::Device);

        out.cues.clear();
        g.onButton(press(Button::A));
        g.onButton(press(Button::B));
        CHECK(g.cfgScreen() == CfgScreen::Volume);
        CHECK(out.cues.empty());
        g.onButton(press(Button::A));
        CHECK(out.cues.size() == 1 && out.cues[0].sound == Sound::Preview);
        CHECK(out.cues[0].volumePercent == volumePercent(kVolumeDefault + 1));
        g.onButton(press(Button::B));
        CHECK(g.settingsRecord().volume == kVolumeDefault + 1);
        CHECK(g.cfgScreen() == CfgScreen::Device);

        Framebuffer fb(kActiveW, kActiveH);
        g.render(fb);
        CHECK(hasDarkInk(fb, 0, 0, kActiveW, kActiveH));
        g.tick(kAutoDefocusMs + 1 + kSaveAutosaveMs + kHeartbeatMs);
    }
    Game again{StartMode::Hatched, "paypup", &store};
    CHECK(again.settingsRecord().soundMode == SoundMode::AlertsOnly);
    CHECK(again.settingsRecord().volume == kVolumeDefault + 1);

    SaveData d;
    d.settings.soundMode = static_cast<uint8_t>(SoundMode::AlertsOnly);
    d.settings.volume = 4;
    SaveData back;
    CHECK(deserializeSave(serializeSave(d), back));
    CHECK(back.settings.soundMode == static_cast<uint8_t>(SoundMode::AlertsOnly));
    CHECK(back.settings.volume == 4);
    CHECK(SaveData{}.settings.soundMode == static_cast<uint8_t>(SoundMode::Off) &&
          SaveData{}.settings.volume == kVolumeDefault);
    MemSaveStore odd;
    {
        SaveData bad;
        bad.settings.soundMode = 9;
        bad.settings.volume = 200;
        odd.save(serializeSave(bad));
    }
    Game clamped{StartMode::Hatched, "paypup", &odd};
    CHECK(clamped.settingsRecord().soundMode == SoundMode::Off);
    CHECK(clamped.settingsRecord().volume == kVolumeLevels - 1);
}

// Every fight opens on a cue, each swing sounds by who it hurt, and the turn that ends
// it is the knockout alone: the jingle waits for the result to be dismissed.
void test_sound_combat_cues() {
    RecordingSound out;
    Game g{StartMode::Hatched, "paypup"};
    g.setSoundOut(&out);
    g.setSoundMode(SoundMode::All);
    enterSimBattle(g);
    CHECK(g.nav() == Game::Nav::Combat);
    CHECK(out.count(Sound::CombatStart) == 1);

    int swings = 0;
    for (int i = 0; i < 400 && g.combat().outcome() == Combat::Outcome::Ongoing; ++i) {
        g.onButton(press(Button::A));
        g.onButton(lift(Button::A));
        if (g.combat().outcome() == Combat::Outcome::Ongoing && g.combat().lastWasStrike())
            ++swings;
    }
    CHECK(g.combat().outcome() != Combat::Outcome::Ongoing);
    CHECK(swings > 0);
    CHECK(out.count(Sound::HitDealt) + out.count(Sound::HitTaken) +
          out.count(Sound::Blocked) >= swings);
    CHECK(out.count(Sound::Knockout) == 1);
    CHECK(out.cues.back().sound == Sound::Knockout);
    CHECK(out.count(Sound::BattleWin) + out.count(Sound::BattleLose) == 0);
    g.onButton(press(Button::B));
    CHECK(out.count(Sound::BattleWin) + out.count(Sound::BattleLose) == 1);

    // A practice fight's C quits outright, and that sounds as a retreat, not a KO.
    out.cues.clear();
    g.startDummyFight(Combat::Stakes::Safe);
    g.onButton(press(Button::C));
    CHECK(g.combat().outcome() == Combat::Outcome::Fled);
    CHECK(out.count(Sound::Fled) == 1 && out.count(Sound::Knockout) == 0);

    // The per-hit cues are Event tier: ALERTS ONLY keeps a fight silent.
    RecordingSound quiet;
    Game h{StartMode::Hatched, "paypup"};
    h.setSoundOut(&quiet);
    h.setSoundMode(SoundMode::AlertsOnly);
    h.startDummyFight(Combat::Stakes::Safe);
    while (h.combat().outcome() == Combat::Outcome::Ongoing) h.onButton(press(Button::A));
    CHECK(quiet.cues.empty());
}

// The cabinet sounds the start, every clean lock, and the cleared board; the till plays
// the high-score fanfare in place of the win jingle when the run set a record.
void test_sound_arcade_stacker_cues() {
    RecordingSound out;
    Game g{StartMode::Hatched};
    g.setSoundOut(&out);
    g.setSoundMode(SoundMode::All);
    const int row = arcadeGameIndexById("stacker");
    enterArcadeCabinet(g, row, ArcadeDifficulty::Medium);
    out.cues.clear();
    g.onButton(press(Button::B));                 // START
    CHECK(out.count(Sound::ArcadeStart) == 1);
    g.stepStacker();
    CHECK(out.count(Sound::Blocked) == 0);                    // a step that took no block
    CHECK(playStackerBoard(g, [&](int k) { return stackerHoldLine(g.stacker(), k); }));
    CHECK(g.stacker().won());
    CHECK(out.count(Sound::Probe) == 2);                      // the two ground locks
    CHECK(out.count(Sound::Point) == kStackerHoldLocks - 2);  // the rest, onto the walls
    CHECK(out.count(Sound::Miss) == 0);
    CHECK(out.count(Sound::Clear) == 1);
    g.onButton(press(Button::B));                 // park -> till
    CHECK(g.nav() == Game::Nav::ArcadeResult);
    CHECK(out.cues.back().sound == Sound::NewBest);
    CHECK(out.count(Sound::GameWin) == 0);

    // An overhang shaves the hand: such a lock is a miss, not a point.
    enterArcadeCabinet(g, row, ArcadeDifficulty::Medium);
    g.onButton(press(Button::B));
    out.cues.clear();
    CHECK(playStackerBoard(g, [](int k) { return k == 0 ? 0 : k == 1 ? 1 : -1; }));
    CHECK(out.count(Sound::Miss) >= 1);
    // An intruder taking a block sounds apart from the run ending: column 0's goes a
    // drop before column 4's reaches the floor.
    CHECK(out.count(Sound::Blocked) >= 1);
    CHECK(out.count(Sound::Crash) == 1);
}

// FRAGGER sounds each of its three outcomes apart: a fragment shot, a shot stopped by a
// file, and a file caught. The coin, because a catch is Bits arriving. A file landing
// away from the head is silent: nothing was earned.
void test_sound_fragger_catch_is_a_coin() {
    RecordingSound out;
    Game g{StartMode::Hatched};
    g.setSoundOut(&out);
    g.setSoundMode(SoundMode::All);
    g.model().setFragmentation(50);
    startPlayedMaint(g, MaintKind::Defrag, ArcadeGameKind::Fragger);
    out.cues.clear();
    const int lane = g.fragger().lane();
    g.fragger().place(kFraggerRows - 1, lane, Fragger::Cell::Fragment);
    g.onButton(press(Button::B));
    CHECK(out.count(Sound::Point) == 1);
    g.fragger().place(kFraggerRows - 1, lane, Fragger::Cell::File);
    g.onButton(press(Button::B));
    CHECK(out.count(Sound::Miss) == 1);
    g.stepFragger();                         // the file lands on the head
    CHECK(out.count(Sound::Coin) == 1);
    g.fragger().place(kFraggerRows - 1, lane == 0 ? 1 : 0, Fragger::Cell::File);
    g.stepFragger();                         // ...and one lands elsewhere
    CHECK(out.count(Sound::Coin) == 1);
}

// The worm's run ends on exactly one crash cue, however long the board then sits parked.
void test_sound_isolation_crash_once() {
    RecordingSound out;
    Game g{StartMode::Hatched};
    g.setSoundOut(&out);
    g.setSoundMode(SoundMode::All);
    enterArcadeCabinet(g, arcadeGameIndexById("isolation"), ArcadeDifficulty::Medium);
    g.onButton(press(Button::B));
    CHECK(g.nav() == Game::Nav::Isolation);
    uint32_t t = 0;
    for (int i = 0; i < 400 && g.isolation().running(); ++i) g.tick(t += 400);
    CHECK(!g.isolation().running());
    for (int i = 0; i < 10; ++i) g.tick(t += 400);
    CHECK(out.count(Sound::Crash) == 1);
    CHECK(out.count(Sound::Clear) == 0);
}

namespace {
int swingCues(const RecordingSound& out) {
    return out.count(Sound::HitDealt) + out.count(Sound::HitTaken) +
           out.count(Sound::Blocked) + out.count(Sound::Stunned);
}
}  // namespace

// A hands-off explore fight keeps its start and its knockout but plays no per-swing
// cues; with the walk's SOUND row off it plays no Event cue at all.
void test_sound_explore_fights_are_quiet() {
    RecordingSound out;
    Game g{StartMode::Hatched, "paypup"};
    g.setSoundOut(&out);
    g.setSoundMode(SoundMode::All);
    walkToEncounter(g);
    CHECK(g.nav() == Game::Nav::Combat && g.exploreWalk().active);
    CHECK(out.count(Sound::CombatStart) == 1);
    while (g.combat().outcome() == Combat::Outcome::Ongoing) g.onButton(press(Button::A));
    CHECK(swingCues(out) == 0);
    CHECK(out.count(Sound::Knockout) == 1);

    RecordingSound muted;
    Game m{StartMode::Hatched, "paypup"};
    m.setSoundOut(&muted);
    m.setSoundMode(SoundMode::All);
    m.setExploreSound(false);
    walkToEncounter(m);
    CHECK(m.nav() == Game::Nav::Combat && m.exploreWalk().active);
    muted.cues.clear();
    while (m.combat().outcome() == Combat::Outcome::Ongoing) m.onButton(press(Button::A));
    m.onButton(press(Button::B));                 // dismiss: the jingle is muted too
    for (const RecordingSound::Cue& c : muted.cues)
        CHECK(soundTier(c.sound) != SoundTier::Event);
    CHECK(!muted.cues.empty());                   // the keys still sound
    CHECK(m.exploreWalk().active && m.nav() != Game::Nav::Combat);
    m.playSound(Sound::LevelUp);                  // out of the fight, the walk is not muted
    CHECK(muted.count(Sound::LevelUp) == 1);

    // The switch is about the walk alone: a practice fight still sounds every swing.
    muted.cues.clear();
    m.startDummyFight(Combat::Stakes::Safe);
    while (m.combat().outcome() == Combat::Outcome::Ongoing) m.onButton(press(Button::A));
    CHECK(swingCues(muted) > 0 && muted.count(Sound::Knockout) == 1);
}

// The walk's A+C overlay carries the switch: B on SOUND flips it and leaves the overlay
// up showing the new state, and the choice survives a reboot.
void test_explore_control_sound_row_toggles_and_persists() {
    Game g{StartMode::Hatched, "paypup"};
    g.setSoundMode(SoundMode::All);
    enterWalk(g);
    CHECK(g.exploreWalk().active);
    g.onButton(chordAC());
    CHECK(g.nav() == Game::Nav::ExploreControl);
    for (int i = 0; i < static_cast<int>(ExploreControlRow::Sound); ++i)
        g.onButton(press(Button::A));
    CHECK(g.settingsRecord().exploreSound);
    g.onButton(press(Button::B));
    CHECK(!g.settingsRecord().exploreSound);
    CHECK(g.nav() == Game::Nav::ExploreControl);   // a mode, so the overlay stays up
    CHECK(g.exploreWalk().active);
    Framebuffer fb(kActiveW, kActiveH);
    g.render(fb);
    CHECK(hasDarkInk(fb, 0, 0, kActiveW, kActiveH));
    g.onButton(press(Button::B));
    CHECK(g.settingsRecord().exploreSound);
    tapC(g);
    CHECK(g.nav() == Game::Nav::Idle && g.exploreWalk().active);

    SaveData d;
    CHECK(d.settings.exploreSound == 1);                   // pre-v71 blobs read as ON
    d.settings.exploreSound = 0;
    SaveData back;
    CHECK(deserializeSave(serializeSave(d), back) && back.settings.exploreSound == 0);
    MemSaveStore store;
    store.save(serializeSave(d));
    Game again{StartMode::Hatched, "paypup", &store};
    CHECK(!again.settingsRecord().exploreSound);
}

// A practice fight started mid-walk is still a practice fight: it is not one of the walk's
// hands-off fights, so it sounds every swing and does not count toward the walk.
void test_sound_practice_during_walk_is_not_an_explore_fight() {
    RecordingSound out;
    Game g{StartMode::Hatched, "paypup"};
    g.setSoundOut(&out);
    g.setSoundMode(SoundMode::All);
    walkToEncounter(g);
    while (g.combat().outcome() == Combat::Outcome::Ongoing) g.onButton(press(Button::A));
    g.onButton(press(Button::B));
    for (int i = 0; i < 8 && g.nav() != Game::Nav::Idle; ++i) g.onButton(press(Button::B));
    CHECK(g.exploreWalk().active);
    const int streak = g.exploreWalk().streak;
    tapC(g);
    enterSimBattle(g);
    CHECK(g.nav() == Game::Nav::Combat);
    out.cues.clear();
    while (g.combat().outcome() == Combat::Outcome::Ongoing) g.onButton(press(Button::A));
    CHECK(swingCues(out) > 0);
    g.onButton(press(Button::B));
    CHECK(g.exploreWalk().streak == streak);
    CHECK(g.nav() != Game::Nav::Idle);            // back to the LOADOUT hub, not the walk
}
