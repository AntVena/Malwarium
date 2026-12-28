// sd_esp32.h: device-tier microSD over 4-bit SDIO. Every method is safe with no card in: the card
// is optional, and a board without the SDIO slot gets an inert stub.
//
// WHY THE IDF DRIVER, NOT Arduino SD_MMC: this board's slot has NO external pull-ups on CMD/DAT.
// Arduino core 2.0.x never asks for the SoC's internal ones, and the IDF driver then turns them
// off, so card init never completes with the right pins. Mounting through esp_vfs_fat_sdmmc_mount()
// lets us set the flag, as core 3.x does. Files are then plain stdio on /sdcard.
#pragma once

#include <cstdint>
#include <cstring>

#include "config.h"
#if defined(__has_include) && __has_include(<sdkconfig.h>)
#  include <sdkconfig.h>          // CONFIG_IDF_TARGET_* (device build only)
#endif

// The GPIO-matrix SDMMC host is the ESP32-S3's alone. Gated on the build TARGET and not the board
// macro, which build flags can override.
#if SD_ENABLED && SD_USE_SDMMC && defined(CONFIG_IDF_TARGET_ESP32S3)
#  define MAL_SD_SDMMC 1
#else
#  define MAL_SD_SDMMC 0
#endif

#if MAL_SD_SDMMC
#  include <Arduino.h>            // Serial (boot logging)
#  include <cstdio>              // POSIX file I/O on the mounted VFS
#  include <cstdlib>             // the format's FatFs work buffer
#  include "driver/sdmmc_host.h"
#  include "esp_vfs_fat.h"
#  include "ff.h"                 // f_fdisk / f_mkfs: what format() writes with
#  include "diskio_sdmmc.h"       // ff_diskio_get_pdrv_card (needs ff.h's BYTE first)
#  include "sdmmc_cmd.h"
#endif

namespace mal {

class SdCard {
public:
#if MAL_SD_SDMMC
    // False: no card, wrong pins or a bad card.
    bool begin() { return mount(Unreadable::Report); }

    // Erase the card and lay down FAT32, one partition over the whole of it. Works on a card
    // begin() refused (exFAT, unformatted). Ends remounted, so true means what begin() returning
    // true does. Blocks for a few seconds on a large card.
    //
    // ONLY ON AN OPERATOR'S EXPLICIT ASK (CFG, or the browser flasher's checkbox). No open file
    // handle may survive into it.
    bool format() {
        unmount();
        // This is what registers an unreadable card with FatFs at all: the IDF formats it on the
        // way in. A card that mounted still holds its files, so the pass below runs either way.
        if (!mount(Unreadable::Format)) return false;

        // What the IDF's own format-on-mount does (vfs_fat_sdmmc.c), but for the cluster size.
        const BYTE pdrv = ff_diskio_get_pdrv_card(card_);
        const char drv[3] = {static_cast<char>('0' + pdrv), ':', '\0'};
        constexpr size_t kWork = 4096;
        void* work = std::malloc(kWork);
        FRESULT fr = work ? FR_OK : FR_NOT_ENOUGH_CORE;
        if (pdrv == 0xFF) fr = FR_INVALID_DRIVE;
        if (fr == FR_OK) {
            const DWORD plist[] = {100, 0, 0, 0};   // one partition, the whole card
            fr = f_fdisk(pdrv, plist, work);
        }
        if (fr == FR_OK) {
            // FatFs falls back to FAT16 under 2GB, where FAT32 would have too few clusters to be
            // legal. Core 2.0.x ships FatFs R0.13, whose f_mkfs takes these as arguments and not an
            // MKFS_PARM.
            fr = f_mkfs(drv, static_cast<BYTE>(FM_FAT | FM_FAT32),
                        static_cast<DWORD>(kFormatAllocUnit), work, kWork);
        }
        std::free(work);
        Serial.printf("[sd] format: f_fdisk/f_mkfs -> %d\n", static_cast<int>(fr));

        // f_mkfs invalidated the open volume. Coming back the ordinary way also proves begin()
        // accepts the new one.
        unmount();
        if (fr != FR_OK) {
            lastErr_ = ESP_FAIL;
            return false;
        }
        return begin();
    }

private:
    // An unreadable card is reported and never erased, but for format().
    enum class Unreadable : uint8_t { Report, Format };

    void unmount() {
        if (!card_) return;
        esp_vfs_fat_sdcard_unmount(kMount, card_);
        card_ = nullptr;
        mounted_ = false;
    }

    bool mount(Unreadable policy) {
        if (card_) return true;  // already mounted

        sdmmc_host_t host = SDMMC_HOST_DEFAULT();
        host.slot = SDMMC_HOST_SLOT_1;
        host.max_freq_khz = SDMMC_FREQ_DEFAULT;  // 20 MHz: conservative for init

        sdmmc_slot_config_t slot = SDMMC_SLOT_CONFIG_DEFAULT();
        slot.clk = static_cast<gpio_num_t>(PIN_SD_CLK);
        slot.cmd = static_cast<gpio_num_t>(PIN_SD_CMD);
        slot.d0 = static_cast<gpio_num_t>(PIN_SD_D0);
        slot.d1 = static_cast<gpio_num_t>(PIN_SD_D1);
        slot.d2 = static_cast<gpio_num_t>(PIN_SD_D2);
        slot.d3 = static_cast<gpio_num_t>(PIN_SD_D3);
        slot.width = SD_BUS_WIDTH;  // 4
        // Without it card init never starts on this slot (see the header).
        slot.flags |= SDMMC_SLOT_FLAG_INTERNAL_PULLUP;

        const esp_vfs_fat_mount_config_t mnt = {
            /*format_if_mount_failed=*/policy == Unreadable::Format,
            /*max_files=*/5,
            /*allocation_unit_size=*/kFormatAllocUnit,       // read only when formatting
        };

        host.flags = SDMMC_HOST_FLAG_4BIT;
        lastErr_ = esp_vfs_fat_sdmmc_mount(kMount, &host, &slot, &mnt, &card_);
        if (lastErr_ != ESP_OK) {
            card_ = nullptr;
            // Some slots and cards are fussy in 4-bit and come up in 1-bit.
            host.flags = SDMMC_HOST_FLAG_1BIT;
            slot.width = 1;
            lastErr_ = esp_vfs_fat_sdmmc_mount(kMount, &host, &slot, &mnt, &card_);
        }
        mounted_ = (lastErr_ == ESP_OK);
        if (!mounted_) card_ = nullptr;
        return mounted_;
    }

public:
    // Picks up a card put in after boot. No open file handle may survive into it: unmounting under
    // a live capture would corrupt it, so main.cpp seals that first.
    bool recheck() {
        unmount();
        return begin();
    }

    // Of the last begin(). ESP_FAIL with a card in means its filesystem is not FAT, and the pins
    // are fine.
    const char* lastError() const { return esp_err_to_name(lastErr_); }

    bool mounted() const { return mounted_; }

    // 0 if unmounted.
    uint32_t sizeMB() const {
        if (!mounted_ || !card_) return 0;
        const uint64_t bytes = static_cast<uint64_t>(card_->csd.capacity) *
                               card_->csd.sector_size;
        return static_cast<uint32_t>(bytes / (1024ULL * 1024ULL));
    }

    // Proves the filesystem is usable and not just mounted. Leaves the file behind.
    bool selfTest(const char* path = "/sdcard/malwarium_sd_test.txt") {
        if (!mounted_) return false;
        static const char kPayload[] = "malwarium-sd-ok";
        {
            FILE* f = std::fopen(path, "wb");
            if (!f) return false;
            std::fwrite(kPayload, 1, std::strlen(kPayload), f);
            std::fclose(f);
        }
        char buf[sizeof(kPayload) + 4] = {0};
        {
            FILE* f = std::fopen(path, "rb");
            if (!f) return false;
            const size_t n = std::fread(buf, 1, sizeof(buf) - 1, f);
            buf[n] = '\0';
            std::fclose(f);
        }
        return std::strcmp(buf, kPayload) == 0;
    }

private:
    sdmmc_card_t* card_ = nullptr;
    bool mounted_ = false;
    esp_err_t lastErr_ = ESP_OK;
    static constexpr const char* kMount = "/sdcard";
    // 32KB lays the FAT down in seconds on a 128GB card. The IDF's 0 is one sector a cluster, and
    // minutes.
    static constexpr size_t kFormatAllocUnit = 32 * 1024;
#else
    bool begin() { return false; }
    bool recheck() { return false; }
    bool format() { return false; }
    bool mounted() const { return false; }
    uint32_t sizeMB() const { return 0; }
    bool selfTest(const char* = nullptr) { return false; }
    const char* lastError() const { return "disabled"; }
#endif
};

} // namespace mal
