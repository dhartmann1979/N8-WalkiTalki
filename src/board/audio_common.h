// Gemeinsamer Teil der Ton-Treiber: Ringpuffer, Lautstärke, Vorlauf beim Empfang und die
// Tasks für Lautsprecher und Mikrofon. Die Geräte-Dateien (audio_*.cpp) liefern nur noch,
// wie Samples an den Lautsprecher gehen und vom Mikrofon kommen.
#pragma once

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#define AUDIO_RATE   8000
#define AUDIO_CHUNK  160   /* 20 ms bei 8 kHz */

typedef struct {
    /* AUDIO_CHUNK Samples (8 kHz, mono, Lautstärke schon eingerechnet) ausgeben; blockiert bis Platz ist */
    void (*spk_write)(const int16_t *mono, int n);
    /* bis zu max Samples (8 kHz, mono) lesen; blockiert ~20 ms; NULL = kein Mikrofon */
    int (*mic_read)(int16_t *mono, int max);
} audio_hw_t;

/* Tasks starten (Kern 0) */
void audio_start(const audio_hw_t *hw);

/* Ringpuffer für genau einen Schreiber und einen Leser. Der Speicher kommt vom Heap (alloc()),
 * damit er beim ESP32 ohne PSRAM nicht den knappen Bereich für feste Variablen füllt. */
template <int N> struct AudioRing {
    int16_t *d = nullptr;
    bool alloc() {
        if (!d) d = (int16_t *)malloc(N * sizeof(int16_t));
        return d != nullptr;
    }
    volatile uint32_t w = 0, r = 0;
    int used() const { return (int)(w - r); }
    int put(const int16_t *s, int n) {
        if (!d) return 0;
        int free_ = N - used();
        if (n > free_) n = free_;
        for (int i = 0; i < n; i++) d[(w + i) % N] = s[i];
        w += n;
        return n;
    }
    int get(int16_t *s, int n) {
        if (!d) return 0;
        int u = used();
        if (n > u) n = u;
        for (int i = 0; i < n; i++) s[i] = d[(r + i) % N];
        r += n;
        return n;
    }
    void clear() { r = w; }
};

/* 16 kHz → 8 kHz mit einem kleinen Halbband-Tiefpass (-1 0 9 16 9 0 -1)/32 */
struct AudioDecim2 {
    int32_t w[7] = {0, 0, 0, 0, 0, 0, 0};  /* die letzten 7 Samples, w[6] ist das neueste */
    /* in: n Samples (16 kHz), out: n/2 Samples (8 kHz); gibt die Anzahl zurück */
    int run(const int32_t *in, int n, int16_t *out, int gain) {
        int k = 0;
        for (int i = 0; i + 1 < n; i += 2) {
            for (int j = 0; j < 5; j++) w[j] = w[j + 2];
            w[5] = in[i];
            w[6] = in[i + 1];
            int32_t y = (-w[0] + 9 * w[2] + 16 * w[3] + 9 * w[4] - w[6]) / 32 * gain;
            out[k++] = (int16_t)(y > 32767 ? 32767 : (y < -32768 ? -32768 : y));
        }
        return k;
    }
};
