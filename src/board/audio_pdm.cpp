// Ton mit I2S-Lautsprecher (16 kHz, aus 8 kHz hochgerechnet) und PDM-Mikrofon (16 kHz, auf 8 kHz
// heruntergerechnet). Genutzt vom T-Deck Pro und vom T-Embed CC1101; die Pins kommen vom Gerät.
#if defined(BOARD_TDECK_PRO) || defined(BOARD_TEMBED)

#include <Arduino.h>
#include <driver/i2s.h>

#include "audio_common.h"
#include "audio_pdm.h"
#include "board.h"

static AudioDecim2 decim;

static void spk_write(const int16_t *mono, int n) {
    /* 8 → 16 kHz: zwischen zwei Samples den Mittelwert einfügen; stereo */
    static int16_t st[AUDIO_CHUNK * 4];
    static int16_t prev;
    for (int i = 0; i < n; i++) {
        int16_t mid = (int16_t)(((int32_t)prev + mono[i]) / 2);
        st[4 * i] = st[4 * i + 1] = mid;
        st[4 * i + 2] = st[4 * i + 3] = mono[i];
        prev = mono[i];
    }
    size_t wr;
    i2s_write(I2S_NUM_1, st, n * 8, &wr, portMAX_DELAY);
}

static int mic_read(int16_t *mono, int max) {
    static int16_t raw[AUDIO_CHUNK * 2];
    static int32_t m[AUDIO_CHUNK * 2];
    if (max > AUDIO_CHUNK) max = AUDIO_CHUNK;
    size_t rd = 0;
    i2s_read(I2S_NUM_0, raw, max * 2 * 2, &rd, portMAX_DELAY);
    int n = (int)(rd / 2);
    for (int i = 0; i < n; i++) m[i] = raw[i];
    return decim.run(m, n, mono, 1);
}

static audio_hw_t hw = {NULL, NULL, NULL};

bool audio_pdm_init(const audio_pdm_pins_t *p, const char *spk_name) {
    i2s_config_t spk = {};
    if (p->spk_dout >= 0) {
        spk.mode = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_TX);
        spk.sample_rate = 16000;
        spk.bits_per_sample = I2S_BITS_PER_SAMPLE_16BIT;
        spk.channel_format = I2S_CHANNEL_FMT_RIGHT_LEFT;
        spk.communication_format = I2S_COMM_FORMAT_STAND_I2S;
        spk.intr_alloc_flags = ESP_INTR_FLAG_LEVEL1;
        spk.dma_buf_count = 6;
        spk.dma_buf_len = AUDIO_CHUNK * 2;
        spk.tx_desc_auto_clear = true;
        if (i2s_driver_install(I2S_NUM_1, &spk, 0, NULL) == ESP_OK) {
            i2s_pin_config_t sp = {};
            sp.mck_io_num = I2S_PIN_NO_CHANGE;
            sp.bck_io_num = p->spk_bck;
            sp.ws_io_num = p->spk_lrck;
            sp.data_out_num = p->spk_dout;
            sp.data_in_num = I2S_PIN_NO_CHANGE;
            i2s_set_pin(I2S_NUM_1, &sp);
            hw.spk_write = spk_write;
        }
    }

    i2s_config_t mc = {};
    mc.mode = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_RX | I2S_MODE_PDM);
    mc.sample_rate = 16000;
    mc.bits_per_sample = I2S_BITS_PER_SAMPLE_16BIT;
    mc.channel_format = I2S_CHANNEL_FMT_ONLY_LEFT;
    mc.communication_format = I2S_COMM_FORMAT_STAND_I2S;
    mc.intr_alloc_flags = ESP_INTR_FLAG_LEVEL1;
    mc.dma_buf_count = 4;
    mc.dma_buf_len = AUDIO_CHUNK * 2;
    if (i2s_driver_install(I2S_NUM_0, &mc, 0, NULL) == ESP_OK) {
        i2s_pin_config_t mp = {};
        mp.mck_io_num = I2S_PIN_NO_CHANGE;
        mp.bck_io_num = I2S_PIN_NO_CHANGE;
        mp.ws_io_num = p->mic_clk;
        mp.data_out_num = I2S_PIN_NO_CHANGE;
        mp.data_in_num = p->mic_data;
        i2s_set_pin(I2S_NUM_0, &mp);
        hw.mic_read = mic_read;
    }
    audio_start(&hw);
    Serial.printf("Ton: Lautsprecher %s, Mikrofon %s\n", hw.spk_write ? spk_name : "keiner",
                  hw.mic_read ? "PDM" : "keins");
    return true;
}

#endif
