// Gemeinsamer Teil der Ton-Treiber: Ringpuffer, Lautstärke, Vorlauf beim Empfang und die
// Tasks für Lautsprecher und Mikrofon. Die Geräte-Dateien (audio_*.cpp) liefern nur noch,
// wie Samples an den Lautsprecher gehen und vom Mikrofon kommen.
#pragma once

#include <math.h>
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
    /* optional: Verstärkung im Mikrofon-Chip in dB setzen; gibt die tatsächlich gesetzten dB zurück.
     * Der Rest bis zur gewünschten Verstärkung wird digital gemacht. NULL = nur digital. */
    int (*mic_analog_db)(int db);
    int mic_analog_max_db, mic_analog_step_db;  /* Bereich des Verstärkers im Chip (für die Anzeige) */
} audio_hw_t;

/* Zählt Samples, die schon am Wandler voll ausgesteuert waren (vom Geräte-Treiber hochgezählt) */
extern volatile uint32_t audio_mic_clips;
/* Rohdaten (16 Bit, Stereo, Rate des Wandlers) für board_audio_raw_arm() abgeben */
void audio_raw_tap(const int16_t *stereo, int frames);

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

/* 16 kHz → 8 kHz: Tiefpass mit 39 Abgriffen (Blackman-Fenster, -3 dB bei 3,3 kHz, ab 4,5 kHz
 * unter -48 dB), dann jedes zweite Sample. Der frühere 7er-Filter ließ Rauschen und Zischlaute
 * über 4 kHz durch, die sich dann als Klirren in den Sprachbereich gespiegelt haben. */
struct AudioDecim2 {
    enum { TAPS = 39 };
    int32_t w[TAPS] = {};
    int pos = 0;
    /* in: n Samples (16 kHz), out: n/2 Samples (8 kHz); gibt die Anzahl zurück */
    int run(const int32_t *in, int n, int16_t *out, int gain) {
        static const int16_t h[TAPS] = {0,    0,     -6,    -5,    28,    34,   -61,  -122,  78,   307,
                                        -9,   -608,  -277,  1003,  995,   -1413, -2710, 1726, 10153, 14541,
                                        10153, 1726, -2710, -1413, 995,   1003, -277, -608,  -9,   307,
                                        78,   -122,  -61,   34,    28,    -5,   -6,   0,     0};
        int k = 0;
        for (int i = 0; i < n; i++) {
            w[pos] = in[i];
            pos = (pos + 1) % TAPS;
            if (i & 1) {
                int64_t acc = 0;
                int p = pos;  /* ältestes Sample */
                for (int j = 0; j < TAPS; j++) {
                    acc += (int64_t)h[j] * w[p];
                    if (++p == TAPS) p = 0;
                }
                int32_t y = (int32_t)(acc >> 15) * gain;
                out[k++] = (int16_t)(y > 32767 ? 32767 : (y < -32768 ? -32768 : y));
            }
        }
        return k;
    }
};

/* Aufbereitung des Mikrofons (8 kHz) vor dem GSM-Codec:
 *   1. Hochpass 150 Hz (2. Ordnung): nimmt Gleichanteil, Brummen und Trittschall heraus
 *   2. digitale Verstärkung (was der Mikrofon-Chip nicht selbst macht, siehe audio_common.cpp)
 *   3. Begrenzer: regelt laute Stellen weich herunter statt sie hart abzuschneiden
 *   4. sanfte Rauschsperre: in Sprechpausen 12 dB leiser, damit das Grundrauschen nicht stört */
struct AudioMicDsp {
    float b0 = 0, b1 = 0, b2 = 0, a1 = 0, a2 = 0, x1 = 0, x2 = 0, y1 = 0, y2 = 0;
    float env = 0, rms = 0, gate = 1, hold = 0;
    void reset() {
        x1 = x2 = y1 = y2 = 0;
        env = rms = 0;
        gate = 1;
        hold = 0;
        if (b0 == 0) {
            const float fs = 8000.0f, fc = 150.0f, q = 0.7071f;
            float w = 2.0f * 3.14159265f * fc / fs, c = cosf(w), al = sinf(w) / (2.0f * q), a0 = 1.0f + al;
            b0 = (1.0f + c) / 2.0f / a0;
            b1 = -(1.0f + c) / a0;
            b2 = b0;
            a1 = -2.0f * c / a0;
            a2 = (1.0f - al) / a0;
        }
    }
    /* gain_db: digitale Verstärkung */
    void run(int16_t *s, int n, float gain_db) {
        if (b0 == 0) reset();
        const float g = powf(10.0f, gain_db / 20.0f);
        const float thr = 20000.0f;                       /* ab hier begrenzen (-4 dBFS) */
        const float rel = 0.99987f;                       /* Begrenzer lässt in ~1 s wieder los */
        const float gate_on = 450.0f, gate_off = 300.0f;  /* Effektivwert nach Verstärkung */
        for (int i = 0; i < n; i++) {
            float x = s[i];
            float y = b0 * x + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2;
            x2 = x1;
            x1 = x;
            y2 = y1;
            y1 = y;
            y *= g;
            /* Rauschsperre: Effektivwert über ~30 ms, 200 ms Haltezeit */
            rms += (y * y - rms) * 0.004f;
            float r = sqrtf(rms);
            if (r > gate_on) hold = 1600;
            else if (hold > 0) hold--;
            float gt = (hold > 0 || r > gate_off) ? 1.0f : 0.25f;
            gate += (gt - gate) * (gt > gate ? 0.02f : 0.0008f);
            y *= gate;
            /* Begrenzer: Spitzenwert sofort folgen, langsam loslassen */
            float a = fabsf(y);
            env = a > env ? a : env * rel;
            if (env > thr) y *= thr / env;
            /* letzte Sicherung: weich statt hart abschneiden */
            if (y > 30000.0f) y = 30000.0f + (y - 30000.0f) * 0.2f;
            if (y < -30000.0f) y = -30000.0f + (y + 30000.0f) * 0.2f;
            s[i] = (int16_t)(y > 32767.0f ? 32767 : (y < -32768.0f ? -32768 : y));
        }
    }
};
