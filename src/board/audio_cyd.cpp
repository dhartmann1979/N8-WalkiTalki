// Ton am CYD (ESP32):
//   Lautsprecher: Anschluss „SPEAK“ hängt über einen kleinen Verstärker an GPIO 26 = interner DAC 2.
//                 Ausgegeben wird über I2S0 im DAC-Modus mit 8 kHz.
//   Mikrofon:     hat das CYD nicht. Mit CYD_MIC=1 wird ein I2S-Mikrofon (INMP441) an I2S1 erwartet:
//                 CYD 2,8": SCK 22, WS 27, SD 35 (Stecker CN1 und P3), L/R an GND, VDD an 3,3 V.
#if defined(BOARD_CYD)

#include <Arduino.h>
#include <driver/dac.h>
#include <driver/i2s.h>

#include "audio_common.h"
#include "board.h"

#ifndef CYD_MIC
#define CYD_MIC 0
#endif
#ifndef CYD_MIC_SCK
#define CYD_MIC_SCK 22
#endif
#ifndef CYD_MIC_WS
#define CYD_MIC_WS 27
#endif
#ifndef CYD_MIC_SD
#define CYD_MIC_SD 35
#endif

static void spk_write(const int16_t *mono, int n) {
    /* DAC-Modus: vorzeichenlos, nur das obere Byte zählt; beide Kanäle belegen */
    static uint16_t st[AUDIO_CHUNK * 2];
    for (int i = 0; i < n; i++) st[2 * i] = st[2 * i + 1] = (uint16_t)(mono[i] + 32768);
    size_t wr;
    i2s_write(I2S_NUM_0, st, n * 4, &wr, portMAX_DELAY);
}

#if CYD_MIC
static AudioDecim2 decim;

/* Beide Kanäle lesen und den nehmen, der Signal trägt: je nach ESP-IDF-Fassung und L/R-Pin
 * landet das INMP441 links oder rechts. */
static int mic_read(int16_t *mono, int max) {
    static int32_t raw[AUDIO_CHUNK * 4];
    static int32_t m[AUDIO_CHUNK * 2];
    static uint32_t lvl[2], log_at;
    static int use_ch, pk[2];
    if (max > AUDIO_CHUNK) max = AUDIO_CHUNK;
    size_t rd = 0;
    i2s_read(I2S_NUM_1, raw, max * 2 * 8, &rd, portMAX_DELAY);
    int frames = (int)(rd / 8);
    uint32_t sum[2] = {0, 0};
    for (int i = 0; i < frames; i++)
        for (int c = 0; c < 2; c++) {
            int32_t v = raw[2 * i + c] >> 14;  /* 24 Bit links ausgerichtet → 16 Bit, etwas angehoben */
            raw[2 * i + c] = v;
            int a = v < 0 ? -v : v;
            sum[c] += a;
            if (a > pk[c]) pk[c] = a;
        }
    for (int c = 0; c < 2; c++) lvl[c] = lvl[c] - lvl[c] / 64 + (frames ? sum[c] / frames : 0);
    if (lvl[use_ch ^ 1] > lvl[use_ch] * 2) use_ch ^= 1;
    for (int i = 0; i < frames; i++) m[i] = raw[2 * i + use_ch];
    if (millis() - log_at > 10000) {
        log_at = millis();
        Serial.printf("Mikrofon: Spitze links %d, rechts %d, benutzt %s\n", pk[0], pk[1], use_ch ? "rechts" : "links");
        pk[0] = pk[1] = 0;
    }
    return decim.run(m, frames, mono, 1);
}
#endif

static audio_hw_t hw = {spk_write, NULL, NULL};

int board_audio_raw_rate(void) { return 0; }
int board_audio_mic_quality(void) { return -1; }
void board_audio_mic_quality_reset(void) {}
int board_audio_mic_clock(int set) {
    (void)set;
    return -1;
}
void board_audio_mic_info(char *buf, int n) { snprintf(buf, n, "%s", board_audio_has_mic() ? "INMP441 (I2S) · 8 kHz" : "keins"); }

bool board_audio_init(void) {
    i2s_config_t spk = {};
    spk.mode = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_TX | I2S_MODE_DAC_BUILT_IN);
    spk.sample_rate = AUDIO_RATE;
    spk.bits_per_sample = I2S_BITS_PER_SAMPLE_16BIT;
    spk.channel_format = I2S_CHANNEL_FMT_RIGHT_LEFT;
    spk.communication_format = I2S_COMM_FORMAT_STAND_MSB;
    spk.intr_alloc_flags = ESP_INTR_FLAG_LEVEL1;
    spk.dma_buf_count = 6;
    spk.dma_buf_len = AUDIO_CHUNK;
    spk.tx_desc_auto_clear = true;
    if (i2s_driver_install(I2S_NUM_0, &spk, 0, NULL) != ESP_OK) return false;
    i2s_set_pin(I2S_NUM_0, NULL);
    i2s_set_dac_mode(I2S_DAC_CHANNEL_LEFT_EN);  /* GPIO 26 */

#if CYD_MIC
    i2s_config_t mc = {};
    mc.mode = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_RX);
    mc.sample_rate = 16000;
    mc.bits_per_sample = I2S_BITS_PER_SAMPLE_32BIT;
    mc.channel_format = I2S_CHANNEL_FMT_RIGHT_LEFT;
    mc.communication_format = I2S_COMM_FORMAT_STAND_I2S;
    mc.intr_alloc_flags = ESP_INTR_FLAG_LEVEL1;
    mc.dma_buf_count = 4;
    mc.dma_buf_len = AUDIO_CHUNK * 2;
    mc.use_apll = false;
    if (i2s_driver_install(I2S_NUM_1, &mc, 0, NULL) == ESP_OK) {
        i2s_pin_config_t mp = {};
        mp.mck_io_num = I2S_PIN_NO_CHANGE;
        mp.bck_io_num = CYD_MIC_SCK;
        mp.ws_io_num = CYD_MIC_WS;
        mp.data_out_num = I2S_PIN_NO_CHANGE;
        mp.data_in_num = CYD_MIC_SD;
        i2s_set_pin(I2S_NUM_1, &mp);
        hw.mic_read = mic_read;
    }
#endif
    audio_start(&hw);
    Serial.printf("Ton: Lautsprecher an GPIO 26, Mikrofon %s\n", hw.mic_read ? "I2S (INMP441)" : "keins");
    return true;
}

#endif  // BOARD_CYD
