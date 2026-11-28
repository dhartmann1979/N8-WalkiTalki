// Ton am LilyGO T-Deck / T-Deck Plus:
//   Lautsprecher: MAX98357A an I2S0 (BCK 7, WS 5, DOUT 6)
//   Mikrofon:     ES7210 (I2C 0x40) an I2S1 (MCLK 48, SCK 47, LRCK 21, DIN 14), MCLK 2,048 MHz
// Beide laufen mit 8 kHz – der Rate von FRN –, damit nichts umgerechnet werden muss.
// Die ES7210-Einstellungen folgen dem Espressif-Treiber (esp-adf, es7210.c).
#if defined(BOARD_TDECK)

#include <Arduino.h>
#include <Wire.h>
#include <driver/i2s.h>

#include "board.h"

#define PIN_SPK_BCK   7
#define PIN_SPK_WS    5
#define PIN_SPK_DOUT  6
#define PIN_MIC_MCLK  48
#define PIN_MIC_SCK   47
#define PIN_MIC_LRCK  21
#define PIN_MIC_DIN   14
#define ES7210_ADDR   0x40
#define RATE          8000
#define CHUNK         160            /* 20 ms */

/* ---------------------------------------------------------------- Ringpuffer (1 Schreiber, 1 Leser) */

template <int N> struct Ring {
    int16_t d[N];
    volatile uint32_t w = 0, r = 0;
    int used() const { return (int)(w - r); }
    int put(const int16_t *s, int n) {
        int free_ = N - used();
        if (n > free_) n = free_;
        for (int i = 0; i < n; i++) d[(w + i) % N] = s[i];
        w += n;
        return n;
    }
    int get(int16_t *s, int n) {
        int u = used();
        if (n > u) n = u;
        for (int i = 0; i < n; i++) s[i] = d[(r + i) % N];
        r += n;
        return n;
    }
    void clear() { r = w; }
};

static Ring<8000> play_ring;   /* 1 s */
static Ring<4000> rec_ring;    /* 0,5 s */
static volatile bool mic_on, playing;
static volatile int volume = 80, mic_gain = 60;
static bool have_mic;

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
    /* Takt: MCLK 2,048 MHz (256 × 8 kHz, mehr kann der I2S-Treiber bei 8 kHz nicht) wird im ES7210
     * verdoppelt; danach wie in es7210.c für 4,096 MHz → 8 kHz: adc_div 1, dll 1, osr 0x20.
     * LRCK-Teiler 0x100 bezieht sich auf die äußere MCLK: 2,048 MHz / 256 = 8 kHz. */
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

/* ---------------------------------------------------------------- Tasks */

static void speaker_task(void *) {
    static int16_t mono[CHUNK];
    static int16_t st[CHUNK * 2];
    for (;;) {
        /* Erst ab 300 ms Vorrat losspielen, damit Netzwerk-Schwankungen nicht stottern */
        if (!playing && play_ring.used() >= 2400) playing = true;
        int n = playing ? play_ring.get(mono, CHUNK) : 0;
        if (n < CHUNK) {
            memset(mono + n, 0, (CHUNK - n) * 2);
            if (n == 0) playing = false;
        }
        int v = volume;
        for (int i = 0; i < CHUNK; i++) {
            int32_t s = (int32_t)mono[i] * v / 100;
            st[2 * i] = st[2 * i + 1] = (int16_t)s;
        }
        size_t wr;
        i2s_write(I2S_NUM_0, st, sizeof st, &wr, portMAX_DELAY);
    }
}

static void mic_task(void *) {
    static int16_t st[CHUNK * 2];
    static int16_t mono[CHUNK];
    for (;;) {
        size_t rd = 0;
        i2s_read(I2S_NUM_1, st, sizeof st, &rd, portMAX_DELAY);
        if (!mic_on) continue;
        int frames = (int)(rd / 4);
        int g = 1 + mic_gain / 10;  /* 1×…11× zusätzlich zur Verstärkung im ES7210 */
        for (int i = 0; i < frames; i++) {
            int32_t s = ((int32_t)st[2 * i] + st[2 * i + 1]) / 2 * g;
            mono[i] = (int16_t)(s > 32767 ? 32767 : (s < -32768 ? -32768 : s));
        }
        rec_ring.put(mono, frames);
    }
}

/* ---------------------------------------------------------------- Schnittstelle */

bool board_audio_init(void) {
    i2s_config_t spk = {};
    spk.mode = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_TX);
    spk.sample_rate = RATE;
    spk.bits_per_sample = I2S_BITS_PER_SAMPLE_16BIT;
    spk.channel_format = I2S_CHANNEL_FMT_RIGHT_LEFT;
    spk.communication_format = I2S_COMM_FORMAT_STAND_I2S;
    spk.intr_alloc_flags = ESP_INTR_FLAG_LEVEL1;
    spk.dma_buf_count = 6;
    spk.dma_buf_len = CHUNK;
    spk.tx_desc_auto_clear = true;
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
    mc.sample_rate = RATE;
    mc.bits_per_sample = I2S_BITS_PER_SAMPLE_16BIT;
    mc.channel_format = I2S_CHANNEL_FMT_RIGHT_LEFT;
    mc.communication_format = I2S_COMM_FORMAT_STAND_I2S;
    mc.intr_alloc_flags = ESP_INTR_FLAG_LEVEL1;
    mc.dma_buf_count = 6;
    mc.dma_buf_len = CHUNK;
    mc.use_apll = false;
    mc.mclk_multiple = I2S_MCLK_MULTIPLE_256;  /* 8 kHz × 256 = 2,048 MHz */
    if (i2s_driver_install(I2S_NUM_1, &mc, 0, NULL) == ESP_OK) {
        i2s_pin_config_t mp = {};
        mp.mck_io_num = PIN_MIC_MCLK;
        mp.bck_io_num = PIN_MIC_SCK;
        mp.ws_io_num = PIN_MIC_LRCK;
        mp.data_out_num = I2S_PIN_NO_CHANGE;
        mp.data_in_num = PIN_MIC_DIN;
        i2s_set_pin(I2S_NUM_1, &mp);
        delay(10);  /* MCLK muss laufen, bevor der ES7210 eingestellt wird */
        have_mic = es7210_init();
    }

    xTaskCreatePinnedToCore(speaker_task, "spk", 3072, NULL, 5, NULL, 0);
    if (have_mic) xTaskCreatePinnedToCore(mic_task, "mic", 3072, NULL, 5, NULL, 0);
    Serial.printf("Ton: Lautsprecher an, Mikrofon %s\n", have_mic ? "an (ES7210)" : "nicht gefunden");
    return true;
}

void board_audio_play(const int16_t *pcm, int n) { play_ring.put(pcm, n); }

void board_audio_mic(bool on) {
    if (on) rec_ring.clear();
    mic_on = on;
}

int board_audio_record(int16_t *pcm, int max) { return rec_ring.get(pcm, max); }

void board_audio_volume(uint8_t p) { volume = p > 100 ? 100 : p; }
void board_audio_mic_gain(uint8_t p) { mic_gain = p > 100 ? 100 : p; }

#endif  // BOARD_TDECK
