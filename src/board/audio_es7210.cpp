// Ton an LilyGO T-Deck, T-Deck Plus und T-Embed (gleiche Pins):
//   Lautsprecher: MAX98357A an I2S0 (BCK 7, WS 5, DOUT 6), 8 kHz – die Rate von FRN
//   Mikrofon:     ES7210 (I2C 0x40) an I2S1 (MCLK 48, SCK 47, LRCK 21, DIN 14)
// Das Mikrofon läuft mit 16 kHz und MCLK 4,096 MHz (256 × 16 kHz) – so wie im Beispiel von LilyGO
// und in der Takttabelle von Espressif (esp-bsp, es7210.c). Danach wird auf 8 kHz heruntergerechnet.
#if defined(BOARD_TDECK) || defined(BOARD_TEMBED)

#include <Arduino.h>
#include <Wire.h>
#include <driver/i2s.h>

#include "audio_common.h"
#include "board.h"

#define PIN_SPK_BCK   7
#define PIN_SPK_WS    5
#define PIN_SPK_DOUT  6
#define PIN_MIC_MCLK  48
#define PIN_MIC_SCK   47
#define PIN_MIC_LRCK  21
#define PIN_MIC_DIN   14
#define ES7210_ADDR   0x40
#define MIC_RATE      16000

static bool have_mic;
static AudioDecim2 decim;

/* ---------------------------------------------------------------- ES7210 */

static void es_w(uint8_t reg, uint8_t v) {
    Wire.beginTransmission(ES7210_ADDR);
    Wire.write(reg);
    Wire.write(v);
    Wire.endTransmission();
}

static uint8_t es_r(uint8_t reg) {
    Wire.beginTransmission(ES7210_ADDR);
    Wire.write(reg);
    Wire.endTransmission(false);
    Wire.requestFrom(ES7210_ADDR, 1);
    return Wire.available() ? Wire.read() : 0;
}

static void es_bits(uint8_t reg, uint8_t mask, uint8_t val) { es_w(reg, (es_r(reg) & ~mask) | (val & mask)); }

static bool es7210_init(void) {
    Wire.beginTransmission(ES7210_ADDR);
    if (Wire.endTransmission() != 0) return false;
    es_w(0x00, 0xFF);  /* Reset */
    es_w(0x00, 0x41);
    es_w(0x01, 0x1F);  /* Takte aus */
    es_w(0x09, 0x30);  /* Zeitsteuerung */
    es_w(0x0A, 0x30);
    es_w(0x23, 0x2A);  /* Hochpass ADC1/2 */
    es_w(0x22, 0x0A);
    es_w(0x20, 0x0A);  /* Hochpass ADC3/4 */
    es_w(0x21, 0x2A);
    es_bits(0x08, 0x01, 0x00);  /* Slave: Takt kommt vom ESP32 */
    es_w(0x40, 0xC3);  /* Analog: VMID */
    es_w(0x41, 0x70);  /* Mikrofon-Vorspannung 1/2 */
    es_w(0x42, 0x70);  /* Mikrofon-Vorspannung 3/4 */
    /* Takt aus der Tabelle in es7210.c: MCLK 4,096 MHz → 16 kHz: adc_div 1, dll 1, doubler 1, osr 0x20, lrck 0x100 */
    es_w(0x07, 0x20);
    es_w(0x02, 0x01 | (1 << 6) | (1 << 7));
    es_w(0x04, 0x01);
    es_w(0x05, 0x00);
    /* Format: I2S, 16 Bit */
    es_w(0x11, 0x60);
    es_w(0x12, 0x00);
    /* Mikrofone 1 und 2 einschalten, Verstärkung ~24 dB */
    for (int i = 0; i < 4; i++) es_bits(0x43 + i, 0x10, 0x00);
    es_w(0x4B, 0xFF);
    es_w(0x4C, 0xFF);
    es_bits(0x01, 0x0B, 0x00);
    es_w(0x4B, 0x00);
    es_bits(0x43, 0x1F, 0x10 | 8);
    es_bits(0x44, 0x1F, 0x10 | 8);
    /* Start */
    es_w(0x01, 0x14);  /* Takte ADC1/2 an, ADC3/4 aus */
    es_w(0x06, 0x00);  /* Einschalten */
    es_w(0x40, 0x42);
    es_w(0x47, 0x08);
    es_w(0x48, 0x08);
    es_w(0x49, 0x08);
    es_w(0x4A, 0x08);
    es_w(0x00, 0x71);
    es_w(0x00, 0x41);
    return true;
}

/* ---------------------------------------------------------------- Lesen und Schreiben */

static void spk_write(const int16_t *mono, int n) {
    static int16_t st[AUDIO_CHUNK * 2];
    for (int i = 0; i < n; i++) st[2 * i] = st[2 * i + 1] = mono[i];
    size_t wr;
    i2s_write(I2S_NUM_0, st, n * 4, &wr, portMAX_DELAY);
}

static int mic_read(int16_t *mono, int max) {
    static int16_t st[AUDIO_CHUNK * 4];   /* 2 × so viele Samples (16 kHz), stereo */
    static int32_t m[AUDIO_CHUNK * 2];
    if (max > AUDIO_CHUNK) max = AUDIO_CHUNK;
    size_t rd = 0;
    i2s_read(I2S_NUM_1, st, max * 2 * 4, &rd, portMAX_DELAY);
    int frames = (int)(rd / 4);
    for (int i = 0; i < frames; i++) m[i] = ((int32_t)st[2 * i] + st[2 * i + 1]) / 2;
    return decim.run(m, frames, mono, 1);
}

static audio_hw_t hw = {spk_write, NULL};

/* ---------------------------------------------------------------- Schnittstelle */

bool board_audio_init(void) {
    i2s_config_t spk = {};
    spk.mode = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_TX);
    spk.sample_rate = AUDIO_RATE;
    spk.bits_per_sample = I2S_BITS_PER_SAMPLE_16BIT;
    spk.channel_format = I2S_CHANNEL_FMT_RIGHT_LEFT;
    spk.communication_format = I2S_COMM_FORMAT_STAND_I2S;
    spk.intr_alloc_flags = ESP_INTR_FLAG_LEVEL1;
    spk.dma_buf_count = 6;
    spk.dma_buf_len = AUDIO_CHUNK;
    spk.tx_desc_auto_clear = true;
    BOOT_LOG("Ton: Lautsprecher …");
    if (i2s_driver_install(I2S_NUM_0, &spk, 0, NULL) != ESP_OK) return false;
    i2s_pin_config_t sp = {};
    sp.mck_io_num = I2S_PIN_NO_CHANGE;
    sp.bck_io_num = PIN_SPK_BCK;
    sp.ws_io_num = PIN_SPK_WS;
    sp.data_out_num = PIN_SPK_DOUT;
    sp.data_in_num = I2S_PIN_NO_CHANGE;
    i2s_set_pin(I2S_NUM_0, &sp);

    i2s_config_t mc = {};
    mc.mode = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_RX);
    mc.sample_rate = MIC_RATE;
    mc.bits_per_sample = I2S_BITS_PER_SAMPLE_16BIT;
    mc.channel_format = I2S_CHANNEL_FMT_RIGHT_LEFT;
    mc.communication_format = I2S_COMM_FORMAT_STAND_I2S;
    mc.intr_alloc_flags = ESP_INTR_FLAG_LEVEL1;
    mc.dma_buf_count = 6;
    mc.dma_buf_len = AUDIO_CHUNK * 2;
    mc.use_apll = false;
    mc.mclk_multiple = I2S_MCLK_MULTIPLE_256;  /* 16 kHz × 256 = 4,096 MHz */
    if (i2s_driver_install(I2S_NUM_1, &mc, 0, NULL) == ESP_OK) {
        i2s_pin_config_t mp = {};
        mp.mck_io_num = PIN_MIC_MCLK;
        mp.bck_io_num = PIN_MIC_SCK;
        mp.ws_io_num = PIN_MIC_LRCK;
        mp.data_out_num = I2S_PIN_NO_CHANGE;
        mp.data_in_num = PIN_MIC_DIN;
        i2s_set_pin(I2S_NUM_1, &mp);
        delay(10);  /* MCLK muss laufen, bevor der ES7210 eingestellt wird */
        BOOT_LOG("Ton: Mikrofon (ES7210) …");
        have_mic = es7210_init();
    }

    if (have_mic) hw.mic_read = mic_read;
    audio_start(&hw);
    Serial.printf("Ton: Lautsprecher an, Mikrofon %s\n", have_mic ? "an (ES7210)" : "nicht gefunden");
    return true;
}

#endif  // BOARD_TDECK || BOARD_TEMBED
