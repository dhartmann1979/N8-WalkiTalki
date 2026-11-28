// Gemeinsamer Teil der Ton-Treiber (siehe audio_common.h).
#if defined(ARDUINO)

#include <Arduino.h>

#include "audio_common.h"
#include "board.h"

static AudioRing<8000> play_ring;  /* 1 s */
static AudioRing<4000> rec_ring;   /* 0,5 s */
static volatile bool mic_on, playing;
static volatile int volume = 80, mic_gain = 60;
static const audio_hw_t *hw;

/* Für das Oszilloskop: die zuletzt gespielten bzw. aufgenommenen 20 ms */
static int16_t scope_buf[AUDIO_CHUNK];
static volatile uint32_t scope_at;

static void scope_tap(const int16_t *s, int n) {
    if (n > AUDIO_CHUNK) n = AUDIO_CHUNK;
    memcpy(scope_buf, s, n * 2);
    if (n < AUDIO_CHUNK) memset(scope_buf + n, 0, (AUDIO_CHUNK - n) * 2);
    scope_at = millis();
}

static void speaker_task(void *) {
    static int16_t buf[AUDIO_CHUNK];
    for (;;) {
        /* Erst ab 300 ms Vorrat losspielen, damit Schwankungen im WLAN nicht stottern */
        if (!playing && play_ring.used() >= 2400) playing = true;
        int n = playing ? play_ring.get(buf, AUDIO_CHUNK) : 0;
        if (n < AUDIO_CHUNK) {
            memset(buf + n, 0, (AUDIO_CHUNK - n) * 2);
            if (n == 0) playing = false;
        }
        if (n > 0) scope_tap(buf, AUDIO_CHUNK);  /* vor der Lautstärke: Kurve unabhängig vom Regler */
        int v = volume;
        for (int i = 0; i < AUDIO_CHUNK; i++) buf[i] = (int16_t)((int32_t)buf[i] * v / 100);
        hw->spk_write(buf, AUDIO_CHUNK);
    }
}

static void mic_task(void *) {
    static int16_t buf[AUDIO_CHUNK];
    for (;;) {
        int n = hw->mic_read(buf, AUDIO_CHUNK);
        if (!mic_on || n <= 0) continue;
        int g = 1 + mic_gain / 10;  /* 1×…11× */
        for (int i = 0; i < n; i++) {
            int32_t s = (int32_t)buf[i] * g;
            buf[i] = (int16_t)(s > 32767 ? 32767 : (s < -32768 ? -32768 : s));
        }
        scope_tap(buf, n);
        rec_ring.put(buf, n);
    }
}

void audio_start(const audio_hw_t *h) {
    hw = h;
    play_ring.alloc();
    rec_ring.alloc();
    if (hw->spk_write) xTaskCreatePinnedToCore(speaker_task, "spk", 3072, NULL, 5, NULL, 0);
    if (hw->mic_read) xTaskCreatePinnedToCore(mic_task, "mic", 4096, NULL, 5, NULL, 0);
}

int board_audio_scope(int16_t *out, int max) {
    if (!scope_at || millis() - scope_at > 100) return 0;
    if (max > AUDIO_CHUNK) max = AUDIO_CHUNK;
    memcpy(out, scope_buf, max * 2);
    return max;
}

bool board_audio_has_mic(void) { return hw && hw->mic_read; }
void board_audio_play(const int16_t *pcm, int n) {
    if (hw && hw->spk_write) play_ring.put(pcm, n);
}
void board_audio_mic(bool on) {
    if (on) rec_ring.clear();
    mic_on = on;
}
int board_audio_record(int16_t *pcm, int max) { return rec_ring.get(pcm, max); }
void board_audio_volume(uint8_t p) { volume = p > 100 ? 100 : p; }
void board_audio_mic_gain(uint8_t p) { mic_gain = p > 100 ? 100 : p; }

#endif
