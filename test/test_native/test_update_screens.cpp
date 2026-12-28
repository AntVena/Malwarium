// test_update_screens.cpp: native gates for what UPDATES and the QR pages say: what is
// installed and from where, why a check can't run, what an install would replace, and whether
// the codes can be scanned (core/ui/update_screen.h, core/ui/qr_screen.h).
//
// One slice of the native suite; see test_gates.h for the shared fixtures and
// test_main.cpp for the roster that runs these.
#include "test_gates.h"

#include "core/render/qrcodegen.h"

namespace {

// A device that can check: a network, a host to ask, and something installed.
UpdateCheckView readyView() {
    UpdateCheckView v;
    v.ready = v.provisioned = v.sourceKnown = true;
    v.firmwareVersion = "0.4.1";
    v.manifestUrl = "https://box.local/dist/manifest.json";
    return v;
}

Framebuffer checkFace(const UpdateStatus& s, const UpdateCheckView& v,
                      const NetStatus& net = NetStatus{}) {
    return drawn([&](Framebuffer& f) { drawUpdateCheck(f, s, net, v); });
}

UpdateStatus status(UpdateState state) {
    UpdateStatus s;
    s.state = state;
    return s;
}

UpdateStatus bothNewer() {
    UpdateStatus s = status(UpdateState::Available);
    s.offer(UpdateTarget::Firmware, "0.4.2");
    s.offer(UpdateTarget::Web, "0.9.9");
    return s;
}

std::string hostOf(const char* url, size_t cap = 24) {
    std::vector<char> out(cap);
    updateHost(url, out.data(), cap);
    return out.data();
}

// Whether the page carries `payload` as a code a scanner reads: every module of it, dark on
// light, inside its light border.
bool scansAs(const Framebuffer& fb, const char* payload) {
    constexpr int kVer = 10, kRoom = 124, kTop = 28, kQuiet = 4;
    uint8_t qr[qrcodegen_BUFFER_LEN_FOR_VERSION(kVer)], tmp[sizeof(qr)];
    if (!qrcodegen_encodeText(payload, tmp, qr, qrcodegen_Ecc_MEDIUM, qrcodegen_VERSION_MIN,
                              kVer, qrcodegen_Mask_AUTO, true))
        return false;
    const int n = qrcodegen_getSize(qr), total = n + 2 * kQuiet, scale = kRoom / total;
    const int left = (kActiveW - total * scale) / 2;
    for (int y = -kQuiet; y < n + kQuiet; ++y)
        for (int x = -kQuiet; x < n + kQuiet; ++x) {
            const bool dark = qrcodegen_getModule(qr, x, y);      // false outside the code
            const float lum = luminance(fb.get(left + (x + kQuiet) * scale + scale / 2,
                                               kTop + (y + kQuiet) * scale + scale / 2));
            if (dark ? lum > 0.3f : lum < 0.6f) return false;
        }
    return true;
}

}  // namespace

// The host is the part of the address before its path, and says when it was cut.
void test_update_host_is_the_part_that_names_the_server() {
    CHECK(hostOf("https://box.local:8000/dist/manifest.json") == "box.local:8000");
    CHECK(hostOf("https://box.local") == "box.local");
    CHECK(hostOf("box.local/manifest.json") == "box.local");
    CHECK(hostOf("") == "NOT SET");
    CHECK(hostOf(nullptr) == "NOT SET");
    CHECK(hostOf("https://box.local/manifest.json", 8) == "box....");
    CHECK(hostOf("https://box.local/manifest.json", 10) == "box.local");    // just fits
}

// The installed version is never cut; the host gives way, and a port goes whole or not at all.
void test_updates_says_what_is_installed_and_from_where() {
    UpdateCheckView v = readyView();
    v.manifestUrl = "http://box.local:8000/manifest.json";
    Framebuffer fb = checkFace(status(UpdateState::Idle), v);
    CHECK(beside(fb, "0.4.1", Pal::INK, "box.local:8000", Pal::INK));

    v.firmwareVersion = "0.118.107-dev";
    fb = checkFace(status(UpdateState::Idle), v);
    CHECK(beside(fb, "0.118.107-dev", Pal::INK, "box.local", Pal::INK));
    CHECK(!finds(fb, ":", palColor(Pal::INK)));

    // A name too long even without its port is cut from its tail, clear of the version.
    v.manifestUrl = "http://workbench-server.local/manifest.json";
    fb = checkFace(status(UpdateState::Idle), v);
    int y = -1;
    CHECK(finds(fb, "0.118.107-dev", palColor(Pal::INK), nullptr, &y));
    CHECK(onRow(fb, "workben", Pal::INK, y));

    v.manifestUrl = "";
    v.sourceKnown = v.ready = false;
    CHECK(finds(checkFace(status(UpdateState::Idle), v), "NOT SET", palColor(Pal::INK_DIM)));
}

// Each row names what it would install and the version it would bring; a row that can do
// nothing yet is dim, its cursor with it.
void test_updates_rows_name_what_they_would_do() {
    UpdateCheckView v = readyView();
    Framebuffer fb = checkFace(bothNewer(), v);
    CHECK(beside(fb, "FIRMWARE", Pal::INK, "0.4.2", Pal::ACCENT));
    CHECK(beside(fb, "PEDIA SITE", Pal::INK, "0.9.9", Pal::ACCENT));
    CHECK(finds(fb, "CHECK NOW", palColor(Pal::INK)));
    CHECK(finds(fb, "FLASH OVER USB", palColor(Pal::INK)));

    fb = checkFace(status(UpdateState::Checking), v);
    CHECK(finds(fb, "CHECKING...", palColor(Pal::INK_DIM)));
    CHECK(!finds(fb, "CHECK NOW", palColor(Pal::INK)));

    const auto cursorLit = [](const Framebuffer& page, const char* label, Pal ink) {
        int y = -1;
        CHECK(finds(page, label, palColor(ink), nullptr, &y));
        bool lit = false;
        for (int x = 8; x < 20; ++x) lit |= page.get(x, y + 3) == palColor(Pal::ACCENT);
        return lit;
    };
    CHECK(cursorLit(checkFace(status(UpdateState::Idle), v), "CHECK NOW", Pal::INK));
    v.ready = v.provisioned = false;
    CHECK(!cursorLit(checkFace(status(UpdateState::Idle), v), "CHECK NOW", Pal::INK_DIM));
    // The cable needs no network, only a host to name.
    v.row = 1;
    CHECK(cursorLit(checkFace(status(UpdateState::Idle), v), "FLASH OVER USB", Pal::INK));
    v.sourceKnown = false;
    CHECK(!cursorLit(checkFace(status(UpdateState::Idle), v), "FLASH OVER USB", Pal::INK_DIM));
}

// A check that can't run says which piece of setup is missing.
void test_updates_says_why_a_check_cannot_run() {
    UpdateCheckView v = readyView();
    v.ready = v.provisioned = false;
    Framebuffer fb = checkFace(status(UpdateState::Idle), v);
    CHECK(finds(fb, "NO NETWORK SAVED:", palColor(Pal::WARN)));
    v.provisioned = true;
    v.sourceKnown = false;
    fb = checkFace(status(UpdateState::Idle), v);
    CHECK(finds(fb, "NO UPDATE SOURCE SET:", palColor(Pal::WARN)));
    CHECK(finds(fb, "THIS BUILD HAS NOWHERE", palColor(Pal::WARN)));
    CHECK(finds(fb, "TO LOOK.", palColor(Pal::WARN)));
    CHECK(!finds(fb, "NO NETWORK SAVED:", palColor(Pal::WARN)));
}

// Every stage of a check reports itself in words, and its failure gives the reason.
void test_updates_verdict_names_each_stage() {
    const UpdateCheckView v = readyView();
    const auto says = [&](const UpdateStatus& s, const char* words, Pal ink,
                          const NetStatus& net = NetStatus{}) {
        return finds(checkFace(s, v, net), words, palColor(ink));
    };
    CHECK(says(status(UpdateState::Idle), "NOT CHECKED YET.", Pal::INK_DIM));
    CHECK(says(status(UpdateState::UpToDate), "UP TO DATE.", Pal::ACCENT));
    CHECK(says(bothNewer(), "UPDATE READY.", Pal::ACCENT));

    NetStatus net;
    net.state = NetState::Connecting;
    CHECK(says(status(UpdateState::Checking), "JOINING YOUR NETWORK...", Pal::WARN, net));
    net.state = NetState::Online;
    std::strcpy(net.ip, "10.0.0.7");
    CHECK(says(status(UpdateState::Checking), "FETCHING THE LIST...", Pal::WARN, net));
    CHECK(says(status(UpdateState::Checking), "10.0.0.7", Pal::INK_DIM, net));

    UpdateStatus failed = status(UpdateState::Failed);
    failed.fail = UpdateFail::NoAnswer;
    CHECK(says(failed, "CHECK FAILED:", Pal::WARN));
    CHECK(says(failed, updateFailText(UpdateFail::NoAnswer), Pal::WARN));
    CHECK(!says(failed, "CHECK SETUP FROM PEDIA AP", Pal::WARN));
    failed.fail = UpdateFail::NoNetwork;
    CHECK(says(failed, "CHECK SETUP FROM PEDIA AP", Pal::WARN));
}

// With a full list the verdict drops below the last row instead of landing on it, and the
// promise under it still stands.
void test_updates_verdict_stays_clear_of_the_rows() {
    const Framebuffer fb = checkFace(bothNewer(), readyView());
    int lastRow = -1, verdict = -1, promise = -1;
    CHECK(finds(fb, "FLASH OVER USB", palColor(Pal::INK), nullptr, &lastRow));
    CHECK(finds(fb, "UPDATE READY.", palColor(Pal::ACCENT), nullptr, &verdict));
    CHECK(finds(fb, "ASKING YOU FIRST.", palColor(Pal::INK_DIM), nullptr, &promise));
    CHECK(verdict > lastRow + 2 * kFontH);
    CHECK(promise > verdict + kFontH);
}

// The confirm says what goes, what comes, and what it costs, per artifact.
void test_update_confirm_names_the_swap() {
    const auto face = [](UpdateTarget t, const char* from) {
        return drawn([&](Framebuffer& f) { drawUpdateConfirm(f, t, from, "0.4.2", 0); });
    };
    Framebuffer fb = face(UpdateTarget::Firmware, "0.4.1");
    CHECK(finds(fb, "FIRMWARE", palColor(Pal::INK)));
    CHECK(beside(fb, "NOW", Pal::INK_DIM, "0.4.1", Pal::INK));
    CHECK(beside(fb, "NEW", Pal::INK_DIM, "0.4.2", Pal::ACCENT));
    CHECK(finds(fb, "THEN RESTARTS.", palColor(Pal::INK_DIM)));
    CHECK(finds(fb, "YOUR PET IS NOT TOUCHED.", palColor(Pal::INK_DIM)));

    // A card with no 'Pedia on it yet has nothing to replace.
    fb = face(UpdateTarget::Web, "");
    CHECK(finds(fb, "PEDIA SITE", palColor(Pal::INK)));
    CHECK(beside(fb, "NOW", Pal::INK_DIM, "NONE FOUND", Pal::INK));
    CHECK(finds(fb, "SD CARD. NEEDS A CARD.", palColor(Pal::INK_DIM)));
}

namespace {

Framebuffer installFace(const InstallStatus& in, NetState net = NetState::Online) {
    NetStatus n;
    n.state = net;
    return drawn([&](Framebuffer& f) { drawUpdateProgress(f, in, n); });
}

InstallStatus installing(InstallState state, UpdateTarget target = UpdateTarget::Firmware) {
    InstallStatus in;
    in.state = state;
    in.target = target;
    return in;
}

}  // namespace

// An install names its artifact, its phase, and what the operator may do meanwhile.
void test_install_names_each_phase() {
    CHECK(finds(installFace(installing(InstallState::Downloading)), "FIRMWARE",
                palColor(Pal::INK)));
    CHECK(finds(installFace(installing(InstallState::Downloading, UpdateTarget::Web)),
                "PEDIA SITE", palColor(Pal::INK)));

    CHECK(finds(installFace(installing(InstallState::Downloading), NetState::Connecting),
                "JOINING YOUR NETWORK...", palColor(Pal::INK)));
    const std::pair<InstallState, const char*> phases[] = {
        {InstallState::Downloading, "DOWNLOADING..."},
        {InstallState::Verifying, "CHECKING IT ARRIVED WHOLE"},
        {InstallState::Installing, "WRITING..."},
    };
    for (const auto& [state, words] : phases) {
        const Framebuffer fb = installFace(installing(state));
        CHECK(finds(fb, words, palColor(Pal::INK)));
        CHECK(finds(fb, "KEEP THE DEVICE POWERED.", palColor(Pal::WARN)));
        CHECK(finds(fb, "IT KEEPS GOING.", palColor(Pal::INK_DIM)));
    }
}

// How an install ended, and that a failed one left the device as it was.
void test_install_says_how_it_ended() {
    InstallStatus in = installing(InstallState::Failed);
    in.fail = InstallFail::NoRoom;
    Framebuffer fb = installFace(in);
    CHECK(finds(fb, "STOPPED.", palColor(Pal::WARN)));
    CHECK(finds(fb, installFailText(InstallFail::NoRoom), palColor(Pal::WARN)));
    CHECK(finds(fb, "NOTHING WAS CHANGED.", palColor(Pal::INK_DIM)));

    in = installing(InstallState::Done, UpdateTarget::Web);
    fb = installFace(in);
    CHECK(finds(fb, "DONE.", palColor(Pal::ACCENT)));
    CHECK(finds(fb, "THE SITE IS UP TO DATE.", palColor(Pal::ACCENT)));
    in.restartNeeded = true;
    CHECK(finds(installFace(in), "RESTARTING...", palColor(Pal::ACCENT)));
}

// Progress is a bar and a count, and a host that sends more than it promised fills neither
// past the end.
void test_install_progress_is_a_bar_and_a_count() {
    InstallStatus in = installing(InstallState::Downloading);
    const auto barEnd = [](const Framebuffer& fb) {
        int end = 0;
        for (int x = 0; x < kActiveW; ++x)
            if (fb.get(x, 77) == palColor(Pal::ACCENT)) end = x + 1;
        return end;
    };
    CHECK(barEnd(installFace(in)) == 0);                       // no size known yet, no bar
    in.total = 200 * 1024;
    in.received = 50 * 1024;
    Framebuffer fb = installFace(in);
    CHECK(finds(fb, "50K OF 200K", palColor(Pal::INK_DIM)));
    CHECK(std::abs(barEnd(fb) - (kMargin + (kActiveW - 2 * kMargin) / 4)) <= 1);
    in.received = 400 * 1024;
    fb = installFace(in);
    CHECK(finds(fb, "200K OF 200K", palColor(Pal::INK_DIM)));
    CHECK(barEnd(fb) == kActiveW - kMargin - 1);
}

// Each QR page carries its own address, dark on light whichever way round the theme draws.
void test_qr_pages_scan_in_every_theme() {
    const int worn = palThemeIndex();
    for (int t = 0; t < kPalThemeCount; ++t) {
        setPalTheme(t);
        const auto page = [](int p, HomeNetwork home) {
            return drawn([&](Framebuffer& f) { drawPediaQr(f, p, home); });
        };
        CHECK(scansAs(page(0, HomeNetwork::Unsaved), "WIFI:S:Malwarium;T:nopass;;"));
        CHECK(scansAs(page(1, HomeNetwork::Unsaved), "http://192.168.4.1/setup"));
        CHECK(scansAs(page(2, HomeNetwork::Unsaved), "http://192.168.4.1/pedia"));
        CHECK(scansAs(page(1, HomeNetwork::Saved), "http://192.168.4.1/pedia"));
        CHECK(scansAs(drawn([](Framebuffer& f) {
                          drawUpdateQr(f, "https://box.local/dist/manifest.json");
                      }),
                      "https://box.local/dist/flash/"));
    }
    setPalTheme(worn);
}

// The words round a code: which step this is, and what the scanner can't tell anyone.
void test_qr_pages_say_what_the_code_is_for() {
    const Framebuffer setup =
        drawn([](Framebuffer& f) { drawPediaQr(f, 1, HomeNetwork::Unsaved); });
    CHECK(finds(setup, "SCAN TO SET UP INTERNET", palColor(Pal::INK)));
    CHECK(hints(setup, "2/3  A NEXT  C EXIT", Pal::INK));
    const Framebuffer pedia =
        drawn([](Framebuffer& f) { drawPediaQr(f, 1, HomeNetwork::Saved); });
    CHECK(finds(pedia, "SCAN TO OPEN PEDIA", palColor(Pal::INK)));
    CHECK(hints(pedia, "2/2  A NEXT  C EXIT", Pal::INK));

    const Framebuffer flash = drawn(
        [](Framebuffer& f) { drawUpdateQr(f, "https://box.local/manifest.json"); });
    CHECK(finds(flash, "OPEN IN CHROME ON A PC", palColor(Pal::INK)));
    CHECK(finds(flash, "HOLD A WHILE PLUGGING IN", palColor(Pal::INK)));
    const Framebuffer none = drawn([](Framebuffer& f) { drawUpdateQr(f, ""); });
    CHECK(finds(none, "NO UPDATE SOURCE SET:", palColor(Pal::WARN)));
}
