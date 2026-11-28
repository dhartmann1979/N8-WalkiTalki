// SD-Karte: einhängen unter /sd, Größe, Formatieren.
//   T-Deck / T-Deck Plus: am SPI-Bus des Displays (SPI2, ESP-IDF-Treiber), CS 39
//   T-Deck Pro:           am SPI-Bus des E-Papers (Arduino-SPI), CS 48
//   CYD:                  eigener Bus VSPI (SCK 18, MISO 19, MOSI 23), CS 5
//   T-Embed CC1101:       am SPI-Bus des Displays (SPI2: SCK 11, MISO 10, MOSI 9), CS 13
//   T-Embed (ältere):     eigener Bus SPI3 (SCK 40, MISO 38, MOSI 41), CS 39
// Danach gehen alle Dateizugriffe über /sd (fopen, opendir …), egal welcher Treiber dahinter steckt.
#if defined(ARDUINO)

#include <Arduino.h>

#include "board.h"

#if defined(BOARD_TDECK) || defined(BOARD_TEMBED)
/* ---------------------------------------------------------------- ESP-IDF sdspi */
#include <driver/sdspi_host.h>
#include <esp_vfs_fat.h>
#include <sdmmc_cmd.h>

#include "diskio_impl.h"
#include "diskio_sdmmc.h"
#include "ff.h"

static sdmmc_card_t *card;

#if defined(BOARD_TEMBED)
/* CC1101: Karte hängt am Display-Bus (schon eingerichtet). Ältere: eigener Bus, hier einrichten. */
static spi_host_device_t sd_host(int *cs) {
    if (board_tembed_cc1101()) {
        *cs = 13;
        return SPI2_HOST;
    }
    *cs = 39;
    static bool bus;
    if (!bus) {
        spi_bus_config_t b = {};
        b.sclk_io_num = 40;
        b.mosi_io_num = 41;
        b.miso_io_num = 38;
        b.quadwp_io_num = -1;
        b.quadhd_io_num = -1;
        b.max_transfer_sz = 4096;
        esp_err_t e = spi_bus_initialize(SPI3_HOST, &b, SPI_DMA_CH_AUTO);
        bus = e == ESP_OK || e == ESP_ERR_INVALID_STATE;
        if (!bus) Serial.printf("SD: SPI-Bus nicht eingerichtet (%s)\n", esp_err_to_name(e));
    }
    return SPI3_HOST;
}
#else
static spi_host_device_t sd_host(int *cs) {
    *cs = 39;
    return SPI2_HOST;
}
#endif

bool board_sd_mount(void) {
    if (card) return true;
    int cs;
    spi_host_device_t h = sd_host(&cs);
    pinMode(cs, OUTPUT);
    digitalWrite(cs, HIGH);
    sdmmc_host_t host = SDSPI_HOST_DEFAULT();
    host.slot = h;
    host.max_freq_khz = 20000;
    sdspi_device_config_t dev = SDSPI_DEVICE_CONFIG_DEFAULT();
    dev.gpio_cs = (gpio_num_t)cs;
    dev.host_id = h;
    esp_vfs_fat_sdmmc_mount_config_t mc = {};
    mc.format_if_mount_failed = false;
    mc.max_files = 4;
    mc.allocation_unit_size = 16 * 1024;
    esp_err_t e = esp_vfs_fat_sdspi_mount("/sd", &host, &dev, &mc, &card);
    if (e != ESP_OK) {
        card = NULL;
        Serial.printf("SD: keine Karte (%s)\n", esp_err_to_name(e));
        return false;
    }
    return true;
}

void board_sd_unmount(void) {
    if (card) esp_vfs_fat_sdcard_unmount("/sd", card);
    card = NULL;
}

static bool drive(char *drv) {
    if (!card) return false;
    BYTE pdrv = ff_diskio_get_pdrv_card(card);
    if (pdrv == 0xFF) return false;
    drv[0] = (char)('0' + pdrv);
    drv[1] = ':';
    drv[2] = 0;
    return true;
}

bool board_sd_size(uint64_t *total, uint64_t *used, const char **type) {
    char drv[3];
    if (!drive(drv)) return false;
    FATFS *fs;
    DWORD fre;
    if (f_getfree(drv, &fre, &fs) != FR_OK) return false;
#if FF_MAX_SS != FF_MIN_SS
    uint64_t clust = (uint64_t)fs->csize * fs->ssize;
#else
    uint64_t clust = (uint64_t)fs->csize * FF_MAX_SS;
#endif
    *total = (uint64_t)(fs->n_fatent - 2) * clust;
    *used = *total - (uint64_t)fre * clust;
    if (type) *type = (card->ocr & (1UL << 30)) ? "SDHC/SDXC" : "SD";
    return true;
}

bool board_sd_format(void) {
    char drv[3];
    if (!drive(drv)) return false;
    void *work = malloc(4096);
    if (!work) return false;
#if defined(FF_DEFINED) && FF_DEFINED >= 86631
    const MKFS_PARM opt = {(BYTE)FM_ANY, 0, 0, 0, 16 * 1024};
    FRESULT r = f_mkfs(drv, &opt, work, 4096);
#else
    FRESULT r = f_mkfs(drv, FM_ANY, 16 * 1024, work, 4096);
#endif
    free(work);
    board_sd_unmount();
    bool ok = board_sd_mount();
    Serial.printf("SD: formatieren %s (%d)\n", r == FR_OK ? "ok" : "fehlgeschlagen", (int)r);
    return r == FR_OK && ok;
}

#elif defined(BOARD_TDECK_PRO) || defined(BOARD_CYD)
/* ---------------------------------------------------------------- Arduino-SD */
#include <FS.h>
#include <SD.h>
#include <SPI.h>

#include "ff.h"
#include "sd_diskio.h"

#if defined(BOARD_TDECK_PRO)
#define SD_CS 48
static SPIClass &sd_spi(void) { return SPI; }  /* schon vom E-Paper eingerichtet */
#else
#define SD_CS 5
static SPIClass &sd_spi(void) {
    static SPIClass *s;
    if (!s) {
        s = new SPIClass(VSPI);
        s->begin(18, 19, 23, SD_CS);
    }
    return *s;
}
#endif
#define SD_HZ 20000000

static bool mounted;

bool board_sd_mount(void) {
    if (mounted) return true;
    mounted = SD.begin(SD_CS, sd_spi(), SD_HZ, "/sd", 4, false) && SD.cardType() != CARD_NONE;
    if (!mounted) {
        SD.end();
        Serial.println("SD: keine Karte");
    }
    return mounted;
}

void board_sd_unmount(void) {
    if (mounted) SD.end();
    mounted = false;
}

bool board_sd_size(uint64_t *total, uint64_t *used, const char **type) {
    if (!mounted) return false;
    *total = SD.totalBytes();
    *used = SD.usedBytes();
    if (type) {
        uint8_t t = SD.cardType();
        *type = t == CARD_SDHC ? "SDHC/SDXC" : (t == CARD_SD ? "SD" : (t == CARD_MMC ? "MMC" : "?"));
    }
    return true;
}

bool board_sd_format(void) {
    board_sd_unmount();
    uint8_t pdrv = sdcard_init(SD_CS, &sd_spi(), SD_HZ);
    if (pdrv == 0xFF) return false;
    char drv[3] = {(char)('0' + pdrv), ':', 0};
    void *work = malloc(4096);
    FRESULT r = FR_NOT_ENOUGH_CORE;
    if (work) {
#if defined(FF_DEFINED) && FF_DEFINED >= 86631
        const MKFS_PARM opt = {(BYTE)FM_ANY, 0, 0, 0, 16 * 1024};
        r = f_mkfs(drv, &opt, work, 4096);
#else
        r = f_mkfs(drv, FM_ANY, 16 * 1024, work, 4096);
#endif
        free(work);
    }
    sdcard_uninit(pdrv);
    bool ok = board_sd_mount();
    Serial.printf("SD: formatieren %s (%d)\n", r == FR_OK ? "ok" : "fehlgeschlagen", (int)r);
    return r == FR_OK && ok;
}

#else
/* ---------------------------------------------------------------- ohne Kartenleser */
bool board_sd_mount(void) { return false; }
void board_sd_unmount(void) {}
bool board_sd_size(uint64_t *, uint64_t *, const char **) { return false; }
bool board_sd_format(void) { return false; }
#endif

#endif  // ARDUINO
