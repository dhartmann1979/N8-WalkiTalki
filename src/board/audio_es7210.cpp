// Ton an LilyGO T-Deck, T-Deck Plus und T-Embed (gleiche Pins):
//   Lautsprecher: MAX98357A an I2S0 (BCK 7, WS 5, DOUT 6), 8 kHz – die Rate von FRN
//   Mikrofon:     ES7210 (I2C 0x40) an I2S1 (MCLK 48, SCK 47, LRCK 21, DIN 14)
// Das Mikrofon läuft mit 16 kHz und MCLK 4,096 MHz (256 × 16 kHz) – so wie im Beispiel von LilyGO
// und in der Takttabelle von Espressif (esp-bsp, es7210.c). Danach wird auf 8 kHz heruntergerechnet.
#if defined(BOARD_TDECK) || defined(BOARD_TEMBED)

#include <Arduino.h>
#include <Wire.h>
#include <driver/i2s.h>
#include <driver/gpio.h>
#include <esp_rom_gpio.h>
#include <soc/i2s_periph.h>

#include "audio_common.h"
#include "audio_pdm.h"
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
static bool clk_inv;  /* Takt zum ES7210 umgedreht: er schiebt die Bits an der anderen Flanke heraus */
/* Güte der Bits (siehe board_audio_mic_quality) */
static volatile uint32_t q_sum, q_n;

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

/* Genau die Abfolge aus LilyGOs Beispiel (examples/Microphone, lib/es7210): es7210_adc_init mit
 * allen vier Eingängen, es7210_adc_config_i2s (16 Bit, I2S, 16 kHz), Verstärkung MIC1/2 0 dB und
 * MIC3/4 37,5 dB, dann es7210_adc_ctrl_state(START). Das Mikrofon des T-Deck hängt nicht an MIC1/2;
 * die frühere Fassung hatte nur diese beiden eingeschaltet und die Takte für ADC3/4 abgestellt. */
static bool es7210_init(void) {
    Wire.beginTransmission(ES7210_ADDR);
    if (Wire.endTransmission() != 0) return false;
    /* es7210_adc_init */
    es_w(0x00, 0xFF);  /* Reset */
    es_w(0x00, 0x41);
    es_w(0x01, 0x1F);  /* Takte aus */
    es_w(0x09, 0x30);  /* Zeitsteuerung Chip */
    es_w(0x0A, 0x30);  /* Zeitsteuerung Einschalten */
    /* Slave: an 0x08 nichts ändern */
    es_w(0x40, 0xC3);  /* Analog: VDDA 3,3 V, VMID 5 kΩ */
    es_w(0x41, 0x70);  /* Vorspannung MIC1/2 2,87 V */
    es_w(0x42, 0x70);  /* Vorspannung MIC3/4 2,87 V */
    es_w(0x07, 0x20);
    es_w(0x02, 0xC1);
    /* es7210_config_sample: MCLK 4,096 MHz, 16 kHz → adc_div 1, doubler 1, dll 1, osr 0x20, lrck 0x0100 */
    es_w(0x02, 0x01 | (1 << 6) | (1 << 7));
    es_w(0x07, 0x20);
    es_w(0x04, 0x01);
    es_w(0x05, 0x00);
    /* es7210_mic_select: alle vier */
    for (int i = 0; i < 4; i++) es_bits(0x43 + i, 0x10, 0x00);
    es_w(0x4B, 0xFF);
    es_w(0x4C, 0xFF);
    es_bits(0x01, 0x0B, 0x00);  /* MIC1/2 */
    es_w(0x4B, 0x00);
    es_bits(0x43, 0x10, 0x10);
    es_bits(0x44, 0x10, 0x10);
    es_bits(0x01, 0x15, 0x00);  /* MIC3/4 */
    es_w(0x4C, 0x00);
    es_bits(0x45, 0x10, 0x10);
    es_bits(0x46, 0x10, 0x10);
    for (int i = 0; i < 4; i++) es_bits(0x43 + i, 0x0F, 0);  /* erst 0 dB */
    /* es7210_adc_config_i2s: 16 Bit, I2S, ADC1/2 an SDOUT1, ADC3/4 an SDOUT2 */
    es_bits(0x11, 0xE0, 0x60);
    es_bits(0x11, 0x03, 0x00);
    es_w(0x12, 0x00);
    /* Verstärkung wie bei LilyGO */
    es_bits(0x43, 0x0F, 0);
    es_bits(0x44, 0x0F, 0);
    es_bits(0x45, 0x0F, 14);  /* 37,5 dB */
    es_bits(0x46, 0x0F, 14);
    /* es7210_adc_ctrl_state(START) */
    uint8_t clk = es_r(0x01);
    if (clk == 0x7F || clk == 0xFF) clk = 0x00;
    es_w(0x01, clk);
    es_w(0x06, 0x00);  /* Einschalten */
    es_w(0x47, 0x00);
    es_w(0x48, 0x00);
    es_w(0x49, 0x00);
    es_w(0x4A, 0x00);
    Serial.printf("Ton: ES7210 bereit, Takte 0x%02X, Format 0x%02X, Verstärkung %02X %02X %02X %02X\n", es_r(0x01),
                  es_r(0x11), es_r(0x43), es_r(0x44), es_r(0x45), es_r(0x46));
    return true;
}

/* Verstärkung von MIC3/4 (dort hängt das Mikrofon, wie im LilyGO-Beispiel) in 3-dB-Stufen, höchstens
 * 30 dB (Stufe 10). MIC1/2 bleiben auf 0 dB – sonst rauschen beide Kanäle gleich laut und die
 * Kanalwahl springt hin und her, was jedes Mal knackt. */
static int mic_analog_db(int db) {
    int step = db / 3;
    if (step < 0) step = 0;
    if (step > 10) step = 10;
    es_bits(0x43, 0x0F, 0);
    es_bits(0x44, 0x0F, 0);
    es_bits(0x45, 0x0F, step);
    es_bits(0x46, 0x0F, step);
    Serial.printf("Ton: Mikrofon-Verstärker %d dB\n", step * 3);
    return step * 3;
}

/* ---------------------------------------------------------------- Lesen und Schreiben */

static void spk_write(const int16_t *mono, int n) {
    static int16_t st[AUDIO_CHUNK * 2];
    for (int i = 0; i < n; i++) st[2 * i] = st[2 * i + 1] = mono[i];
    size_t wr;
    i2s_write(I2S_NUM_0, st, n * 4, &wr, portMAX_DELAY);
}

/* Welcher der beiden Kanäle das Mikrofon trägt, hängt von der Verdrahtung ab. Darum wird der
 * Kanal genommen, der über die letzten Sekunden mehr Signal hatte. */
static uint32_t lvl[2];
static int use_ch = 0;

static int mic_read(int16_t *mono, int max) {
    static int16_t st[AUDIO_CHUNK * 4];   /* 2 × so viele Samples (16 kHz), stereo */
    static int32_t m[AUDIO_CHUNK * 2];
    static uint32_t log_at;
    static int pk[2];
    if (max > AUDIO_CHUNK) max = AUDIO_CHUNK;
    size_t rd = 0;
    i2s_read(I2S_NUM_1, st, max * 2 * 4, &rd, portMAX_DELAY);
    int frames = (int)(rd / 4);
    uint32_t sum[2] = {0, 0};
    for (int i = 0; i < frames; i++)
        for (int c = 0; c < 2; c++) {
            int v = abs(st[2 * i + c]);
            sum[c] += v;
            if (v > pk[c]) pk[c] = v;
        }
    for (int c = 0; c < 2; c++) lvl[c] = lvl[c] - lvl[c] / 64 + (frames ? sum[c] / frames : 0);
    audio_raw_tap(st, frames);
    /* Kanal nur wechseln, wenn der andere deutlich (4×) lauter ist, und höchstens alle 2 s */
    static uint32_t switched_at;
    if (lvl[use_ch ^ 1] > lvl[use_ch] * 4 && millis() - switched_at > 2000) {
        use_ch ^= 1;
        switched_at = millis();
        Serial.printf("Mikrofon: Kanal %s\n", use_ch ? "rechts" : "links");
    }
    static uint32_t clips;
    uint32_t qs = 0, qn = 0;
    for (int i = 0; i < frames; i++) {
        m[i] = st[2 * i + use_ch];
        if (m[i] >= 32000 || m[i] <= -32000) clips++;
        /* Bei Signal über ±64 sind die unteren 8 Bit praktisch Rauschen: zwischen Nachbarbits wechselt
         * es im Mittel 3,5-mal. Gehen auf der Datenleitung Wechsel verloren, liegt der Wert deutlich
         * darunter (die kratzigen Aufnahmen vom T-Deck: 1,9). */
        int a = abs(m[i]);
        if (a >= 64 && a < 30000) {
            uint32_t v = (uint32_t)m[i];
            qs += __builtin_popcount((v ^ (v >> 1)) & 0x7F);
            qn++;
        }
    }
    q_sum += qs;
    q_n += qn;
    audio_mic_clips = clips;
    if (millis() - log_at > 10000) {
        log_at = millis();
        Serial.printf("Mikrofon: Spitze links %d %%, rechts %d %%, benutzt %s, übersteuert bisher %u\n",
                      pk[0] * 100 / 32768, pk[1] * 100 / 32768, use_ch ? "rechts" : "links", (unsigned)clips);
        pk[0] = pk[1] = 0;
    }
    return decim.run(m, frames, mono, 1);
}

static audio_hw_t hw = {spk_write, NULL, NULL, 30, 3};

/* ---------------------------------------------------------------- Schnittstelle */

int board_audio_raw_rate(void) { return have_mic ? MIC_RATE : 0; }

int board_audio_mic_quality(void) {
    uint32_t n = q_n;
    return n < 1500 ? -1 : (int)(q_sum * 100 / n);
}
void board_audio_mic_quality_reset(void) {
    q_n = 0;
    q_sum = 0;
}

/* Bittakt (SCK) am Pin umdrehen: der ESP32 tastet weiter an seiner Flanke ab, der ES7210 legt die
 * Bits dann eine halbe Taktperiode früher bzw. später an. */
static void apply_clk(void) {
    esp_rom_gpio_connect_out_signal(PIN_MIC_SCK, i2s_periph_signal[1].m_rx_bck_sig, clk_inv, false);
}
int board_audio_mic_clock(int set) {
    if (!have_mic) return -1;
    if (set >= 0 && (set != 0) != clk_inv) {
        clk_inv = set != 0;
        apply_clk();
        board_audio_mic_quality_reset();
        Serial.printf("Mikrofon: Takt %s\n", clk_inv ? "umgedreht" : "normal");
    }
    return clk_inv ? 1 : 0;
}

void board_audio_mic_info(char *buf, int n) {
#if defined(BOARD_TEMBED)
    if (board_tembed_cc1101()) {
        snprintf(buf, n, "%s", board_audio_has_mic() ? "PDM · 16 kHz → 8 kHz" : "keins");
        return;
    }
#endif
    if (!have_mic) {
        snprintf(buf, n, "nicht gefunden");
        return;
    }
    snprintf(buf, n, "ES7210 · 16 kHz → 8 kHz · Kanal %s · Takt %s", use_ch ? "rechts" : "links",
             clk_inv ? "umgedreht" : "normal");
}

bool board_audio_init(void) {
#if defined(BOARD_TEMBED)
    /* T-Embed CC1101: kein ES7210, sondern I2S-Verstärker und PDM-Mikrofon (LilyGO utilities.h) */
    if (board_tembed_cc1101()) {
        static const audio_pdm_pins_t p = {46, 40, 7, 39, 42};
        return audio_pdm_init(&p, "I2S-Verstärker");
    }
#endif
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

    BOOT_LOG("Ton: Mikrofon (ES7210) …");
    have_mic = es7210_init();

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
    mc.bits_per_chan = I2S_BITS_PER_CHAN_16BIT;
    mc.chan_mask = (i2s_channel_t)(I2S_TDM_ACTIVE_CH0 | I2S_TDM_ACTIVE_CH1);
    if (have_mic && i2s_driver_install(I2S_NUM_1, &mc, 0, NULL) == ESP_OK) {
        i2s_pin_config_t mp = {};
        mp.mck_io_num = PIN_MIC_MCLK;
        mp.bck_io_num = PIN_MIC_SCK;
        mp.ws_io_num = PIN_MIC_LRCK;
        mp.data_out_num = I2S_PIN_NO_CHANGE;
        mp.data_in_num = PIN_MIC_DIN;
        i2s_set_pin(I2S_NUM_1, &mp);
        /* Datenleitung ohne Pull-Widerstände, Takte mit kräftigem Treiber */
        gpio_pullup_dis((gpio_num_t)PIN_MIC_DIN);
        gpio_pulldown_dis((gpio_num_t)PIN_MIC_DIN);
        gpio_set_drive_capability((gpio_num_t)PIN_MIC_SCK, GPIO_DRIVE_CAP_3);
        gpio_set_drive_capability((gpio_num_t)PIN_MIC_LRCK, GPIO_DRIVE_CAP_3);
        if (clk_inv) apply_clk();
        i2s_zero_dma_buffer(I2S_NUM_1);
    } else {
        have_mic = false;
    }

    if (have_mic) {
        hw.mic_read = mic_read;
        hw.mic_analog_db = mic_analog_db;
    }
    audio_start(&hw);
    Serial.printf("Ton: Lautsprecher an, Mikrofon %s\n", have_mic ? "an (ES7210)" : "nicht gefunden");
    return true;
}

#endif  // BOARD_TDECK || BOARD_TEMBED
