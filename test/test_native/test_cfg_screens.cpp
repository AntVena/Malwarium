// test_cfg_screens.cpp: native gates for what the settings screens say: which choice is in
// force, which is focused, which is locked, and the readings beside the rows
// (core/ui/cfg_screen.h, core/ui/cfg_pickers.h). Each is looked for in the drawn frame.
#include <functional>

#include "test_gates.h"

#include "core/content/content_backgrounds.h"
#include "core/content/content_themes.h"
#include "core/ui/expl_rows.h"

namespace {

constexpr int kChoiceX = 24;   // where a picker's choices start

// The first line at or below `fromY` that `words` start on at column `x`, or -1. A word
// further along a line does not count.
int lineAt(const Framebuffer& fb, const std::string& words, Pal ink, int x = kChoiceX,
           int fromY = 0) {
    Framebuffer strip = fb;
    strip.fillRect(0, 0, kActiveW, fromY, palColor(Pal::PAPER));
    const int end = x + textWidth(words.c_str());
    strip.fillRect(0, 0, x, kActiveH, palColor(Pal::PAPER));
    strip.fillRect(end, 0, kActiveW - end, kActiveH, palColor(Pal::PAPER));
    int y = -1;
    finds(strip, words.c_str(), palColor(ink), nullptr, &y);
    return y;
}

bool onPlate(const Framebuffer& fb, int y) { return fb.get(5, y) == palColor(Pal::TRACK); }

// One choice of a picker: its name in the ink of its standing, the word for that beside it,
// and the plate behind it only while it is focused.
void checkChoice(const Framebuffer& fb, const std::string& name, const char* tag, Pal ink,
                 bool focused, int x = kChoiceX) {
    const int y = lineAt(fb, name, ink, x);
    CHECK(y >= 0);
    for (const char* t : {"ACTIVE", "LOCKED"}) {
        const int tagX = kActiveW - kMargin - textWidth(t);
        CHECK((lineAt(fb, t, ink, tagX, y) == y) == (std::string(t) == tag));
    }
    CHECK(onPlate(fb, y) == focused);
}

}  // namespace

// Every "choose one" page tags the choice in force, and that one alone, wherever the cursor is.
void test_cfg_pickers_tag_the_choice_in_force() {
    struct Picker {
        std::vector<const char*> names;
        std::function<void(Framebuffer&, int pick, int current)> draw;
    };
    const Picker pickers[] = {
        {{"ICONS+LABEL", "ICONS ONLY", "TEXT ONLY"},
         [](Framebuffer& fb, int p, int c) {
             drawUiModeToggle(fb, p, static_cast<UiMode>(c));
         }},
        {{"ALL", "ALERTS ONLY", "OFF"},
         [](Framebuffer& fb, int p, int c) { drawSoundMode(fb, p, static_cast<SoundMode>(c)); }},
        {{"OFF", "ON"},
         [](Framebuffer& fb, int p, int c) { drawApToggle(fb, p, static_cast<OnOff>(c)); }},
        {{"OFF", "SCAN", "SCAN + CAPTURE"}, drawAuditMode},
        {{"OFF", "RESPONSIVE", "ON"},
         [](Framebuffer& fb, int p, int c) { drawLinkMode(fb, p, c, LinkNotes{}); }},
    };
    for (const Picker& p : pickers) {
        const int n = static_cast<int>(p.names.size());
        for (int pick = 0; pick < n; ++pick)
            for (int current = 0; current < n; ++current) {
                const Framebuffer fb = drawn([&](Framebuffer& f) { p.draw(f, pick, current); });
                for (int i = 0; i < n; ++i)
                    checkChoice(fb, p.names[i], i == current ? "ACTIVE" : "",
                                i == current ? Pal::ACCENT : Pal::INK, i == pick);
            }
    }
}

// SOUND's line says what the focused mode lets through, not what the applied one does.
void test_cfg_sound_explains_the_focused_mode() {
    const char* const what[] = {"CLICKS, JINGLES, ALERTS.", "LOCKOUT + FAILING ONLY.",
                                "SILENT. NO ALERTS EITHER."};
    for (int i = 0; i < kSoundModeCount; ++i) {
        const Framebuffer fb =
            drawn([&](Framebuffer& f) { drawSoundMode(f, i, SoundMode::All); });
        CHECK(finds(fb, what[i], palColor(Pal::INK_DIM)));
    }
}

// The two radio pages that spend the operator's privacy or somebody else's say so.
void test_cfg_radio_pages_carry_their_warning() {
    const Framebuffer audit = drawn([](Framebuffer& f) { drawAuditMode(f, 0, 0); });
    CHECK(finds(audit, "PASSIVE / AUTHORIZED USE.", palColor(Pal::WARN)));
    const Framebuffer link = drawn([](Framebuffer& f) { drawLinkMode(f, 0, 0, LinkNotes{}); });
    CHECK(finds(link, "ON AIR, IT BROADCASTS", palColor(Pal::WARN)));
    CHECK(finds(link, "YOUR TAG, PET AND CREW.", palColor(Pal::WARN)));
    CHECK(!finds(link, "SCAN OFF: MEETS ON PEERS", palColor(Pal::WARN)));
}

// LINK's last row is the network RESPONSIVE guards: its name, or the ask to pick one.
void test_cfg_link_names_the_home_network() {
    LinkNotes notes;
    Framebuffer fb = drawn([&](Framebuffer& f) { drawLinkMode(f, kLinkHomeRow, 0, notes); });
    CHECK(beside(fb, "HOME NET", Pal::INK, "PICK ONE", Pal::WARN));
    CHECK(onPlate(fb, lineAt(fb, "HOME NET", Pal::INK)));

    notes.homeNet = "ATTIC";
    notes.peersOnly = true;
    fb = drawn([&](Framebuffer& f) { drawLinkMode(f, 0, 0, notes); });
    CHECK(beside(fb, "HOME NET", Pal::INK, "ATTIC", Pal::INK_DIM));
    CHECK(!onPlate(fb, lineAt(fb, "HOME NET", Pal::INK)));
    CHECK(finds(fb, "SCAN OFF: MEETS ON PEERS", palColor(Pal::WARN)));

    // A long name keeps to its side of the row, and moves only while the row is being read.
    notes.homeNet = "THE ATTIC ACROSS THE UPPER HALL";
    const auto at = [&](int pick, int beat) {
        notes.beat = beat;
        return drawn([&](Framebuffer& f) { drawLinkMode(f, pick, 0, notes); });
    };
    bool moved = false;
    for (int beat = 1; beat < 40; ++beat) {
        moved |= !sameFrame(at(kLinkHomeRow, 0), at(kLinkHomeRow, beat));
        CHECK(sameFrame(at(0, 0), at(0, beat)));
        CHECK(finds(at(kLinkHomeRow, beat), "HOME NET", palColor(Pal::INK)));
    }
    CHECK(moved);
}

// THEME draws each set in its own colours, locked or not, and strikes a locked one through.
void test_cfg_theme_rows_show_their_own_colours() {
    const uint32_t owned = 0b101;             // rows 0 and 2; row 1 is locked
    const Framebuffer fb =
        drawn([&](Framebuffer& f) { drawThemePicker(f, 1, 0, owned); });
    checkChoice(fb, kThemes[0].name, "ACTIVE", Pal::ACCENT, false, 22);
    checkChoice(fb, kThemes[1].name, "LOCKED", Pal::INK_DIM, true, 22);
    checkChoice(fb, kThemes[2].name, "", Pal::INK, false, 22);
    CHECK(finds(fb, kThemes[1].earnedBy, palColor(Pal::INK_DIM)));

    for (int r = 0; r < 3; ++r) {
        const Pal ink = r == 0 ? Pal::ACCENT : r == 1 ? Pal::INK_DIM : Pal::INK;
        const int y = lineAt(fb, kThemes[r].name, ink, 22) + 12;     // the plate's top
        const int theme = palThemeByName(kThemes[r].palette);
        CHECK(fb.get(23, y + 1) == palColorIn(theme, Pal::PAPER));
        const Pal swatches[] = {Pal::INK, Pal::ACCENT, Pal::CALM, Pal::WARN, Pal::HOT};
        for (int i = 0; i < 5; ++i)
            CHECK(fb.get(26 + i * 10, y + 2) == palColorIn(theme, swatches[i]));
        CHECK((fb.get(22, y + 4) == palColor(Pal::INK_DIM)) == (r == 1));
    }
    // A set from a cache names the cache.
    const Framebuffer won = drawn([&](Framebuffer& f) { drawThemePicker(f, 2, 0, owned); });
    CHECK(finds(won, kThemes[2].earnedBy, palColor(Pal::INK_DIM)));
}

// BACKGROUND: AUTO is always there, an unearned place reads LOCKED, and the line under the
// header is the focused row's own.
void test_cfg_background_rows_say_what_is_owned() {
    const uint32_t owned = 0b010;             // the table's second place, on the list's third row
    Framebuffer fb = drawn([&](Framebuffer& f) { drawBackgrounds(f, 1, owned, 0, 0); });
    checkChoice(fb, "AUTO", "ACTIVE", Pal::ACCENT, false);
    checkChoice(fb, kBackgrounds[0].name, "LOCKED", Pal::INK_DIM, true);
    checkChoice(fb, kBackgrounds[1].name, "", Pal::INK, false);
    CHECK(finds(fb, kBackgrounds[0].earnedBy, palColor(Pal::INK_DIM)));

    fb = drawn([&](Framebuffer& f) { drawBackgrounds(f, 0, owned, 2, 0); });
    checkChoice(fb, "AUTO", "", Pal::INK, true);
    checkChoice(fb, kBackgrounds[1].name, "ACTIVE", Pal::ACCENT, false);
    CHECK(finds(fb, "MATCHES YOUR PET", palColor(Pal::INK_DIM)));

    // The last place in the table is reachable, and still says how it is earned.
    fb = drawn([&](Framebuffer& f) { drawBackgrounds(f, kBackgroundCount, ~0u, 0, 0); });
    CHECK(finds(fb, kBackgrounds[kBackgroundCount - 1].earnedBy, palColor(Pal::INK_DIM)));
    checkChoice(fb, kBackgrounds[kBackgroundCount - 1].name, "", Pal::INK, true);
}

// TITLE: NONE is a choice like any other, and an area not yet cleared keeps its Title locked.
void test_cfg_title_rows_say_what_is_earned() {
    Framebuffer fb = drawn([](Framebuffer& f) { drawTitles(f, -1, 0b10, 1, 0); });
    checkChoice(fb, "NONE", "", Pal::INK, true);
    checkChoice(fb, sectorTitle(2), "LOCKED", Pal::INK_DIM, false);
    checkChoice(fb, sectorTitle(1), "ACTIVE", Pal::ACCENT, false);
    fb = drawn([](Framebuffer& f) { drawTitles(f, 1, 0b10, -1, 0); });
    checkChoice(fb, "NONE", "ACTIVE", Pal::ACCENT, false);
    checkChoice(fb, sectorTitle(1), "", Pal::INK, true);
}

// BRIGHTNESS and VOLUME fill the steps up to the one being offered, underline the one in
// force, and say the offer as a number.
void test_cfg_level_pickers_show_the_offer_and_the_setting() {
    constexpr int kLevels = kBrightnessLevels, kPick = 2, kCurrent = 0;
    static_assert(kPick < kLevels - 1, "a step above the offer has to exist");
    const Framebuffer fb =
        drawn([](Framebuffer& f) { drawBrightness(f, kPick, kCurrent); });
    CHECK(finds(fb, fmt("%d%%", brightnessPercent(kPick)).c_str(), palColor(Pal::INK)));
    const int x0 = (kActiveW - (kLevels * 20 + (kLevels - 1) * 6)) / 2;
    for (int i = 0; i < kLevels; ++i) {
        const int x = x0 + i * 26 + 10;
        CHECK(fb.get(x, 129) == palColor(i < kPick    ? Pal::INK_DIM
                                         : i == kPick ? Pal::ACCENT
                                                      : Pal::TRACK));
        CHECK((fb.get(x, 134) == palColor(Pal::INK)) == (i == kCurrent));
    }
    const Framebuffer vol = drawn([](Framebuffer& f) { drawVolume(f, 1, 1); });
    CHECK(finds(vol, fmt("%d%%", volumePercent(1)).c_str(), palColor(Pal::INK)));
}

// The settings list previews the three rows that have something to say at a glance.
void test_cfg_list_previews_its_values() {
    const CfgRows rows = cfgRows();
    const auto page = [&](CfgScreen at) {
        return drawn([&](Framebuffer& f) {
            drawCfgList(f, rows.indexOf(at), "ACE", "NONE", RadioOwner::Ap, 0);
        });
    };
    const auto label = [&](CfgScreen s) { return rows[rows.indexOf(s)].label; };
    const auto reads = [&](CfgScreen s, const char* value) {
        return beside(page(s), label(s), Pal::INK, value, Pal::INK_DIM);
    };
    CHECK(reads(CfgScreen::HackerTag, "ACE"));
    CHECK(reads(CfgScreen::Titles, "NONE"));
    CHECK(reads(CfgScreen::Radio, "PEDIA AP"));
}

// Each DEVICE row previews its own setting, and the switch among them says SWITCH.
void test_cfg_device_rows_preview_their_own_setting() {
    CfgDeviceView v;
    v.uiMode = UiMode::TextOnly;
    v.brightness = 1;
    v.soundMode = SoundMode::AlertsOnly;
    v.volume = 2;
    v.theme = "AMBER";
    v.background = "REEF";
    v.careAlerts = true;
    CHECK(brightnessPercent(v.brightness) != volumePercent(v.volume));
    const CfgRows rows = cfgGroupRows(CfgScreen::Device);
    const std::pair<CfgScreen, std::string> want[] = {
        {CfgScreen::UiMode, "TEXT ONLY"},
        {CfgScreen::Brightness, fmt("%d%%", brightnessPercent(v.brightness))},
        {CfgScreen::Sound, "ALERTS ONLY"},
        {CfgScreen::Volume, fmt("%d%%", volumePercent(v.volume))},
        {CfgScreen::Theme, "AMBER"},
        {CfgScreen::Background, "REEF"},
        {CfgScreen::CareAlerts, "ON"},
    };
    for (const auto& [target, value] : want) {
        v.cursor = rows.indexOf(target);
        CHECK(v.cursor >= 0);
        const Framebuffer fb = drawn([&](Framebuffer& f) { drawCfgDevice(f, v); });
        CHECK(beside(fb, rows[v.cursor].label, Pal::INK, value, Pal::INK_DIM));
        CHECK(hints(fb, target == CfgScreen::CareAlerts ? "A NEXT  B SWITCH  C BACK"
                                                        : "A NEXT  B OPEN  C BACK",
                    Pal::INK));
    }
    v.careAlerts = false;
    v.cursor = rows.indexOf(CfgScreen::CareAlerts);
    const Framebuffer fb = drawn([&](Framebuffer& f) { drawCfgDevice(f, v); });
    CHECK(beside(fb, rows[v.cursor].label, Pal::INK, "OFF", Pal::INK_DIM));
}

namespace {

constexpr int kRadioMarkX = 18, kRadioOnX = 32;

enum class RadioLook { Off, Waiting, OnAir };

// A RADIO row's three channels: where its label starts, its mark, and the value beside it.
void checkRadioRow(const Framebuffer& fb, const char* label, const char* value, RadioLook look) {
    const bool on = look != RadioLook::Off;
    const int y = lineAt(fb, label, Pal::INK, on ? kRadioOnX : kRadioMarkX);
    CHECK(y >= 0);
    CHECK(onRow(fb, value, on ? Pal::INK : Pal::INK_DIM, y));
    if (!on) return;
    const Rgb565 mark = palColor(look == RadioLook::OnAir ? Pal::ACCENT : Pal::INK);
    CHECK(fb.get(kRadioMarkX, y + 3) == mark);                                  // the rim
    CHECK((fb.get(kRadioMarkX + 3, y + 3) == mark) == (look == RadioLook::OnAir));  // the middle
}

}  // namespace

// RADIO marks the row the arbiter put on the air, and only that one, among those switched on.
void test_cfg_radio_marks_who_is_on_the_air() {
    CfgRadioView v;
    v.cursor = 1;
    v.apOn = true;
    v.link = LinkMode::Responsive;
    v.audit = AuditMode::ScanCapture;
    const auto look = [](bool live) { return live ? RadioLook::OnAir : RadioLook::Waiting; };
    for (RadioOwner owner : {RadioOwner::Ap, RadioOwner::Link, RadioOwner::Scan,
                             RadioOwner::Capture, RadioOwner::None}) {
        v.owner = owner;
        const Framebuffer fb = drawn([&](Framebuffer& f) { drawCfgRadio(f, v); });
        const bool idle = owner == RadioOwner::None;
        CHECK(finds(fb, fmt("ON AIR: %s", idle ? "NOBODY" : radioOwnerName(owner)).c_str(),
                    palColor(idle ? Pal::INK_DIM : Pal::ACCENT)));
        checkRadioRow(fb, "PEDIA AP", "ON", look(owner == RadioOwner::Ap));
        checkRadioRow(fb, "LINK", "RESPONSIVE", look(owner == RadioOwner::Link));
        checkRadioRow(fb, "AUDIT", "SCAN+CAP",
                      look(owner == RadioOwner::Scan || owner == RadioOwner::Capture));
        CHECK(lineAt(fb, "UPDATE", Pal::INK, kRadioOnX) < 0);
    }
}

// A RADIO row that is off stands outside the group, and each rung of a ladder has its name.
void test_cfg_radio_rows_name_their_setting() {
    CfgRadioView v;
    Framebuffer fb = drawn([&](Framebuffer& f) { drawCfgRadio(f, v); });
    for (const char* label : {"PEDIA AP", "LINK", "AUDIT"})
        checkRadioRow(fb, label, "OFF", RadioLook::Off);

    v.link = LinkMode::On;
    v.audit = AuditMode::Scan;
    fb = drawn([&](Framebuffer& f) { drawCfgRadio(f, v); });
    checkRadioRow(fb, "PEDIA AP", "OFF", RadioLook::Off);
    checkRadioRow(fb, "LINK", "ON", RadioLook::Waiting);
    checkRadioRow(fb, "AUDIT", "SCAN", RadioLook::Waiting);
}

// An update job outranks all three, so it takes a row above them for as long as it runs.
void test_cfg_radio_puts_a_running_update_on_top() {
    CfgRadioView v;
    v.apOn = true;
    v.updateLive = true;
    for (RadioOwner owner : {RadioOwner::Update, RadioOwner::None}) {
        v.owner = owner;
        const Framebuffer fb = drawn([&](Framebuffer& f) { drawCfgRadio(f, v); });
        checkRadioRow(fb, "UPDATE", "RUNNING",
                      owner == RadioOwner::Update ? RadioLook::OnAir : RadioLook::Waiting);
        checkRadioRow(fb, "PEDIA AP", "ON", RadioLook::Waiting);
        CHECK(lineAt(fb, "UPDATE", Pal::INK, kRadioOnX) <
              lineAt(fb, "PEDIA AP", Pal::INK, kRadioOnX));
    }
}

namespace {

Framebuffer sysInfo(const SysInfoView& v) {
    return drawn([&](Framebuffer& f) { drawSysInfo(f, v); });
}

bool sysReads(const SysInfoView& v, const char* key, const std::string& value,
              Pal ink = Pal::INK) {
    const Framebuffer fb = sysInfo(v);
    return onRow(fb, value, ink, lineAt(fb, key, Pal::INK_DIM, kMargin));
}

}  // namespace

// SYSTEM INFO's lines each carry their own reading.
void test_sysinfo_lines_read_back_the_device() {
    SysInfoView v;
    v.owner = RadioOwner::Link;
    v.uptimeMs = (12 * 60 + 5) * 1000 + 900;
    v.fwVersion = "9.8.7";
    v.uiMode = UiMode::IconsOnly;
    v.rankTitle = "R7 LURKER";
    v.networksSeen = 41;
    v.equippedTitle = "NONE";
    v.handshakesSeen = 6;
    CHECK(sysReads(v, "RADIO", "LINK"));
    CHECK(sysReads(v, "UP", "12:05"));
    CHECK(sysReads(v, "FW", "9.8.7"));
    CHECK(sysReads(v, "UI", "ICONS ONLY"));
    CHECK(sysReads(v, "RANK", "R7 LURKER"));
    CHECK(sysReads(v, "NETS", "41"));
    CHECK(sysReads(v, "TITLE", "NONE"));
    // Handshakes are only counted out loud while the device is set to take them.
    CHECK(lineAt(sysInfo(v), "SHAKES", Pal::INK_DIM, kMargin) < 0);
    v.captureEnabled = true;
    CHECK(sysReads(v, "SHAKES", "6"));
    v.owner = RadioOwner::None;
    CHECK(sysReads(v, "RADIO", "IDLE", Pal::INK_DIM));
}

// SD and BATT say what they were told, and say so when they were told nothing.
void test_sysinfo_card_and_battery_readings() {
    SysInfoView v;
    CHECK(sysReads(v, "SD", "ABSENT", Pal::INK_DIM));
    v.sd = {true, 0};
    CHECK(sysReads(v, "SD", "OK"));                         // mounted, size unknown
    v.sd = {true, 30000};
    CHECK(sysReads(v, "SD", "30000MB"));

    CHECK(sysReads(v, "BATT", "-", Pal::INK_DIM));
    v.power = {false, false, 80};
    CHECK(sysReads(v, "BATT", "-", Pal::INK_DIM));          // no monitor to believe
    v.power = {true, false, -1};
    CHECK(sysReads(v, "BATT", "-", Pal::INK_DIM));          // a monitor with no reading yet
    v.power = {true, false, kBatteryLowPct + 1};
    CHECK(sysReads(v, "BATT", fmt("%d%%", kBatteryLowPct + 1)));
    v.power = {true, false, kBatteryLowPct};
    CHECK(sysReads(v, "BATT", fmt("%d%%", kBatteryLowPct), Pal::HOT));
    v.power = {true, true, kBatteryLowPct};
    CHECK(sysReads(v, "BATT", fmt("CHG %d%%", kBatteryLowPct)));
}

// A rank whose title outgrows its line stops at the margin rather than the panel's edge.
void test_sysinfo_long_value_stops_at_the_margin() {
    SysInfoView v;
    v.rankTitle = "R1234 HHHHHHHHHHHHHHHHHHHHHHHHHHHHHHHH";
    const Framebuffer fb = sysInfo(v);
    const int y = lineAt(fb, "RANK", Pal::INK_DIM, kMargin);
    CHECK(y >= 0);
    for (int x = kActiveW - kMargin; x < kActiveW; ++x)
        for (int j = 0; j < kFontH; ++j) CHECK(fb.get(x, y + j) == palColor(Pal::PAPER));
}

// A question that costs something starts from a visible NO, and a dark device's way back is
// said before it goes dark and as it does.
void test_travel_screens_say_how_to_wake() {
    for (int pick : {0, 1}) {
        const Framebuffer fb = drawn([&](Framebuffer& f) { drawTravelConfirm(f, pick); });
        CHECK(finds(fb, "WAKE: HOLD B+C TOGETHER", palColor(Pal::ACCENT)));
        CHECK(onPlate(fb, lineAt(fb, "NO", Pal::INK)) == (pick == 0));
        CHECK(onPlate(fb, lineAt(fb, "YES, SLEEP", Pal::WARN)) == (pick == 1));
    }
    const Framebuffer off =
        drawn([](Framebuffer& f) { drawTravelStatus(f, TravelSleepState::Requested); });
    CHECK(titled(off, "TRAVEL MODE"));
    CHECK(finds(off, "GOING TO SLEEP...", palColor(Pal::INK)));
    CHECK(finds(off, "HOLD B+C TOGETHER", palColor(Pal::ACCENT)));
    CHECK(finds(off, "TO WAKE ME UP.", palColor(Pal::ACCENT)));
    const Framebuffer awake =
        drawn([](Framebuffer& f) { drawTravelStatus(f, TravelSleepState::NotSaved); });
    CHECK(titled(awake, "TRAVEL MODE"));
    CHECK(finds(awake, "STILL AWAKE - YOUR", palColor(Pal::WARN)));
    CHECK(finds(awake, "PROGRESS DID NOT SAVE.", palColor(Pal::WARN)));
    CHECK(finds(awake, "TRY AGAIN IN A MINUTE.", palColor(Pal::INK_DIM)));
    CHECK(hints(awake, "ANY BUTTON", Pal::INK));
}

// FORMAT SD names the card it would erase, and strikes its yes through while an update is
// writing to it.
void test_format_sd_names_the_card_and_what_blocks_it() {
    const SdStatus card{true, 30000};
    Framebuffer fb =
        drawn([&](Framebuffer& f) { drawSdFormatConfirm(f, 0, card, SdCardUse::Free); });
    CHECK(finds(fb, "CARD: 30000MB", palColor(Pal::INK)));
    CHECK(finds(fb, "YES, ERASE IT", palColor(Pal::WARN)));
    CHECK(!finds(fb, "WAIT: AN UPDATE IS RUNNING", palColor(Pal::ACCENT)));
    fb = drawn([](Framebuffer& f) { drawSdFormatConfirm(f, 0, SdStatus{}, SdCardUse::Free); });
    CHECK(finds(fb, "CARD: NOT READABLE YET", palColor(Pal::INK)));

    fb = drawn([&](Framebuffer& f) { drawSdFormatConfirm(f, 0, card, SdCardUse::Busy); });
    CHECK(finds(fb, "WAIT: AN UPDATE IS RUNNING", palColor(Pal::ACCENT)));
    CHECK(!finds(fb, "YES, ERASE IT", palColor(Pal::WARN)));
    // The strike is one unbroken line through where the words stand.
    const int y = lineAt(fb, "NO", Pal::INK) + 20 + 3;
    for (int x = kChoiceX; x < kChoiceX + textWidth("YES, ERASE IT"); ++x)
        CHECK(fb.get(x, y) == palColor(Pal::INK_DIM));
}

// FORMAT SD's three endings. While it works no button does anything, so none is offered.
void test_format_sd_reports_how_it_went() {
    const SdStatus card{true, 30000};
    const auto face = [&](SdFormatState s) {
        return drawn([&](Framebuffer& f) { drawSdFormatStatus(f, s, card); });
    };
    const Framebuffer working = face(SdFormatState::Working);
    CHECK(finds(working, "FORMATTING...", palColor(Pal::INK)));
    CHECK(!hints(working, "ANY BUTTON", Pal::INK));
    const Framebuffer done = face(SdFormatState::Done);
    CHECK(finds(done, "OK - 30000MB READY", palColor(Pal::INK)));
    CHECK(hints(done, "ANY BUTTON", Pal::INK));
    const Framebuffer failed = face(SdFormatState::Failed);
    CHECK(finds(failed, "FAILED - CARD NOT", palColor(Pal::WARN)));
    CHECK(finds(failed, "FORMATTED.", palColor(Pal::WARN)));
    CHECK(finds(failed, "IS A CARD IN THE SLOT?", palColor(Pal::INK_DIM)));
    CHECK(finds(failed, "RESEAT IT AND TRY AGAIN.", palColor(Pal::INK_DIM)));
    CHECK(hints(failed, "ANY BUTTON", Pal::INK));
}

// The tag editor lights the cell A would change, and names what B does there.
void test_hackertag_editor_lights_the_cell_in_hand() {
    const int cell = 17, x0 = (kActiveW - ((kHackerTagMax + 1) * 16 + kHackerTagMax)) / 2;
    std::string tag(kHackerTagMax, '_');
    tag[0] = 'Q';
    for (int caret = 0; caret <= kHackerTagMax; ++caret) {
        const Framebuffer fb =
            drawn([&](Framebuffer& f) { drawHackerTag(f, tag.c_str(), caret); });
        for (int i = 0; i <= kHackerTagMax; ++i)
            CHECK((fb.get(x0 + i * cell, 70) == palColor(Pal::ACCENT)) == (i == caret));
        CHECK(lineAt(fb, tag, Pal::INK, kMargin) >= 0);             // the whole tag, below
        CHECK(hints(fb, caret == kHackerTagMax ? "A CYCLE  B SAVE  C DELETE"
                                               : "A CYCLE  B NEXT  C DELETE",
                    Pal::INK));
    }
}

// FACTORY RESET names the scope it is on, lists that scope's losses, and fills as B is held.
void test_factory_reset_says_which_scope_it_is_on() {
    for (int scope : {0, 1}) {
        const Framebuffer fb =
            drawn([&](Framebuffer& f) { drawFactoryReset(f, scope, 0.5f); });
        CHECK(finds(fb, scope == 0 ? "SCOPE: RESET PET" : "SCOPE: WIPE EVERYTHING",
                    palColor(Pal::INK)));
        for (int i = 0; i < kFactoryResetLineCount; ++i)
            CHECK(finds(fb, factoryResetLine(scope, i), palColor(i == 0 ? Pal::INK
                                                                       : Pal::INK_DIM)));
        CHECK(fb.get(kMargin + 4, 170) == palColor(Pal::HOT));
        CHECK(fb.get(kActiveW - kMargin - 4, 170) != palColor(Pal::HOT));
    }
}
