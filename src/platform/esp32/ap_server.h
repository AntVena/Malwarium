// ap_server.h: the device's own Wi-Fi network, serving the web 'Pedia at http://192.168.4.1. The
// bundle is read off the SD card (web/README.md) on every request, so a new one needs no reboot;
// with no card there is the built-in landing page.
// RADIO: a RadioArbiter owner, over everything but a connect request (net_sta.h), since the player
// asked for it. A SoftAP and promiscuous capture cannot coexist.
// SETUP PORTAL: also where the operator's home network is stored, because a passphrase cannot be
// typed on three buttons. The page is built in (core/app/device_pages.h): setup must work with no
// card.
// Storing does NOT connect. The phone submitting the form is on THIS network, and joining another
// tears it down, so the association is a later act (net_sta.h). Scanning is compatible: WIFI_AP_STA
// sweeps while the AP keeps serving.
// Compiled by AP_ENABLED; the setup half needs STA_ENABLED too.
#pragma once

#include <cstdint>
#include <cstdio>

#include "config.h"
#include "core/app/device_pages.h"
#include "core/app/game.h"
#include "core/app/pedia_requests.h"
#include "core/app/pedia_state.h"
#include "core/net/sweep_clock.h"
#include "core/content/defs.h"
#include "platform/esp32/net_credentials.h"
#include "platform/esp32/update_source.h"

#if AP_ENABLED
#  include <DNSServer.h>
#  include <WiFi.h>
#  include <WebServer.h>
#endif

namespace mal {

class ApServer {
public:
    // The RadioArbiter decides when this may run (service) or must stand down (ensureDown).
    void begin(Game* game) { game_ = game; }

    // The CFG toggle.
    bool wants() const {
#if AP_ENABLED
        return game_ && game_->settingsRecord().ap;
#else
        return false;
#endif
    }

    // One step, ASSUMING the arbiter has granted the radio. Never blocks.
    void service(uint32_t nowMs) {
#if AP_ENABLED
        if (!game_) return;
        if (!up_) {
            WiFi.mode(WIFI_AP);
            // nullptr is an open network; WPA2 needs 8 characters.
            const char* pw = (AP_PASSWORD[0] != '\0') ? AP_PASSWORD : nullptr;
            WiFi.softAP(AP_SSID, pw, AP_CHANNEL);
            const IPAddress ip = WiFi.softAPIP();
            // ROUTES ARE REGISTERED ONCE, EVER. WebServer::on() appends to a list only its
            // destructor frees, and stop() leaves it alone, so registering per bring-up leaked
            // about 1.9KB each time.
            if (!routesRegistered_) {
                server_.on("/", HTTP_GET, [this]() { handleStaticOrFallback("/"); });
                // What the QR and the CFG screen give. The site is one page, so this is no file on
                // the card.
                server_.on("/pedia", HTTP_GET, [this]() { handleStaticOrFallback("/pedia"); });
                server_.on("/pedia_state.json", HTTP_GET, [this]() { handlePediaStateJson(); });
                server_.on("/api/tag", HTTP_POST, [this]() { handleApiTag(); });
#if UPDATE_ENABLED
                server_.on("/api/update-source", HTTP_POST,
                           [this]() { handleUpdateSourcePost(); });
#endif
                server_.on("/api/achievement/DEVTOOLS_INTRUDER", HTTP_POST,
                           [this]() { handleDevToolsAchievement(); });
#if STA_ENABLED
                server_.on("/setup", HTTP_GET, [this]() { handleSetupPage(); });
                server_.on("/api/networks", HTTP_GET, [this]() { handleNetworkList(); });
                server_.on("/api/wifi", HTTP_POST, [this]() { handleWifiPost(); });
                // Captive-portal probes: each OS wants its own tiny answer, and reads anything else
                // as a portal in the way. See handleProbe.
                server_.on("/generate_204", HTTP_GET, [this]() { handleProbe(204, "", ""); });
                server_.on("/gen_204", HTTP_GET, [this]() { handleProbe(204, "", ""); });
                server_.on("/hotspot-detect.html", HTTP_GET, [this]() {
                    handleProbe(200, "text/html",
                                "<HTML><HEAD><TITLE>Success</TITLE></HEAD>"
                                "<BODY>Success</BODY></HTML>");
                });
                server_.on("/ncsi.txt", HTTP_GET,
                           [this]() { handleProbe(200, "text/plain", "Microsoft NCSI"); });
                server_.on("/connecttest.txt", HTTP_GET,
                           [this]() { handleProbe(200, "text/plain", "Microsoft Connect Test"); });
#endif
                server_.onNotFound([this]() { handleStaticOrFallback(server_.uri().c_str()); });
                routesRegistered_ = true;
            }
            server_.begin();
#if STA_ENABLED
            // Every name resolves here, so whatever a phone probes, the portal fires.
            dns_.setErrorReplyCode(DNSReplyCode::NoError);
            dns_.start(53, "*", ip);
#endif
            up_ = true;
            Serial.printf("[ap] up ssid=%s ip=%s %s free=%u largest=%u\n", AP_SSID,
                          ip.toString().c_str(), pw ? "wpa2" : "open",
                          (unsigned)ESP.getFreeHeap(), (unsigned)ESP.getMaxAllocHeap());
            lastClientMs_ = nowMs;   // grace window: never time out before anyone can join
        }
        // An AP with nobody on it burns battery for no one (AP_IDLE_TIMEOUT_MS). Clearing the
        // opt-in keeps the CFG line honest.
        if (WiFi.softAPgetStationNum() > 0) lastClientMs_ = nowMs;
        else if (AP_IDLE_TIMEOUT_MS > 0 &&
                 nowMs - lastClientMs_ >= static_cast<uint32_t>(AP_IDLE_TIMEOUT_MS)) {
            Serial.println("[ap] idle timeout (no station) -> AP off");
            game_->setApEnabled(false);
        }
#if STA_ENABLED
        dns_.processNextRequest();
#endif
        server_.handleClient();
#else
        (void)nowMs;
#endif
    }

    // Idempotent; safe to call every loop.
    void ensureDown() {
#if AP_ENABLED
        if (up_) {
#if STA_ENABLED
            dns_.stop();
            // Or its results, and a mode, are held into the next owner.
            if (sweep_.running()) { WiFi.scanDelete(); sweep_.cancel(); }
#endif
            server_.stop();
            WiFi.softAPdisconnect(true);
            WiFi.mode(WIFI_OFF);
            up_ = false;
            lastClientMs_ = 0;   // a re-raise starts its grace window fresh
            Serial.printf("[ap] down free=%u largest=%u\n",
                          (unsigned)ESP.getFreeHeap(), (unsigned)ESP.getMaxAllocHeap());
        }
#endif
    }

    bool up() const {
#if AP_ENABLED
        return up_;
#else
        return false;
#endif
    }

private:
#if AP_ENABLED
    // In small chunks, with no RAM cache. A missing index falls back to the built-in page; any
    // other missing file is a 404.
    void handleStaticOrFallback(const char* uri) {
        const std::string file = bundleFile(uri);
        FILE* f = nullptr;
        if (!file.empty() && game_->deviceStatus().sdStatus().present)
            f = std::fopen(("/sdcard/web/" + file).c_str(), "rb");
        if (!f) {
            if (file == kPediaIndex) { handleRoot(); return; }
            server_.send(404, "text/plain", "not found");
            return;
        }

        std::fseek(f, 0, SEEK_END);
        const long size = std::ftell(f);
        std::fseek(f, 0, SEEK_SET);

        server_.setContentLength(size > 0 ? static_cast<size_t>(size) : 0);
        // A bundle update replaces files under the same names, so a phone asks again rather
        // than showing the pages it kept.
        server_.sendHeader("Cache-Control", "no-cache");
        server_.send(200, bundleMimeType(file), "");
        char buf[1024];
        size_t n;
        while ((n = std::fread(buf, 1, sizeof(buf), f)) > 0)
            server_.sendContent(buf, n);
        std::fclose(f);
    }

    // GET /pedia_state.json: built from the live Game each time (core/app/pedia_state.h). app.js
    // prefers it over its fixture.
    void handlePediaStateJson() {
        const std::string json = buildPediaStateJson(*game_);
        server_.send(200, "application/json", json.c_str());
    }

    // POST /api/tag {"tag":"NEWTAG"}.
    void handleApiTag() {
        const std::string tag = jsonStringField(server_.arg("plain").c_str(), "tag");
        if (!game_->setHackerTag(tag.c_str())) {
            server_.send(400, "text/plain", "letters, numbers and _ only");
            return;
        }
        server_.send(200, "text/plain", "ok");
    }

#if UPDATE_ENABLED
    // POST /api/update-source (form-encoded: url): point this device at another manifest.
    // It is the RECOVERY PATH: the built-in address only changes through the mechanism it points
    // at, so a device whose publish host moved could never be told. An empty url clears the
    // override, so a bad paste is undone from the same field.
    void handleUpdateSourcePost() {
        const String url = server_.arg("url");
        if (url.length() == 0) {
            source_.clear();
        } else if (const char* problem = updateUrlProblem(url.c_str())) {
            server_.send(400, "text/plain", problem);
            return;
        } else if (!source_.store(url.c_str())) {
            server_.send(500, "text/plain", "could not save");
            return;
        }
        // Resolved again: a cleared override shows the built-in address.
        char resolved[kUpdateUrlCap];
        if (!source_.url(resolved, sizeof(resolved))) resolved[0] = '\0';
        game_->setUpdateManifestUrl(resolved);
        Serial.printf("[upd] source set to %s\n", resolved[0] ? resolved : "(none)");
        server_.send(200, "text/plain", resolved);
    }
#endif

    // The DevTools honeytoken.
    void handleDevToolsAchievement() {
        if (game_) game_->unlockAchievement(ach::kDevtoolsIntruder);
        Serial.println("[pedia] DEVTOOLS_INTRUDER hit: persisted");
        server_.send(200, "text/plain", "ok");
    }

#if STA_ENABLED
    // 302 to /setup when the device wants setting up, so the portal opens by itself. Otherwise what
    // the OS hopes to hear: told the truth, it would call this network dead and leave in the middle
    // of the 'Pedia.
    // Two devices want it: one with no network stored, and one whose stored network fails (a moved
    // house). The failure is THIS BOOT's, from the last check, and not a saved verdict that would
    // go stale when the network came back.
    void handleProbe(int status, const char* mime, const char* body) {
        if (setupWanted(creds_.provisioned(), game_->updateJob().net().state)) {
            server_.sendHeader("Location", "http://192.168.4.1/setup");
            server_.send(302, "text/plain", "");
            return;
        }
        server_.send(status, mime[0] ? mime : "text/plain", body);
    }

    // GET /api/networks: what the radio hears, for the setup page, which polls it. The first call
    // starts a sweep and answers `{"scanning":true}`: waiting the 2-3s out would stall the render
    // loop.
    // WIFI_AP_STA and not WIFI_STA, which would drop the very phone that asked.
    void handleNetworkList() {
        if (WiFi.getMode() != WIFI_AP_STA) WiFi.mode(WIFI_AP_STA);
        const int n = sweep_.running() ? WiFi.scanComplete() : -1;
        if (!sweep_.running() || sweep_.settle(n, millis()) == SweepResult::GaveUp) {
            WiFi.scanDelete();               // drop the previous sweep's results
            WiFi.scanNetworks(/*async=*/true, /*show_hidden=*/false);
            sweep_.begin(millis());
        }
        if (sweep_.running()) {
            server_.send(200, "application/json", scanningNetworksJson().c_str());
            return;
        }
        std::vector<HeardNetwork> heard;
        for (int i = 0; i < n; ++i)
            heard.push_back({WiFi.SSID(i).c_str(), static_cast<int>(WiFi.RSSI(i)),
                             WiFi.encryptionType(i) == WIFI_AUTH_OPEN});
        WiFi.scanDelete();
        server_.send(200, "application/json", heardNetworksJson(heard).c_str());
    }

    // POST /api/wifi (form-encoded: ssid, pass). Not JSON: a passphrase may hold quotes and
    // backslashes, which arg() decodes and jsonStringField() does not.
    void handleWifiPost() {
        static_assert(kSsidMax + 1 == NetCredentials::kSsidCap &&
                      kPassphraseMax + 1 == NetCredentials::kPassCap, "what is accepted fits");
        const String ssid = server_.arg("ssid");
        const String pass = server_.arg("pass");
        if (const char* problem = homeNetworkProblem(ssid.c_str(), pass.c_str())) {
            server_.send(400, "text/plain", problem);
            return;
        }
        if (!creds_.store(ssid.c_str(), pass.c_str())) {
            server_.send(500, "text/plain", "could not save");
            return;
        }
        // The engine learns THAT a network is stored, never which or its passphrase.
        if (game_) game_->networkStored();
        // The passphrase is never printed, here or anywhere.
        Serial.printf("[setup] stored network ssid=%s\n", ssid.c_str());
        server_.send(200, "text/plain", "saved");
    }

    void handleSetupPage() {
#if UPDATE_ENABLED
        // A card-less device has no 'Pedia, so this field is its recovery path
        // (handleUpdateSourcePost).
        char resolved[kUpdateUrlCap];
        source_.url(resolved, sizeof(resolved));
        server_.send(200, "text/html", setupPage(resolved).c_str());
#else
        server_.send(200, "text/html", setupPage(nullptr).c_str());
#endif
    }
#endif  // STA_ENABLED

    void handleRoot() {
        const CreatureDef* pet = game_->pet();
#if STA_ENABLED
        const char* setup = "/setup";
#else
        const char* setup = nullptr;
#endif
        server_.send(200, "text/html",
                     landingPage(game_->operatorRecord().hackerTag,
                                 pet ? pet->displayName : nullptr, setup).c_str());
    }

    bool up_ = false;
    bool routesRegistered_ = false;   // see service(): the handler list is never freed
    uint32_t lastClientMs_ = 0;       // last time a station was associated (idle auto-off)
    WebServer server_{80};
#if STA_ENABLED
    DNSServer dns_;             // captive-portal catch-all, only while the AP is up
    NetCredentials creds_;      // where /api/wifi writes; never read back for display
#if UPDATE_ENABLED
    UpdateSource source_;
#endif
    SweepWait sweep_{NET_SNIFF_SCAN_TIMEOUT_MS};   // the one /api/networks is waiting on
#endif
#endif

    Game* game_ = nullptr;
};

} // namespace mal
