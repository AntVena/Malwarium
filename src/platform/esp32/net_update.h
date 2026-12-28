// net_update.h: what an update check and an install need from the device: HTTP, the hash, the flash
// slot and the card. core/app/update_worker.h decides what happens and in what order.
//
// NOT a RadioArbiter owner: a live job makes Game::netConnectWanted() true, which brings up the
// association (net_sta.h), and its end hands the radio back.
//
// setInsecure(), DELIBERATELY. No CA bundle would stay current on a device left in a drawer for a
// year. The manifest's SHA-256 catches a corrupted download and NOT a hostile network, since the
// manifest rides the same channel (core/net/update_manifest.h).
//
// NOTHING IS INSTALLED UNVERIFIED. FIRMWARE streams into the INACTIVE slot while it is hashed, and
// a mismatch aborts, so that slot is never made bootable. THE WEB BUNDLE lands whole beside /web
// and is only unpacked once it matches.
// A digest cannot say the build works, so a new image boots on trial: main.cpp's rollback gate
// keeps it only once it has painted a frame and stayed up.
//
// A check's fetch BLOCKS for its sub-kilobyte answer. A download moves a bounded chunk per
// service() call.
#pragma once

#include <cstdint>
#include <cstdio>
#include <cstring>

#include "config.h"
#include "core/app/game.h"
#include "core/app/update_worker.h"
#include "core/net/tar_extract.h"
#include "platform/esp32/update_source.h"
#include "platform/esp32/web_bundle.h"
#include "version.h"

#if UPDATE_ENABLED
#  include <HTTPClient.h>
#  include <Update.h>
#  include <WiFi.h>
#  include <WiFiClientSecure.h>
#  include <mbedtls/sha256.h>
#endif

namespace mal {

#if UPDATE_ENABLED

class NetUpdate : private IUpdateIo {
public:
    void begin(Game* game) { game_ = game; }

    void service(uint32_t nowMs) {
        if (game_) worker_.service(game_->updateJob(), nowMs);
    }

    // main.cpp asks after servicing, so the restart falls between frames.
    bool restartPending() const { return worker_.restartPending(); }

private:
    // Past the association's own timeout.
    static constexpr uint32_t kOnlineWaitMs =
        static_cast<uint32_t>(STA_CONNECT_TIMEOUT_MS) + 5000u;
    static constexpr uint32_t kHttpTimeoutMs = 10000;
    // Beside /web and not inside it, so the AP never serves a half-finished file.
    static constexpr const char* kWebTmpPath = "/sdcard/web_update.tar";
    static constexpr const char* kWebRoot = "/sdcard/web";

    // The HTTP status, or a negative HTTPClient error when no host answered.
    static int get(HTTPClient& http, WiFiClientSecure& tls, WiFiClient& plain,
                   const char* url) {
        const bool secure = std::strncmp(url, "https://", 8) == 0;
        if (secure) tls.setInsecure();   // no CA chain to rot: see the banner
        http.setConnectTimeout(kHttpTimeoutMs);
        http.setTimeout(kHttpTimeoutMs);
        if (!http.begin(secure ? static_cast<WiFiClient&>(tls) : plain, url))
            return HTTPC_ERROR_CONNECTION_REFUSED;
        return http.GET();
    }

    UpdateFail fetchList(char* out, size_t cap, size_t* outLen) override {
        char url[kUpdateUrlCap];
        if (!source_.url(url, sizeof(url))) {
            Serial.println("[upd] no manifest source");
            return UpdateFail::NoSource;
        }
        WiFiClientSecure tls;
        WiFiClient plain;
        HTTPClient http;

        const int code = get(http, tls, plain, url);
        if (code != HTTP_CODE_OK) {
            Serial.printf("[upd] manifest http %d\n", code);
            http.end();
            return code < 0 ? UpdateFail::NoAnswer : UpdateFail::NoManifest;
        }

        const int declared = http.getSize();   // -1 when chunked
        WiFiClient* stream = http.getStreamPtr();
        size_t n = 0;
        const uint32_t start = millis();
        while (n < cap && millis() - start < kHttpTimeoutMs) {
            if (declared > 0 && n >= static_cast<size_t>(declared)) break;
            const int avail = stream->available();
            if (avail <= 0) {
                if (!http.connected()) break;
                delay(10);
                continue;
            }
            const size_t want = (cap - n) < static_cast<size_t>(avail)
                                    ? (cap - n)
                                    : static_cast<size_t>(avail);
            const int got = stream->readBytes(out + n, want);
            if (got <= 0) break;
            n += static_cast<size_t>(got);
        }
        http.end();

        if (n == 0) {
            Serial.println("[upd] empty manifest response");
            return UpdateFail::NoManifest;
        }
        *outLen = n;
        return UpdateFail::None;
    }

    uint32_t firmwareCode() override { return kFirmwareVersionCode; }
    // From a file beside the bundle (web_bundle.h).
    uint32_t webCode() override {
        VersionMarker web;
        readWebBundleVersion(&web);
        return web.code;
    }

    // ---- The download ------------------------------------------------------

    InstallFail openDownload(const char* url) override {
        const int code = get(http_, tls_, plain_, url);
        if (code == HTTP_CODE_OK) return InstallFail::None;
        Serial.printf("[upd] artifact http %d\n", code);
        return code < 0 ? InstallFail::NoNetwork : InstallFail::NotOffered;
    }
    size_t waiting() override {
        WiFiClient* stream = http_.getStreamPtr();
        const int n = stream ? stream->available() : 0;
        return n > 0 ? static_cast<size_t>(n) : 0;
    }
    size_t read(uint8_t* to, size_t n) override {
        const int got = http_.getStreamPtr()->readBytes(to, n);
        return got > 0 ? static_cast<size_t>(got) : 0;
    }
    bool connected() override { return http_.connected(); }
    void closeDownload() override { http_.end(); }

    void hashStart() override {
        mbedtls_sha256_init(&sha_);
        mbedtls_sha256_starts_ret(&sha_, /*is224=*/0);
    }
    void hashAdd(const uint8_t* p, size_t n) override {
        mbedtls_sha256_update_ret(&sha_, p, n);
    }
    void hashFinish(uint8_t out[32]) override {
        mbedtls_sha256_finish_ret(&sha_, out);
        mbedtls_sha256_free(&sha_);
    }

    // ---- Staging: the inactive flash slot, or a temp file on the card ------

    InstallFail openStaging(UpdateTarget target, uint32_t size) override {
        if (target == UpdateTarget::Firmware) {
            // False means the image does not fit the slot, which no retry fixes.
            if (Update.begin(size, U_FLASH)) return InstallFail::None;
            Serial.printf("[upd] ota begin failed: %s\n", Update.errorString());
            return InstallFail::NoRoom;
        }
        if (!game_->deviceStatus().sdStatus().present) {
            Serial.println("[upd] no card for the web bundle");
            return InstallFail::WriteFailed;
        }
        file_ = std::fopen(kWebTmpPath, "wb");
        return file_ ? InstallFail::None : InstallFail::WriteFailed;
    }
    // With no file open, what is staged is the flash slot.
    bool write(const uint8_t* p, size_t n) override {
        if (file_) return std::fwrite(p, 1, n, file_) == n;
        return Update.write(const_cast<uint8_t*>(p), n) == n;
    }
    bool commit(const UpdateArtifact& art) override {
        if (!file_) {
            if (Update.end(/*evenIfRemaining=*/true)) return true;
            Serial.printf("[upd] ota end failed: %s\n", Update.errorString());
            return false;
        }
        // The digest was taken off the air, so the card still has to have taken all of it.
        const bool landed = std::fclose(file_) == 0;
        file_ = nullptr;
        const bool ok = landed && unpackWebBundle(art);
        std::remove(kWebTmpPath);
        return ok;
    }
    // An aborted slot is never made bootable, and a deleted temp file never reaches /web.
    void discard() override {
        if (!file_) { Update.abort(); return; }
        std::fclose(file_);
        file_ = nullptr;
        std::remove(kWebTmpPath);
    }

    // The stamp is written LAST, so a card whose unpacking died half-way still reads as old and is
    // offered the update again.
    bool unpackWebBundle(const UpdateArtifact& art) {
        if (!extractTar(kWebTmpPath, kWebRoot)) {
            Serial.println("[upd] unpack failed");
            return false;
        }
        VersionMarker m;
        m.code = art.code;
        std::strncpy(m.version, art.version, sizeof(m.version) - 1);
        if (!writeWebBundleVersion(m)) return false;
        game_->setWebBundleVersion(m.version);
        return true;
    }

    // ---- What the worker found, to the engine and the serial log -----------

    void report(const UpdateStatus& s) override {
        if (s.state == UpdateState::Failed)
            Serial.printf("[upd] check failed (%d)\n", static_cast<int>(s.fail));
        else
            Serial.printf("[upd] checked: fw=%s web=%s\n",
                          s.offers(UpdateTarget::Firmware) ? s.offered(UpdateTarget::Firmware)
                                                           : "current",
                          s.offers(UpdateTarget::Web) ? s.offered(UpdateTarget::Web) : "current");
        game_->setUpdateStatus(s);
    }
    void report(const InstallStatus& s) override {
        if (s.state != InstallState::Downloading)
            Serial.printf("[upd] install %d: %u of %u bytes, fail %d\n",
                          static_cast<int>(s.state), static_cast<unsigned>(s.received),
                          static_cast<unsigned>(s.total), static_cast<int>(s.fail));
        game_->setInstallStatus(s);
    }

    Game* game_ = nullptr;
    UpdateWorker worker_{*this, kOnlineWaitMs, kHttpTimeoutMs};
    UpdateSource source_;
    mbedtls_sha256_context sha_{};
    HTTPClient http_;
    WiFiClientSecure tls_;
    WiFiClient plain_;
    FILE* file_ = nullptr;
};

#else

// A board that takes no updates.
class NetUpdate {
public:
    void begin(Game*) {}
    void service(uint32_t) {}
    bool restartPending() const { return false; }
};

#endif

}  // namespace mal
