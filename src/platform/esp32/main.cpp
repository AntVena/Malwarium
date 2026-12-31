// main.cpp: the ESP32-S3 device. It draws the engine's frame, hands it the three buttons, and owns
// what only the hardware has: sleep, the card, the radio, updates and the battery.
//
// BRINGUP_PINSCAN (build flag) traces the boot and prints which GPIO each press is on.
#include <Arduino.h>
#include <algorithm>
#include <cstring>
#include <driver/gpio.h>
#include <driver/rtc_io.h>
#include <esp_ota_ops.h>
#include <esp_random.h>
#include <esp_sleep.h>

#include "core/app/game.h"
#include "core/deadline.h"
#include "core/device/battery_sampler.h"
#include "core/device/panel_power.h"
#include "core/device/serial_format.h"
#include "core/render/canvas.h"
#include "core/render/framebuffer.h"
#include "dev_config.h"
#include "platform/esp32/ap_server.h"
#include "platform/esp32/audio_esp32.h"
#include "platform/esp32/battery_esp32.h"
#include "platform/esp32/display_esp32.h"
#include "platform/esp32/net_capture.h"
#include "platform/esp32/net_credentials.h"
#include "platform/esp32/net_update.h"
#include "platform/esp32/update_source.h"
#include "platform/esp32/web_bundle.h"
#include "version.h"
#include "platform/esp32/net_link.h"
#include "platform/esp32/net_sniff.h"
#include "platform/esp32/net_sta.h"
#include "platform/esp32/radio_arbiter.h"
#include "platform/esp32/save_store_esp32.h"
#include "platform/esp32/sd_esp32.h"

using namespace mal;

namespace {

Esp32Display display;
Game* game = nullptr;
Framebuffer* fb = nullptr;
NetSniff netSniff;      // Audit passive scan  (runtime-gated via CFG "AUDIT SCAN")
NetCapture netCapture;  // Audit promiscuous EAPOL .pcap capture ("AUDIT CAPTURE")
ApServer apServer;      // 'Pedia local SoftAP + HTTP landing page ("PEDIA AP")
NetLink netLink;        // pet-to-pet ESP-NOW discovery (CFG's "LINK MODE")
NetSta netSta;          // home-network association, raised by an update job only
NetUpdate netUpdate;    // update CHECK: rides netSta's association, owns no radio
RadioArbiter radio;     // single radio owner: STA XOR AP XOR link XOR capture XOR scan XOR off
SdCard sdCard;          // microSD (SD_MMC 4-bit); inert on card-less / SPI-SD boards
Esp32Sound sound;

// --- Buttons ---------------------------------------------------------------
struct Btn {
    int pin;
    Button role;
    bool down;
};
Btn buttons[] = {
    {PIN_BTN_A, Button::A, false},
    {PIN_BTN_B, Button::B, false},
    {PIN_BTN_C, Button::C, false},
};

bool aDown = false, cDown = false;

// --- Idle screen sleep (device tier; engine unaware) -----------------------
PanelPower panel(PanelTimes{SCREEN_DIM_MS, SCREEN_SLEEP_MS},
                 PanelTimes{SCREEN_WALK_DIM_MS, SCREEN_WALK_SLEEP_MS});

void applyBrightness();   // defined below

// Any input lights the panel. True when it was dark: that press only wakes the device.
bool noteActivity() {
    const PanelState was = panel.noteActivity(millis());
    if (was == PanelState::Lit) return false;
    if (was == PanelState::Dark) display.wake();
    applyBrightness();   // it dimmed on its way to dark, so either way the level is the dim one
    return was == PanelState::Dark;
}

void initButtons() {
    for (auto& b : buttons) {
        pinMode(b.pin, INPUT_PULLUP);
    }
}

// True when the engine got one.
bool pollButtons() {
    bool edge = false;
    for (auto& b : buttons) {
        bool pressed = (digitalRead(b.pin) == LOW);
        if (pressed == b.down) continue;
        b.down = pressed;
        if (b.role == Button::A) aDown = pressed;
        if (b.role == Button::C) cDown = pressed;
        const bool woke = noteActivity();  // also swallows the press that wakes
        if (pressed && woke) continue;     // wake-only: don't forward to the game
        game->onButton({b.role, pressed, pressed && aDown && cDown});
        Serial.printf("[btn] %c %s\n", "ABC"[static_cast<int>(b.role)],
                      pressed ? "down" : "up");
        edge = true;
    }
    return edge;
}

#ifdef BRINGUP_PINSCAN
// The buttons only. Scanning USB, 19 and 20, would drop the cable.
const int kScanPins[] = {0, 4, 5};
bool scanLast[64];
void initPinScan() {
    Serial.println("[pinscan] press PLUS then PWR (short taps); watching:");
    for (int p : kScanPins) {
        pinMode(p, INPUT_PULLUP);
        scanLast[p] = digitalRead(p);
        Serial.printf("  GPIO %d\n", p);
    }
}
void pollPinScan() {
    for (int p : kScanPins) {
        bool now = digitalRead(p);
        if (now == LOW && scanLast[p] == HIGH) {
            Serial.printf(">> Pressed: GPIO %d\n", p);
            noteActivity();  // any candidate button wakes the screen during bring-up
        }
        if (now == HIGH && scanLast[p] == LOW) Serial.printf("   released: GPIO %d\n", p);
        scanLast[p] = now;
    }
}
#endif

void repaint() {
    game->render(*fb);
    display.present(fb->data(), kActiveW, kActiveH);
}

// --- SD format over serial ---------------------------------------------------
// pages/flash/flash.js sends one line once the firmware is up, if its box was ticked:
//
//   MALSD FORMAT          host -> device
//   MALSD BUSY            device -> host: accepted, formatting now
//   MALSD OK <n>MB        device -> host: formatted, remounted, round-trip passed
//   MALSD FAIL <why>      device -> host: no card / the write failed
//   MALSD REFUSED <why>   device -> host: outside the window, or an update is
//                         writing to the card
//
// The window is the consent: the device has only just been plugged in or flashed.
SerialFormatAsk serialFormat;

bool pollSerialFormatAsk() {
    bool asked = false;
    while (Serial.available() > 0) {
        const int c = Serial.read();
        if (c < 0) break;
        if (serialFormat.feed(static_cast<char>(c))) asked = true;
    }
    return asked;
}

void applyBrightness() {
    int pct = mal::brightnessPercent(game->settingsRecord().brightness);
    // Capped and not set, so a level already below it is not brightened.
    if (panel.state() == PanelState::Dimmed && pct > SCREEN_DIM_PERCENT) pct = SCREEN_DIM_PERCENT;
    const int duty = pct * 255 / 100;
    display.setBacklight(static_cast<uint8_t>(duty < 0 ? 0 : duty > 255 ? 255 : duty));
}

// 0 until the first. USB_SETTLE_MS counts from it.
uint32_t lastSleepWakeMs = 0;

// Switching reconfigures every clock divider, so it is only done on a change.
int cpuFreqMhz = CPU_ACTIVE_FREQ_MHZ;

void applyCpuFreq(int mhz) {
    if (mhz == cpuFreqMhz) return;
    cpuFreqMhz = mhz;
    setCpuFrequencyMhz(static_cast<uint32_t>(mhz));
    Serial.printf("[cpu] %dMHz\n", mhz);
}

// Light sleep: memory and the clock stay up, so the game keeps its place. Any button ends it, or
// `maxSleepMs`. Only with the radio down, which it would cut off.
void enterIdleLightSleep(uint32_t maxSleepMs) {
    for (auto& b : buttons) {
        gpio_wakeup_enable(static_cast<gpio_num_t>(b.pin), GPIO_INTR_LOW_LEVEL);
    }
    esp_sleep_enable_gpio_wakeup();
    esp_sleep_enable_timer_wakeup(static_cast<uint64_t>(maxSleepMs) * 1000ULL);
    esp_light_sleep_start();
    lastSleepWakeMs = millis();
    for (auto& b : buttons) {
        gpio_wakeup_disable(static_cast<gpio_num_t>(b.pin));
    }
}

// --- Travel mode -------------------------------------------------------------
// Deep sleep, which comes back through a RESET. That is what stops the game's clocks: it returns
// through the save (Game::requestTravelSleep).
//
// B and C wake it, held together. A is GPIO0, the download-mode strap, read at that same reset, so
// waking on it could come up in the ROM downloader and look dead. The chip can only wake on EITHER
// pin, so travelWakeGate checks for both on the way up.
constexpr uint64_t kTravelWakeMask =
    (1ULL << PIN_BTN_B) | (1ULL << PIN_BTN_C);

// Does not return.
void travelDeepSleep() {
    // The light sleep left its timer armed, which would wake this one every two minutes.
    esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_ALL);

    // Pins lose their pull-ups in deep sleep, and a floating button would wake it by itself.
    for (const uint64_t pin : {static_cast<uint64_t>(PIN_BTN_B),
                               static_cast<uint64_t>(PIN_BTN_C)}) {
        const auto num = static_cast<gpio_num_t>(pin);
        rtc_gpio_pullup_en(num);
        rtc_gpio_pulldown_dis(num);
    }
    esp_sleep_enable_ext1_wakeup(kTravelWakeMask, ESP_EXT1_WAKEUP_ANY_LOW);

    sound.end();
    gpio_hold_en(static_cast<gpio_num_t>(PIN_AUDIO_PA_CTRL));
    gpio_deep_sleep_hold_en();

#ifdef PIN_POWER_HOLD
    // This pin too, and it is all that holds the battery on (HARDWARE.md).
    gpio_hold_en(static_cast<gpio_num_t>(PIN_POWER_HOLD));
    gpio_deep_sleep_hold_en();
#endif
    Serial.println("[travel] deep sleep: wake on B+C");
    Serial.flush();
    esp_deep_sleep_start();
}

// Goes straight back down unless the wake was the gesture, before anything costly comes up.
void travelWakeGate() {
    if (esp_sleep_get_wakeup_cause() != ESP_SLEEP_WAKEUP_EXT1) return;
    rtc_gpio_deinit(static_cast<gpio_num_t>(PIN_BTN_B));
    rtc_gpio_deinit(static_cast<gpio_num_t>(PIN_BTN_C));
    pinMode(PIN_BTN_B, INPUT_PULLUP);
    pinMode(PIN_BTN_C, INPUT_PULLUP);
    const uint32_t until = millis() + TRAVEL_WAKE_HOLD_MS;
    while (millis() < until) {
        if (digitalRead(PIN_BTN_B) != LOW || digitalRead(PIN_BTN_C) != LOW)
            travelDeepSleep();   // not the gesture: back down, no boot
        delay(10);
    }
}

// A computer, not a charger: it watches for the frames only a host sends. Free to ask, but out of
// date for a moment after a light sleep (USB_SETTLE_MS).
bool usbHostAttached() {
#if USB_KEEPS_AWAKE && ARDUINO_USB_MODE && ARDUINO_USB_CDC_ON_BOOT
    return HWCDC::isPlugged();
#else
    return false;
#endif
}

// --- Proving a new image ----------------------------------------------------------------
// An image installed over the air boots once on trial, and the bootloader puts the old one back
// unless it is committed. That is the only way back for somebody with no cable. The Arduino core
// would commit before setup(), so verifyRollbackLater puts it off until the device has shown a
// frame and stayed up.
Deadline restart;     // a committed update's reboot, once booked
Deadline otaCommit;   // clear once committed or when nothing is pending

void armOtaCommitIfPending() {
    const esp_partition_t* running = esp_ota_get_running_partition();
    esp_ota_img_states_t state;
    if (!running || esp_ota_get_state_partition(running, &state) != ESP_OK) return;
    if (state != ESP_OTA_IMG_PENDING_VERIFY) return;
    otaCommit = Deadline::in(millis(), OTA_PROVE_MS);
    Serial.printf("[ota] on trial: committing in %us if we stay up\n",
                  static_cast<unsigned>(OTA_PROVE_MS / 1000));
}

void commitOtaWhenProven(uint32_t nowMs) {
    if (!otaCommit.isSet() || otaCommit.pending(nowMs)) return;
    otaCommit.clear();
    if (esp_ota_mark_app_valid_cancel_rollback() == ESP_OK)
        Serial.println("[ota] image committed: rollback cancelled");
    else
        Serial.println("[ota] commit failed; this image will roll back on reboot");
}

} // namespace

// The Arduino core asks this before setup(). True leaves the commit to commitOtaWhenProven.
extern "C" bool verifyRollbackLater() { return true; }

// Flushed, so the last line before a crash is where it was.
#ifdef BRINGUP_PINSCAN
#  define BOOT_TRACE(...) do { Serial.printf(__VA_ARGS__); Serial.flush(); } while (0)
#else
#  define BOOT_TRACE(...) do {} while (0)
#endif

namespace {

// --- setup()'s steps, in the order it runs them ----------------------------------

void latchPower() {
    // Before anything slow: on battery the rail drops when PWR is let go (PIN_POWER_HOLD).
#ifdef PIN_POWER_HOLD
    pinMode(PIN_POWER_HOLD, OUTPUT);
    digitalWrite(PIN_POWER_HOLD, POWER_HOLD_ACTIVE_HIGH ? HIGH : LOW);
    // Travel mode left the pin held. Let go only now it is driven to the same level, so the latch
    // never sees a gap.
    gpio_deep_sleep_hold_dis();
    gpio_hold_dis(static_cast<gpio_num_t>(PIN_POWER_HOLD));
#endif
}

void beginSerial() {
    Serial.begin(115200);
#ifdef BRINGUP_PINSCAN
    // Anything printed before a host attaches is lost.
    uint32_t t = millis();
    while (!Serial && millis() - t < 15000) delay(50);
    delay(200);
#else
    delay(200);
#endif
    Serial.println();
    Serial.printf("=== Malwarium boot: %s ===\n", BOARD_NAME);
    Serial.flush();
}

void bootGame() {
    static NvsSaveStore store;
    const bool hadSave = !store.load().empty();   // probe NVS before the ctor consumes it
    static Game g(StartMode::FreshHatch, "paypup", &store, esp_random());
#ifdef DEV_EGG_TIMER_MS
    if (g.petRecord().inEggPhase() && g.petRecord().bootHatchRemainMs > DEV_EGG_TIMER_MS)
        g.accelerateEggHatch(g.petRecord().bootHatchRemainMs - DEV_EGG_TIMER_MS);
#endif
    game = &g;
    // The largest BLOCK and not the total, since a save is written from one piece.
    g.setHeapProbe([]() -> uint32_t { return ESP.getMaxAllocHeap(); });
    // What the flash held, and how near the save is to filling its partition.
    Serial.printf("[save] %s pet=%s gen=%d lvl=%d tag=%s blob=%u/%uB (%u%%)\n",
                  hadSave ? "loaded NVS" : "empty -> seed",
                  game->pet() ? game->pet()->id : "(egg)", game->petRecord().generation,
                  game->petRecord().level, game->operatorRecord().hackerTag,
                  (unsigned)game->saveBlobSizeBytes(), (unsigned)NVS_SAVE_PARTITION_BYTES,
                  (unsigned)(100ull * game->saveBlobSizeBytes() / NVS_SAVE_PARTITION_BYTES));
    Serial.flush();
    BOOT_TRACE("[boot] phase=4 Game ok; free heap=%lu\n",
               (unsigned long)ESP.getFreeHeap());
}

// The ledgers join what is already in RAM, so a card put in after boot takes up this session's too.
void adoptCard() {
    game->airwaves().loadLedgers({"/sdcard/network_ledger.bin", "/sdcard/handshake_ledger.bin",
                                  "/sdcard/peer_ledger.bin"});
    VersionMarker web;
    readWebBundleVersion(&web);
    game->setWebBundleVersion(web.version);
}

void mountSdCard() {
    if (sdCard.begin()) {
        const bool rt = sdCard.selfTest();
        Serial.printf("[sd] mounted %luMB; round-trip %s\n",
                      (unsigned long)sdCard.sizeMB(), rt ? "OK" : "FAILED");
        // A card that mounts but cannot be written counts as absent.
        game->setSdStatus({rt, sdCard.sizeMB()});
        adoptCard();
    } else {
        // ESP_FAIL with a card in it means it is not FAT32. Anything else, no card or bad wiring.
        Serial.printf("[sd] no card / mount failed: %s (continuing)\n",
                      sdCard.lastError());
        game->setSdStatus({false, 0});   // CFG "SD" -> ABSENT
    }
    Serial.flush();
}

void beginRadio() {
    // All off until the player turns one on.
    netSniff.begin(game);
    netCapture.begin(game);
    apServer.begin(game);
    netLink.begin(game);
    netSta.begin(game);
    radio.begin(game, &netSniff, &netCapture, &apServer, &netLink, &netSta);
    // Whether there is one, and never what it is: the password stays out of the engine.
    {
        static NetCredentials creds;
        const bool provisioned = creds.provisioned();
        game->setNetProvisioned(provisioned);
        Serial.printf("[sta] home network %s\n",
                      provisioned ? "provisioned" : "not set up");
    }
}

#if UPDATE_ENABLED
void reportUpdateSource() {
    // Having nowhere to look is allowed, and would otherwise pass for a check that did nothing.
    netUpdate.begin(game);
    {
        static UpdateSource src;
        char manifestUrl[kUpdateUrlCap];
        const bool known = src.url(manifestUrl, sizeof(manifestUrl));
        if (!known) manifestUrl[0] = '\0';
        game->setUpdateManifestUrl(manifestUrl);
        if (known)
            Serial.printf("[upd] manifest %s (%s)\n", manifestUrl,
                          src.overridden() ? "stored" : "built-in");
        else
            Serial.printf("[upd] no manifest source: checks are unavailable\n");

        VersionMarker web;
        readWebBundleVersion(&web);
        Serial.printf("[upd] installed fw=%s(%u) web=%s(%u)\n", kFirmwareVersion,
                      static_cast<unsigned>(kFirmwareVersionCode),
                      web.version[0] ? web.version : "unknown",
                      static_cast<unsigned>(web.code));
    }
}
#endif

} // namespace

void setup() {
    latchPower();

    travelWakeGate();

    beginSerial();

    BOOT_TRACE("[boot] phase=1 display.begin()\n");
    display.begin();
    BOOT_TRACE("[boot] phase=2 display ok; free heap=%lu\n",
               (unsigned long)ESP.getFreeHeap());

    initButtons();
#ifdef BRINGUP_PINSCAN
    initPinScan();
#endif
    BOOT_TRACE("[boot] phase=3 buttons/scan ok\n");

    bootGame();

    static Framebuffer f(kActiveW, kActiveH);
    fb = &f;
    BOOT_TRACE("[boot] phase=5 Framebuffer(%dx%d) ok; free heap=%lu\n",
               kActiveW, kActiveH, (unsigned long)ESP.getFreeHeap());

    // Held LOW through a travel sleep, and let go once begin() drives it.
    sound.begin();
    gpio_hold_dis(static_cast<gpio_num_t>(PIN_AUDIO_PA_CTRL));
    game->setSoundOut(&sound);

    panel.noteActivity(millis());
    applyBrightness();   // drive the backlight to the loaded CFG level before first paint
    repaint();  // first paint
    BOOT_TRACE("[boot] phase=6 first frame presented\n");

    mountSdCard();

    beginRadio();
#if UPDATE_ENABLED
    reportUpdateSource();
#endif
    beginBattery();    // prime the charge-status pin (no-op if no battery monitor)
    game->setPowerStatus(readPowerStatus());  // first reading before any repaint
    // Last: all of the above is what a new image has to survive.
    armOtaCommitIfPending();
}

namespace {

// --- loop()'s steps, in the order it runs them -----------------------------------

#ifndef BRINGUP_PINSCAN
void tickScreenPower() {
    // Held lit while something is watched and not pressed: a QR being scanned, a radio screen
    // filling in (dark, its radio would stop too), and a USB host's session.
    const bool read = game->qrScreenActive() || game->radioScreenOpen() || usbHostAttached();
    const PanelWatch watch = read                         ? PanelWatch::Read
                             : game->exploreWalk().active ? PanelWatch::Walk
                                                          : PanelWatch::None;
    if (panel.tick(millis(), watch)) {
        if (panel.dark()) {
            display.sleep();
            Serial.println("[screen] sleep");
        } else {
            applyBrightness();
        }
    }
    // Asked every pass and not at each change, so no way of waking can miss it.
    const int targetMhz = panel.dark()           ? CPU_IDLE_FREQ_MHZ
                          : game->highFrameRate() ? CPU_ACTIVE_FREQ_MHZ
                                                  : CPU_SCREEN_IDLE_FREQ_MHZ;
    applyCpuFreq(targetMhz);
}
#endif

void syncBrightness() {
    static int lastBrightness = -1;
    if (game->settingsRecord().brightness != lastBrightness) {
        lastBrightness = game->settingsRecord().brightness;
        applyBrightness();
    }
}

// CFG's SD RECHECK, for a card put in after boot. The capture is stood down first, since
// unmounting under its open file corrupts it. True when it ran, and the frame should repaint.
bool serviceSdRecheck() {
    if (game->deviceStatus().sdRecheckRequested() && !game->updateJob().live()) {
        game->airwaves().capture().sealActive(millis());  // no-op unless armed/hot
        radio.poll(millis());                       // release capture -> close sink
        const bool ok = sdCard.recheck();
        const bool rt = ok && sdCard.selfTest();
        game->setSdStatus({rt, sdCard.sizeMB()});
        if (rt) adoptCard();
        else game->setWebBundleVersion(nullptr);
        game->clearSdRecheck();
        Serial.printf("[sd] recheck: %s %luMB round-trip %s\n",
                      ok ? "mounted" : "absent",
                      (unsigned long)sdCard.sizeMB(), rt ? "OK" : "FAILED");
        Serial.flush();
        return true;
    }
    return false;
}

// FORMAT SD, from CFG or from the flasher over serial. The radio stands down first: the AP reads
// files off the card and the capture writes one. An update writes to it too and is not stopped, so
// CFG's format waits for it and the flasher's is refused. True when it ran, and the frame should
// repaint.
bool serviceSdFormat() {
    bool serialAsk = pollSerialFormatAsk();
    if (serialAsk && !serialFormat.allowed(millis())) {
        Serial.println("MALSD REFUSED window - replug the device and try again");
        serialAsk = false;
    }
    if (serialAsk && game->updateJob().live()) {
        Serial.println("MALSD REFUSED update - an update is writing to the card");
        serialAsk = false;
    }
    if ((serialAsk || game->deviceStatus().sdFormatRequested()) && !game->updateJob().live()) {
        if (serialAsk) serialFormat.spend();
        Serial.println("MALSD BUSY");
        Serial.flush();
        if (!panel.dark()) repaint();       // the FORMATTING face, before the block
        radio.standDown(millis());           // seals a capture; closes the .pcap
        const bool ok = sdCard.format();
        const bool rt = ok && sdCard.selfTest();
        game->setSdStatus({rt, sdCard.sizeMB()});
        game->setWebBundleVersion(nullptr);
        if (game->deviceStatus().sdFormatRequested()) game->finishSdFormat(rt);
        if (rt) Serial.printf("MALSD OK %luMB\n", (unsigned long)sdCard.sizeMB());
        else Serial.printf("MALSD FAIL %s\n", ok ? "round-trip" : sdCard.lastError());
        Serial.flush();
        // The flasher repeats itself until it hears BUSY, so drop the copies still queued.
        while (Serial.available() > 0) Serial.read();
        if (!panel.dark()) noteActivity();   // the wait it blocked for was not idleness
        return true;
    }
    return false;
}

void serviceRadioAndUpdates() {
    // A capture goes on while the panel is dark: arming it and pocketing the device is what it is
    // for. Its own time limits and the battery guard are what stop it draining, not the screen.
    radio.poll(millis());

    // After the poll, since an update only waits for the radio it is given.
    netUpdate.service(millis());
#if UPDATE_ENABLED
    // Long enough to read RESTARTING before the screen goes.
    if (netUpdate.restartPending() && !restart.isSet()) restart = Deadline::in(millis(), 2000);
    if (restart.isSet() && !restart.pending(millis())) {
        // A reset, so save first. The radio goes down before that, because the memory an update
        // holds is what gets a save turned away. After a few refusals it restarts anyway.
        static int turnedAway = 0;
        radio.standDown(millis());
        if (!game->saveNow() && ++turnedAway < 5) {
            restart = Deadline::in(millis(), 1000);
            return;
        }
        ESP.restart();
    }
#endif
}

void samplePowerStatus() {
    static BatterySampler sampler(BATTERY_SAMPLE_MS);
    BatteryReaders readers;
    readers.sysInfo = !panel.dark() && game->nav() == Game::Nav::Detail &&
                      game->cfgScreen() == CfgScreen::SysInfo;
    readers.hackerFace = !panel.dark() && game->face() == Game::Face::Hacker;
    readers.radioInUse = radio.owner() != RadioArbiter::Owner::None;
    if (sampler.due(readers, millis())) game->setPowerStatus(readPowerStatus());
}

#if HEAP_TRACE_ENABLED
void traceHeap() {
    // A leak falls steadily over repeated cycles, and a passing shortage recovers.
    static uint32_t lastHeap = 0;
    if (millis() - lastHeap >= HEAP_TRACE_MS) {
        lastHeap = millis();
        Serial.printf("[heap] t=%lus free=%u largest=%u save=%s floor=%u held=%d low=%u "
                      "wfail=%d\n",
                      millis() / 1000,
                      (unsigned)ESP.getFreeHeap(), (unsigned)ESP.getMaxAllocHeap(),
                      game->saveSchedule().fits(ESP.getMaxAllocHeap()) ? "ok" : "DEFERRED",
                      (unsigned)game->saveSchedule().heapFloor(),
                      game->saveSchedule().deferred(),
                      (unsigned)game->saveSchedule().deferredLowMark(),
                      game->saveSchedule().writesFailed());
    }
}
#endif

void serviceTravelSleep() {
    static Deadline next;             // the panel going off, or another try at the save
    static bool noticeSaved = false;  // the save that went with the notice landed
    // A reset during a new image's trial would roll it back without a word, so the request waits.
    if (!game->deviceStatus().travelSleepRequested() || otaCommit.isSet()) {
        next.clear();
        noticeSaved = false;
        return;
    }
    if (next.pending(millis())) return;
    // Seals a live capture and closes the .pcap. Before the save, because the memory the radio
    // holds is what gets one turned away.
    radio.standDown(millis());
    // Saved when the notice goes up and again as the panel goes off, never every pass: each is a
    // flash write.
    if (!game->saveForTravel()) {
        next = Deadline::in(millis(), 1000);
        return;
    }
    if (!noticeSaved) {
        noticeSaved = true;
        next = Deadline::in(millis(), 1500);
        return;
    }
    display.sleep();
    travelDeepSleep();                // does not return
}

#ifdef BRINGUP_PINSCAN
void traceAlive() {
    static uint32_t lastAlive = 0;
    if (millis() - lastAlive >= 2000) {
        lastAlive = millis();
        Serial.printf("[alive] t=%lus hunger=%d nav=%d\n", millis() / 1000,
                      game->model().hunger(), static_cast<int>(game->nav()));
    }
}
#endif

void idleUntilNextPass() {
    // Just after a sleep the USB check is out of date, and only the timer ever wakes it to look, so
    // stay up a moment for the link to come back.
    const bool usbSettling = USB_KEEPS_AWAKE && lastSleepWakeMs != 0 &&
                             millis() - lastSleepWakeMs < USB_SETTLE_MS;
    IdleReadings idle;
    idle.panelDark = panel.dark();
    idle.radioInUse = radio.owner() != RadioArbiter::Owner::None;
    idle.usbHost = usbHostAttached() || usbSettling;
    idle.soundPlaying = sound.busy();
    idle.msToRadio = radio.msUntilRadioWake(millis());
    for (const Deadline& booked : {restart, otaCommit})
        if (booked.isSet())
            idle.msToDeadline = std::min(idle.msToDeadline, booked.leftMs(millis()));
    // A walk goes on in the dark a beat at a time, and its fights at their own pace.
    if (game->walksOn()) idle.msToDeadline = std::min(idle.msToDeadline, game->msToNextBeat());
#ifdef BRINGUP_PINSCAN
    delay(5);
#else
    const uint32_t sleepMs = idleSleepMs(idle, IDLE_SLEEP_FALLBACK_MS);
    if (sleepMs > 0) {
        enterIdleLightSleep(sleepMs);
    } else {
        delay(5);
    }
#endif
}

} // namespace

void loop() {
    const bool wasAsleep = panel.dark();
    bool dirty = pollButtons();
#ifdef BRINGUP_PINSCAN
    pollPinScan();
#endif
    if (wasAsleep && !panel.dark()) dirty = true;  // just woke -> repaint fresh state

#ifndef BRINGUP_PINSCAN
    tickScreenPower();
#endif
    syncBrightness();
    if (serviceSdRecheck()) dirty = true;
    if (serviceSdFormat()) dirty = true;
    serviceRadioAndUpdates();
    samplePowerStatus();
#if HEAP_TRACE_ENABLED
    traceHeap();
#endif
    const bool beat = game->tick(millis());  // always tick (model runs while asleep)
    if (beat) dirty = true;
    const bool alertSounded = sound.takeAlertWake();
    if (game->linkPlay().takeScreenWake() || alertSounded) {
        if (noteActivity()) Serial.println("[screen] wake: alert");
        dirty = true;
    }
    // Lit for the whole of a Lockout, whether or not its alert is allowed a sound.
    if (game->petRecord().armed.lockoutActive && noteActivity()) dirty = true;
    if (dirty && !panel.dark()) repaint();

    serviceTravelSleep();
#ifdef BRINGUP_PINSCAN
    traceAlive();
#endif
    commitOtaWhenProven(millis());
    idleUntilNextPass();
}
