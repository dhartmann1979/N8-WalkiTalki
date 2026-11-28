// Gemeinsamer Teil der Ton-Treiber (siehe audio_common.h).
#if defined(ARDUINO)

#include <Arduino.h>
#include <math.h>

#include "audio_common.h"
#include "board.h"

board_key_hook_t board_key_hook;
int board_ptt_gpio = -1;

/* Stream-Puffer für Empfang und Senden. Empfang: Vorlauf, damit Schwankungen im WLAN nicht stottern.
 * Senden: fängt auf, wenn das Senden über ein schwaches WLAN kurz hängt – vorher gingen dabei Samples
 * verloren, was wie Kratzen klang. */
#if defined(BOARD_HAS_PSRAM)
static AudioRing<24000> play_ring; /* 3 s */
static AudioRing<16000> rec_ring;  /* 2 s */
#else
static AudioRing<8000> play_ring;  /* 1 s */
static AudioRing<6000> rec_ring;   /* 0,75 s */
#endif
#define PLAY_START   3200  /* 400 ms Vorlauf zu Beginn eines Durchgangs */
#define PLAY_REFILL  2400  /* 300 ms nach einem Aussetzer */
static volatile uint32_t play_put_at;      /* wann zuletzt Empfangston kam */
static volatile uint32_t rx_gaps, tx_lost; /* Aussetzer beim Empfang, verworfene Sende-Samples */
static volatile bool mic_on, playing;
static volatile int volume = 80, mic_gain = 60;
static volatile float mic_digital_db = 15;
volatile uint32_t audio_mic_clips;
static const audio_hw_t *hw;
static AudioMicDsp mic_dsp;
static volatile bool mic_reset = true;

/* Für das Oszilloskop: die zuletzt gespielten bzw. aufgenommenen 20 ms */
static int16_t scope_buf[AUDIO_CHUNK];
static volatile uint32_t scope_at;

static void scope_tap(const int16_t *s, int n) {
    if (n > AUDIO_CHUNK) n = AUDIO_CHUNK;
    memcpy(scope_buf, s, n * 2);
    if (n < AUDIO_CHUNK) memset(scope_buf + n, 0, (AUDIO_CHUNK - n) * 2);
    scope_at = millis();
}

/* ---------------------------------------------------------------- DTMF */
static struct {
    volatile bool active;
    float w1, w2;
    uint32_t t0;
    int done, total;
} dtmf;

static bool dtmf_freq(char k, float *f1, float *f2) {
    static const char keys[] = "123A456B789C*0#D";
    static const float row[4] = {697, 770, 852, 941}, col[4] = {1209, 1336, 1477, 1633};
    if (k >= 'a' && k <= 'd') k -= 32;
    const char *p = strchr(keys, k);
    if (!k || !p) return false;
    int i = (int)(p - keys);
    *f1 = row[i / 4];
    *f2 = col[i % 4];
    return true;
}

static inline int16_t dtmf_sample(int n, float amp) {
    return (int16_t)(amp * (sinf(dtmf.w1 * n) + sinf(dtmf.w2 * n)));
}

bool board_audio_dtmf(char key, int ms) {
    float f1, f2;
    if (!dtmf_freq(key, &f1, &f2)) return false;
    dtmf.active = false;
    dtmf.w1 = 6.2831853f * f1 / AUDIO_RATE;
    dtmf.w2 = 6.2831853f * f2 / AUDIO_RATE;
    dtmf.total = AUDIO_RATE * ms / 1000;
    dtmf.done = 0;
    dtmf.t0 = millis();
    dtmf.active = true;
    /* leise im Lautsprecher mithören; auf 300 ms auffüllen, damit die Wiedergabe sicher anläuft */
    if (hw && hw->spk_write) {
        int16_t b[160];
        int len = dtmf.total < 2400 ? 2400 : dtmf.total;
        for (int pos = 0; pos < len; pos += 160) {
            for (int j = 0; j < 160; j++) b[j] = pos + j < dtmf.total ? dtmf_sample(pos + j, 3000) : 0;
            play_ring.put(b, 160);
        }
    }
    return true;
}

bool board_audio_dtmf_busy(void) { return dtmf.active && millis() - dtmf.t0 < (uint32_t)(dtmf.total / 8 + 20); }

/* Fällige DTMF-Samples (nach der Zeit, damit sie im Takt gesendet werden) */
static int dtmf_take(int16_t *out, int max) {
    int due = (int)((millis() - dtmf.t0) * (AUDIO_RATE / 1000));
    if (due > dtmf.total) due = dtmf.total;
    int n = due - dtmf.done;
    if (n > max) n = max;
    if (n < 0) n = 0;
    for (int i = 0; i < n; i++) out[i] = dtmf_sample(dtmf.done + i, 11000);
    dtmf.done += n;
    if (dtmf.done >= dtmf.total) dtmf.active = false;
    if (n) scope_tap(out, n);
    return n;
}

static void speaker_task(void *) {
    static int16_t buf[AUDIO_CHUNK];
    for (;;) {
        /* Erst mit Vorrat losspielen. Kommt nichts mehr nach (kurzer Durchgang, Ende), den Rest trotzdem
         * spielen, statt ihn bis zum nächsten Durchgang liegen zu lassen. */
        static bool had_gap;
        int used = play_ring.used();
        if (!playing && used > 0 &&
            (used >= (had_gap ? PLAY_REFILL : PLAY_START) || millis() - play_put_at > 250))
            playing = true;
        int n = 0;
        if (playing) {
            if (used < AUDIO_CHUNK && millis() - play_put_at < 250) {
                /* Puffer leer, aber es kommt noch etwas: kurz pausieren und neu füllen statt zu knacksen */
                playing = false;
                had_gap = true;
                rx_gaps++;
            } else {
                n = play_ring.get(buf, AUDIO_CHUNK);
            }
        }
        if (n < AUDIO_CHUNK) {
            memset(buf + n, 0, (AUDIO_CHUNK - n) * 2);
            if (n == 0 && playing) {
                playing = false;
                had_gap = false;  /* Durchgang zu Ende: nächster wieder mit vollem Vorlauf */
            }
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
        if (mic_reset) {
            mic_reset = false;
            mic_dsp.reset();
        }
        mic_dsp.run(buf, n, mic_digital_db);
        scope_tap(buf, n);
        int put = rec_ring.put(buf, n);
        if (put < n) tx_lost += n - put;
        static uint32_t log_at;
        if (millis() - log_at > 10000) {
            log_at = millis();
            Serial.printf("Ton: Sendepuffer %d ms belegt, verworfen %u Samples; Empfang Aussetzer %u\n",
                          rec_ring.used() / 8, (unsigned)tx_lost, (unsigned)rx_gaps);
        }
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
    if (hw && hw->spk_write) {
        play_ring.put(pcm, n);
        play_put_at = millis();
    }
}
void board_audio_mic(bool on) {
    if (on) {
        rec_ring.clear();
        mic_reset = true;
    }
    mic_on = on;
}
int board_audio_record(int16_t *pcm, int max) {
    if (dtmf.active) {
        rec_ring.clear();  /* Mikrofon solange überdecken */
        return dtmf_take(pcm, max);
    }
    return rec_ring.get(pcm, max);
}
void board_audio_volume(uint8_t p) { volume = p > 100 ? 100 : p; }
/* Regler „Mikrofon“: mit Verstärker im Chip (ES7210) 0 % = 0 dB, 60 % = 30 dB, 100 % = 50 dB – davon bis
 * 30 dB analog im Chip, der Rest digital. Vorher stand der Chip fest auf 37,5 dB; normale Sprache
 * übersteuerte damit schon den Wandler und klang kratzig, auch wenn sie danach leise war.
 * Ohne Verstärker im Chip (INMP441, PDM): 0 % = -3 dB, 60 % = +15 dB, 100 % = +27 dB digital. */
void board_audio_mic_gain_split(uint8_t p, int *analog_db, float *digital_db) {
    if (p > 100) p = 100;
    int a = 0;
    float d;
    if (hw && hw->mic_analog_db) {
        int want = p / 2;
        int st = hw->mic_analog_step_db > 0 ? hw->mic_analog_step_db : 1;
        a = want / st * st;
        if (a > hw->mic_analog_max_db) a = hw->mic_analog_max_db;
        d = (float)(want - a);
    } else {
        d = p * 0.3f - 3.0f;
    }
    if (analog_db) *analog_db = a;
    if (digital_db) *digital_db = d;
}
void board_audio_mic_gain(uint8_t p) {
    mic_gain = p > 100 ? 100 : p;
    if (hw && hw->mic_analog_db) {
        int want = mic_gain / 2;
        int got = hw->mic_analog_db(want);
        mic_digital_db = (float)(want - got);
    } else {
        mic_digital_db = mic_gain * 0.3f - 3.0f;
    }
}
uint32_t board_audio_mic_clips(void) { return audio_mic_clips; }

/* Rohaufnahme direkt vom Wandler (vor Kanalwahl, Filter und Verstärkung), für die Fehlersuche */
static int16_t *volatile raw_buf;
static volatile int raw_max, raw_len;
void board_audio_raw_arm(int16_t *buf, int max_frames) {
    raw_buf = NULL;
    raw_len = 0;
    raw_max = max_frames;
    raw_buf = buf;
}
int board_audio_raw_stop(void) {
    raw_buf = NULL;
    return raw_len;
}
void audio_raw_tap(const int16_t *stereo, int frames) {
    int16_t *b = raw_buf;
    if (!b) return;
    int n = raw_max - raw_len;
    if (frames < n) n = frames;
    if (n <= 0) return;
    memcpy(b + raw_len * 2, stereo, n * 4);
    raw_len += n;
}

#endif
