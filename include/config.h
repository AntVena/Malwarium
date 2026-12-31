// config.h: every value that belongs to a board and not to the game. Nothing else names a pin.
//
// To port, add a BOARD_* below, a term to the sum, and a block of its own with every value filled
// in. tools/pin_finder.ino finds the pin an unlabelled button is on. What the board's parts are,
// and which of its habits bite, is in src/platform/esp32/HARDWARE.md.
#pragma once

#define BOARD_WAVESHARE_S3_154  1

#if (BOARD_WAVESHARE_S3_154) != 1
#  error "Select exactly ONE board in config.h (set one BOARD_* to 1, the rest to 0)."
#endif

// =============================================================================
//  Waveshare ESP32-S3-LCD-1.54. Pins are from Waveshare's own demos and schematic.
// =============================================================================
#if BOARD_WAVESHARE_S3_154

#define BOARD_NAME              "Waveshare ESP32-S3-LCD-1.54"

// --- Display: ST7789 over SPI ----------------------------------------------
#define DISPLAY_WIDTH           240
#define DISPLAY_HEIGHT          240
#define DISPLAY_ROTATION        0

#define PIN_LCD_SCK             38
#define PIN_LCD_MOSI            39
#define PIN_LCD_MISO           -1    // write-only panel
#define PIN_LCD_DC              45
#define PIN_LCD_RST             40
#define PIN_LCD_CS              21
#define PIN_LCD_BL              46   // HIGH = on

#define HAS_BACKLIGHT_PWM       1    // 0 = on or off only, so every brightness level is full
#define BACKLIGHT_LEDC_CHANNEL  7
#define BACKLIGHT_LEDC_FREQ_HZ  5000
#define BACKLIGHT_LEDC_BITS     8

// --- SD card: SD_MMC on this board, not SPI --------------------------------
#define SD_ENABLED              1
#define SD_USE_SDMMC            1    // 0 = SPI
#define SD_BUS_WIDTH            4
#define PIN_SD_CLK              16
#define PIN_SD_CMD              15
#define PIN_SD_D0               17
#define PIN_SD_D1               18
#define PIN_SD_D2               13
#define PIN_SD_D3               14

// --- I2C -------------------------------------------------------------------
#define PIN_I2C_SDA             42
#define PIN_I2C_SCL             41

// --- Audio: ES8311 codec and NS4150B amp -----------------------------------
#define AUDIO_ENABLED           1
#define AUDIO_USE_I2S           1    // 0 = a PWM buzzer
#define PIN_AUDIO_PA_CTRL       7    // the amp, HIGH = on
#define PIN_I2S_MCLK            8
#define PIN_I2S_BCLK            9
#define PIN_I2S_LRCLK           10
#define PIN_I2S_DOUT            12
#define AUDIO_PEAK_AMPLITUDE    8000 // of 32767, at VOLUME 100%

// --- Buttons: pressed reads LOW --------------------------------------------
#define PIN_BTN_A               0    // left, KEY_MINUS: NEXT. Also the download-mode strap
#define PIN_BTN_B               5    // middle, KEY_PWR: ACCEPT
#define PIN_BTN_C               4    // right, KEY_PLUS: CANCEL

// --- Power -----------------------------------------------------------------
// On battery, PWR only holds the rail up while it is pressed. Firmware drives this as the first
// thing it does, or the panel flashes once and the device dies as the button is let go.
#define PIN_POWER_HOLD          2
#define POWER_HOLD_ACTIVE_HIGH  1

#define BATTERY_MONITOR_ENABLED 1
#define PIN_BATTERY_ADC         1
#define PIN_CHARGE_STAT         3
#define BATTERY_ADC_DIVIDER     3.0f // 200K over 100K
#define BATTERY_SAMPLE_MS       60000

// With no press, the backlight drops to SCREEN_DIM_PERCENT and then the panel goes dark. 0 turns
// either off. The dim saves on the largest draw there is, and warns that dark is coming.
#define SCREEN_DIM_MS           20000
#define SCREEN_DIM_PERCENT      20
#define SCREEN_SLEEP_MS         30000
// The same for a pet out walking, which goes on in the dark.
#define SCREEN_WALK_DIM_MS      60000
#define SCREEN_WALK_SLEEP_MS    90000

// Dark, with the radio unused, the processor sleeps until a press. This timer is for a press it
// somehow missed, and for noticing a USB cable, so it is how long the device may seem dead.
#define IDLE_SLEEP_FALLBACK_MS  120000

// The clock, by what the screen is doing. 80, 160 and 240 all leave the S3's peripheral bus at
// 80MHz, so switching disturbs neither the panel, the backlight nor the serial port. Wi-Fi needs 80
// at the least.
#define CPU_ACTIVE_FREQ_MHZ     240  // Game::highFrameRate's screens
#define CPU_SCREEN_IDLE_FREQ_MHZ 160 // lit, at the heartbeat's pace
#define CPU_IDLE_FREQ_MHZ       80   // dark, with the radio in use

// How long B and C are held to leave travel mode: past what a bag presses by accident.
#define TRAVEL_WAKE_HOLD_MS     1200

// A computer on the USB port holds off both sleeps, since the sleep would drop its serial link. A
// charger does not.
#define USB_KEEPS_AWAKE         1
// Awake this long after each sleep, for the USB link to come back and be noticed.
#define USB_SETTLE_MS           400

// A [heap] line on serial. `largest` is what a save is judged on, against `floor`. `held` and `low`
// are the saves put off and the least room one saw: the shortage is over before a periodic reading
// can catch it, so only those two show it.
#define HEAP_TRACE_ENABLED      0
#define HEAP_TRACE_MS           3000

// --- Radio -----------------------------------------------------------------
// Each *_ENABLED says the board has the hardware and compiles the path in. Whether it runs is the
// player's choice, in CFG.

// The audit scan: passive, and only for networks its operator may listen to.
#define NET_SNIFF_ENABLED           1
#define NET_SNIFF_SCAN_INTERVAL_MS  30000
// Each gap is drawn this far either side. LINK listens just after a sweep, so on one fixed period
// two devices could miss each other for hours. The longest gap has to leave room for a missed sweep
// inside kNetVisibleFreshMs (tunables.h).
#define NET_SNIFF_SCAN_JITTER_MS    6000
// Well past the ~6s a sweep takes, since the driver reports a failure for a moment before it
// reports the result (net_sniff.h).
#define NET_SNIFF_SCAN_TIMEOUT_MS   15000
#define NET_SNIFF_RETRY_MS          2000

// Finding other Malwarium devices, over ESP-NOW. It sends the operator's tag, pet and crew to
// anyone in range, so it has a switch of its own and the audit scan never implies it.
#define LINK_ENABLED                1
#define PEER_LINK_CHANNEL           1      // every device has to use the same one
#define PEER_BEACON_INTERVAL_MS     1000
// How long LINK listens after a scan's sweep, while the radio is up already. Two devices overlap by
// chance, within minutes. With the PEERS screen open they meet in under a second.
#define PEER_BURST_MS               2000

// The 'Pedia's own access point.
#define AP_ENABLED                  1
#define AP_SSID                     "Malwarium"
#define AP_PASSWORD                 ""     // open, so the QR joins in one step; 8 or more for WPA2
#define AP_CHANNEL                  1
#define AP_IDLE_TIMEOUT_MS          180000 // with nobody joined, it turns itself off; 0 = never

// Joining a home network, only while an update runs.
#define STA_ENABLED                 1
#define STA_CONNECT_TIMEOUT_MS      20000  // DHCP included, on a busy network

// --- Updates ---------------------------------------------------------------
// Needs two app slots to flash between (partitions_malwarium.csv).
#define UPDATE_ENABLED              1
// How long a new image has to stay up before it is kept. Losing power sooner puts the old one back,
// which is the safe way to be wrong.
#define OTA_PROVE_MS                20000
// Where a device looks for updates, unless its setup page has stored another. A FORK MUST CHANGE
// THIS, or its devices take this project's firmware. Empty means there is nowhere to look, and
// UPDATES says so. tools/serve_updates.sh shows how to set it for one build.
#ifndef UPDATE_MANIFEST_URL
#  define UPDATE_MANIFEST_URL       "https://antvena.github.io/Malwarium/manifest.json"
#endif

// --- Storage ---------------------------------------------------------------
// The save has a partition of its own: it outgrew the stock 20KB one.
#define NVS_NAMESPACE           "malwarium"
#define NVS_SAVE_KEY            "save"
#define NVS_SAVE_PARTITION      "malsave"
#define NVS_SAVE_PARTITION_BYTES (256u * 1024u)   // as partitions_malwarium.csv has it

// The home network and the update source are the device's and not the pet's, so each is outside the
// save and a Factory Reset leaves them. The password is stored as plain text.
#define NVS_WIFI_NAMESPACE      "malwifi"
#define NVS_WIFI_SSID_KEY       "ssid"
#define NVS_WIFI_PASS_KEY       "pass"
#define NVS_UPDATE_NAMESPACE    "malupd"
#define NVS_UPDATE_URL_KEY      "manifest"

#endif // BOARD_WAVESHARE_S3_154

// A board leaves out the features it has no hardware for.
#ifndef HAS_BACKLIGHT_PWM
#  define HAS_BACKLIGHT_PWM      0
#endif
#ifndef AP_ENABLED
#  define AP_ENABLED             0
#endif
#ifndef NET_SNIFF_ENABLED
#  define NET_SNIFF_ENABLED      0
#endif
#ifndef LINK_ENABLED
#  define LINK_ENABLED           0
#endif
#ifndef STA_ENABLED
#  define STA_ENABLED            0
#endif
#ifndef UPDATE_ENABLED
#  define UPDATE_ENABLED         0
#endif
#ifndef USB_KEEPS_AWAKE
#  define USB_KEEPS_AWAKE        0
#endif

#if UPDATE_ENABLED && !STA_ENABLED
#  error "UPDATE_ENABLED needs STA_ENABLED, the only way to fetch a manifest."
#endif
#if (PIN_BTN_A < 0) || (PIN_BTN_B < 0) || (PIN_BTN_C < 0)
#  error "The game needs all three buttons. tools/pin_finder.ino finds their pins."
#endif
