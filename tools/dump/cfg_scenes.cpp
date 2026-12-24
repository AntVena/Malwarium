#include "scenes.h"

#include <cstring>

#include "core/content/content_backgrounds.h"
#include "core/ui/cfg_screen.h"

namespace mal::dump {

namespace {

constexpr const char* kLocalManifest = "http://malwarium.local:8000/dist/manifest.json";

// What the platform tier pushes at boot: a stored network and a manifest source, so a
// screen shows its verdict rather than the missing-setup copy. Setting the address is what
// marks the source known, so the FROM host has something real to show.
void provisionUpdates(Game& game) {
    game.setNetProvisioned(true);
    game.setUpdateManifestUrl(kLocalManifest);
}

// Walks the settings to `target`'s row, down through the DEVICE / RADIO group when it lives
// in one, and opens it.
void openRow(Session& session, const CfgRow* rows, int n, CfgScreen target) {
    for (int i = 0; i < n && rows[i].target != target; ++i) session.tap(Button::A);
    session.press(Button::B);
}
void openTarget(Session& session, CfgScreen target) {
    const CfgScreen group = cfgParentGroup(target);
    const CfgRow* rows = nullptr;
    int n = cfgRows(rows);
    openRow(session, rows, n, group);
    if (group == target) return;
    n = cfgGroupRows(group, rows);
    openRow(session, rows, n, target);
}

// "row:<n>" walks a list's cursor down, so a row below the fold can be looked at.
void walkRows(Session& session) { session.tap(Button::A, session.num("row:")); }

// A Title unlocked, so a row isn't LOCKED. The first one auto-equips.
void unlockFirstTitle(Session& session) { session.game.unlockTitle(0); }

// "sleeping" is the notice the confirm becomes; the bare word is the question, which is the
// frame an operator actually has to read.
void sleepForTravel(Session& session) {
    if (session.on("sleeping")) session.game.requestTravelSleep();
}

// FORMAT SD. The bare word is the question over an unreadable card (why anyone is here);
// "sdcard" names one. "yes" moves onto the erase row, "blocked" runs an update job under it,
// and "busy"/"done"/"failed" are the faces after the yes, with the device tier's answer
// stood in for.
void blockFormat(Session& session) {
    if (!session.on("blocked")) return;
    provisionUpdates(session.game);
    session.game.requestUpdateCheck();
}
void answerFormat(Session& session) {
    const bool after = session.on("busy") || session.on("done") || session.on("failed");
    if (session.on("yes") || session.on("blocked") || after) session.tap(Button::A);
    if (after) session.press(Button::B);
    if (session.on("done")) {
        session.game.setSdStatus({true, 30436});
        session.game.finishSdFormat(true);
    }
    if (session.on("failed")) session.game.finishSdFormat(false);
}

// The radio toggles, and who has the radio: "all" turns every toggle on under a running
// update job, "idle" seeds nothing on air, and the bare word is an open AP.
void seedRadio(Session& session) {
    Game& game = session.game;
    if (session.on("idle")) return;
    game.setApEnabled(true);
    if (!session.on("all")) {
        game.setNetScanEnabled(true);
        game.setRadioOwner(RadioOwner::Ap);
        return;
    }
    game.setAuditMode(Game::AuditMode::ScanCapture);
    game.setLinkMode(LinkMode::On);
    provisionUpdates(game);
    game.requestUpdateCheck();          // the job that takes the radio
    game.setRadioOwner(RadioOwner::Update);
}

// The background picker is mostly LOCKED rows on a fresh save, which is the state it ships
// in and the one worth looking at. "earned" plays the grants instead (a species raised, an
// area cleared, a bracket taken, a ladder climbed), so the other half of the list can be
// seen without walking one.
void earnBackgrounds(Session& session) {
    if (!session.on("earned")) return;
    Game& game = session.game;
    game.markCreatureRaised("cuttlefork");                   // a swimmer's place
    game.markCreatureRaised("tadpoll");                      // the Phishing line's
    game.liveOperator().world.sectorCleared[0] = true;       // an area pays out itself
    ++game.liveOperator().tallies.tourneyWins;               // ...and the arena its first
    // ...and one from each of the four achievement families that pay out a place.
    for (const char* id : {"RECIPES_10", "RIG_ALL", "NETS_100", "STEPS_100K"})
        game.unlockAchievement(id);
    // "all" owns every row, so any place can be picked: the one way to see an area's or a
    // prize's place in the habitat without earning it.
    if (!session.on("all")) return;
    for (int a = 0; a < kAreaCount; ++a) game.liveOperator().world.sectorCleared[a] = true;
    for (const BackgroundDef& b : kBackgrounds)
        if (b.earnedById) game.unlockAchievement(b.earnedById);
}
void pickBackground(Session& session) {
    // Which is also how to see that the line under the header is the FOCUSED row's and not
    // a fixed caption.
    walkRows(session);
    // "use" applies the focused row and walks back out to the habitat, which is the only
    // place the choice can actually be looked at.
    if (session.on("use")) {
        session.tap(Button::B);
        session.tap(Button::C, 3);
    }
}

// PEDIA QR is reached by turning PEDIA AP on: A focuses ON and B applies it, which lands on
// the QR screen. "qr2" cycles to its second page, the 'Pedia URL.
void showPediaQr(Session& session) {
    session.tap(Button::A);
    session.press(Button::B);
    if (session.on("qr2")) session.tap(Button::A);
}

// UPDATES. "ready" seeds the setup; there is no consent to seed, since pressing CHECK NOW is
// what grants the connection. "found" is the verdict a check would have pushed.
void seedUpdates(Session& session) {
    if (session.on("ready")) provisionUpdates(session.game);
    if (!session.on("found") && !session.on("confirm") && !session.on("installing") &&
        !session.on("failed"))
        return;
    UpdateStatus found;
    found.state = UpdateState::Available;
    found.firmwareNewer = true;
    std::strcpy(found.firmwareVersion, "0.4.2");
    found.webNewer = true;
    std::strcpy(found.webVersion, "0.4.0");
    session.game.requestUpdateCheck();
    session.game.setUpdateStatus(found);
}
// "installing"/"failed": a job the device tier would be driving.
void showInstall(Session& session) {
    session.game.requestUpdateInstall(UpdateTarget::Firmware);
    InstallStatus in;
    in.target = UpdateTarget::Firmware;
    in.total = 1758361;
    if (session.on("failed")) {
        in.state = InstallState::Failed;
        in.fail = InstallFail::Corrupt;
        in.received = in.total;
    } else {
        in.state = InstallState::Downloading;
        in.received = 703344;
    }
    session.game.setInstallStatus(in);
}
void workUpdates(Session& session) {
    if (session.on("checking")) session.press(Button::B);
    // The step before the fetch giving up: the association a check raises for itself never
    // comes up, which this screen reports because nothing else asks for one.
    if (session.on("nojoin")) {
        session.press(Button::B);        // CHECK NOW
        NetStatus down;
        down.state = NetState::Failed;
        session.game.setNetStatus(down);
    }
    if (session.on("confirm")) {
        session.tap(Button::A);          // row 0 -> FIRMWARE
        session.press(Button::B);        // -> the yes/no confirm
        if (session.on("yes")) session.tap(Button::A);
    }
    if (session.on("installing") || session.on("failed")) showInstall(session);
    // The USB-flasher QR, which is the LAST row on the screen. Seeded on its own rather than
    // on top of "found": the flasher row needs only a known source, and the state worth
    // looking at is the one an operator reaches before any check has run.
    if (session.on("flashqr")) {
        session.game.setUpdateManifestUrl("https://antvena.github.io/Malwarium/manifest.json");
        session.tap(Button::A);          // CHECK NOW -> FLASH OVER USB
        session.press(Button::B);        // -> the code
    }
}

// FACTORY RESET is revealed by a B held on Sys Info.
void revealFactory(Session& session) {
    session.press(Button::B);
    session.run(1, kFactoryRevealMs + kHeartbeatMs);
}

// One settings screen: the word that asks for it, what is staged before it is opened, and
// what is pressed once it is up. The first word that is on wins.
struct CfgSceneRow {
    const char* word;
    CfgScreen target;
    void (*before)(Session&);
    void (*after)(Session&);
};
constexpr CfgSceneRow kCfgScenes[] = {
    {"sysinfo", CfgScreen::SysInfo, nullptr, nullptr},
    {"tag", CfgScreen::HackerTag, nullptr, nullptr},
    {"titles", CfgScreen::Titles, unlockFirstTitle, nullptr},
    {"device", CfgScreen::Device, nullptr, walkRows},
    {"travel", CfgScreen::Travel, nullptr, sleepForTravel},
    {"formatsd", CfgScreen::FormatSd, blockFormat, answerFormat},
    {"radio", CfgScreen::Radio, seedRadio, nullptr},
    {"uimode", CfgScreen::UiMode, nullptr, nullptr},
    {"brightness", CfgScreen::Brightness, nullptr, nullptr},
    {"theme", CfgScreen::Theme, nullptr, nullptr},
    {"background", CfgScreen::Background, earnBackgrounds, pickBackground},
    {"audit", CfgScreen::Audit, nullptr, nullptr},
    {"link", CfgScreen::Link, nullptr, nullptr},
    {"pediaap", CfgScreen::PediaAp, nullptr, nullptr},
    {"qr", CfgScreen::PediaAp, nullptr, showPediaQr},
    {"updates", CfgScreen::Update, seedUpdates, workUpdates},
    {"factory", CfgScreen::SysInfo, nullptr, revealFactory},
};

} // namespace

// The settings tree, or the screen under it that a second word names.
void cfgScene(Session& session) {
    session.enterSlot(SubmenuId::Cfg);
    for (const CfgSceneRow& row : kCfgScenes) {
        if (!session.on(row.word)) continue;
        if (row.before) row.before(session);
        openTarget(session, row.target);
        if (row.after) row.after(session);
        return;
    }
}

} // namespace mal::dump
