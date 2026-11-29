// Geräte-Schicht: alles, was sich zwischen den Geräten unterscheidet (Display, Touch, Tastatur,
// Trackball/Drehgeber, Tasten, Akku, Helligkeit). Je Gerät gibt es eine Datei board_<gerät>.cpp,
// ausgewählt über das Build-Flag BOARD_<GERÄT> in platformio.ini.
#pragma once

#include <stdbool.h>
#include <stdint.h>

/* Startmeldung über USB (115200 Baud) – hilft, wenn das Gerät beim Start hängen bleibt */
#if defined(ARDUINO)
#include <Arduino.h>
#define BOOT_LOG(...) do { Serial.printf("[%6lu] ", (unsigned long)millis()); Serial.printf(__VA_ARGS__); Serial.println(); Serial.flush(); } while (0)
#else
#define BOOT_LOG(...) do { } while (0)
#endif

typedef struct {
    const char *name;       /* z. B. „T-Deck Plus“ */
    uint16_t width, height; /* Displaygröße in der genutzten Ausrichtung */
    bool has_touch;
    bool has_keyboard;      /* Tastatur gefunden */
    bool has_ptt_key;       /* Taste am Gerät, die als PTT dient */
    bool has_battery;
    bool monochrome;        /* E-Paper */
    bool kb_release;        /* Tastatur meldet auch das Loslassen (sonst nur Drücken) */
} board_info_t;

#if defined(BOARD_TEMBED)
/* T-Embed: neue Ausführung mit CC1101 (andere Pins, PDM-Mikrofon) erkannt? Gilt nach board_init(). */
bool board_tembed_cc1101(void);
#endif

/* Hardware einschalten, LVGL-Display und Eingabegeräte anlegen. lv_init() muss vorher laufen. */
void board_init(board_info_t *info);

/* Regelmäßig aus loop() aufrufen (Tastatur prüfen usw.). */
void board_loop(void);

/* Ist die Tastatur (noch) angeschlossen? Wird alle paar Sekunden abgefragt. */
bool board_keyboard_present(void);

/* Akkustand 0..100 oder -1, wenn kein Akku. */
int board_battery_percent(void);

/* Bild um r × 90° im Uhrzeigersinn drehen (0..3), gegenüber der Grundlage des Geräts; Breite und Höhe danach über
 * lv_display_get_horizontal/vertical_resolution. Touch-Punkte rechnet LVGL selbst um. */
void board_set_rotation(uint8_t r);

/* Helligkeit 0..100 */
void board_set_brightness(uint8_t percent);

/* ---- Ton (8 kHz, 16 Bit mono) ---- */

/* Lautsprecher und Mikrofon einrichten; false = Gerät hat keinen Ton */
bool board_audio_init(void);
/* Samples zur Wiedergabe einreihen (kehrt sofort zurück; bei vollem Puffer wird verworfen) */
void board_audio_play(const int16_t *pcm, int n);
/* Mikrofon ein/aus */
void board_audio_mic(bool on);
/* Aufgenommene Samples abholen; liefert die Anzahl (0 = noch nichts da) */
int board_audio_record(int16_t *pcm, int max);
/* Lautstärke 0..100 und Mikrofonverstärkung 0..100 */
void board_audio_volume(uint8_t percent);
void board_audio_mic_gain(uint8_t percent);
/* Aufteilung der Mikrofon-Verstärkung für p % (analog im Chip, digital), ohne sie zu setzen */
void board_audio_mic_gain_split(uint8_t percent, int *analog_db, float *digital_db);
/* Güte der Bits vom Mikrofon-Wandler: mittlere Bitwechsel in den unteren 8 Bit × 100 (Rauschen ≈ 340,
 * gestörte Datenleitung deutlich darunter); -1 = noch zu wenig Signal. reset beginnt neu zu zählen. */
int board_audio_mic_quality(void);
void board_audio_mic_quality_reset(void);
/* Takt zum Mikrofon-Wandler umgedreht (andere Flanke)? set 0/1 stellt um, -1 fragt nur.
 * Rückgabe: aktueller Stand, -1 = Gerät kann das nicht */
int board_audio_mic_clock(int set);
/* Kurzbeschreibung des Mikrofons für die Hardware-Infos (Chip, Rate, Kanal) */
void board_audio_mic_info(char *buf, int n);
/* Anzahl der Samples, die am Wandler übersteuert waren (seit dem Start) */
uint32_t board_audio_mic_clips(void);
/* Rohaufnahme vom Mikrofon-Wandler (Stereo, 16 Bit) in buf mitschreiben; stop gibt die Anzahl Frames
 * zurück. Rate: board_audio_raw_rate() (0 = nicht unterstützt) */
void board_audio_raw_arm(int16_t *buf, int max_frames);
int board_audio_raw_stop(void);
int board_audio_raw_rate(void);
/* Hat das Gerät ein Mikrofon? */
bool board_audio_has_mic(void);
/* Zuletzt gespielte oder aufgenommene Samples für das Oszilloskop; 0 = gerade nichts */
int board_audio_scope(int16_t *out, int max);
/* DTMF-Ton (0-9, *, #, A-D) für ms Millisekunden: ersetzt beim Senden das Mikrofon und ist leise im
 * Lautsprecher zu hören. false = unbekannte Taste */
bool board_audio_dtmf(char key, int ms);
bool board_audio_dtmf_busy(void);

/* ---- Tasten und Anzeigen am Gerät ---- */

/* Zustand einer Hardware-Taste, die direkt PTT auslöst (z. B. Drehknopf am T-Embed, BOOT-Taste am CYD).
 * Wird in loop() abgefragt; false, wenn es keine gibt. */
bool board_ptt_pressed(void);

/* Frei belegbare PTT-Taste. Jede Taste der Tastatur geht zuerst an board_key_hook (down = gedrückt,
 * false = losgelassen; Tastaturen ohne Loslassen-Meldung rufen nur mit true auf). Gibt der Haken true
 * zurück, ist die Taste verbraucht und geht nicht an die Oberfläche. */
typedef bool (*board_key_hook_t)(uint32_t key, bool down);
extern board_key_hook_t board_key_hook;
/* GPIO, das als PTT-Taste belegt ist (-1 = keins); das Gerät nutzt ihn dann nicht mehr anders */
extern int board_ptt_gpio;
/* GPIOs, an denen eine PTT-Taste sein kann (Taste gegen GND, interner Pull-up); Anzahl */
int board_ptt_gpio_candidates(const uint8_t **pins);

/* ---- SD-Karte (eingehängt unter /sd) ---- */
bool board_sd_mount(void);    /* false = keine Karte oder kein Kartenleser */
void board_sd_unmount(void);
bool board_sd_size(uint64_t *total, uint64_t *used, const char **type);
bool board_sd_format(void);   /* FAT neu anlegen, danach wieder eingehängt */

/* Status-LED(s): 0 = aus, 1 = Empfang, 2 = Senden */
void board_status_led(int state);
