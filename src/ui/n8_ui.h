// Oberfläche des N8-WalkiTalki – sieht aus wie der N8-Client und passt sich der Displaygröße an.
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "lvgl.h"
#include "n8_model.h"
#include "n8_theme.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Seiten oben in der Kopfzeile */
typedef enum { N8_PAGE_RADIO, N8_PAGE_CHAT, N8_PAGE_STATIONS, N8_PAGE_SETTINGS, N8_PAGE_COUNT } n8_page_t;

/* Layout, das aus der Displaygröße folgt */
typedef enum {
    N8_LAYOUT_STRIP,      /* sehr flach, z. B. T-Embed 320×170: nur Funkdisplay, PTT über Taste */
    N8_LAYOUT_PORTRAIT,   /* hochkant, z. B. CYD 240×320, 320×480 */
    N8_LAYOUT_LANDSCAPE,  /* quer, z. B. T-Deck 320×240, CYD 480×320 */
} n8_layout_t;

typedef struct {
    uint16_t width, height;  /* in der aktuellen Ausrichtung */
    uint8_t rotation;      /* 0..3 × 90° gegenüber der Grundlage des Geräts (Einstellungen → Darstellung) */
    bool has_touch;
    bool has_keyboard;     /* Tastatur erkannt → Chat bei „Automatisch“ sichtbar */
    bool has_ptt_key;      /* PTT über eine Taste am Gerät (Bildschirm-PTT bleibt zusätzlich) */
    bool has_battery;
    bool monochrome;       /* E-Paper: keine Verläufe, keine Animation */
    n8_chat_mode_t chat_mode;
    int preset;            /* Farbprofil */
    int skin;              /* Funkgerät-Design */
    uint8_t brightness;    /* 0..100 */
    uint8_t volume;        /* Lautstärke 0..100 */
    uint8_t mic_gain;      /* Mikrofon 0..100 */
    const char *device_name;
    const char *version;   /* Firmware-Version, z. B. „v0.4.1“ */
    bool auto_update;      /* neue Versionen von GitHub selbst holen */
    char ptt_key[32];      /* belegte PTT-Taste, z. B. „Leertaste“ oder „GPIO 0“; leer = keine */
    bool ptt_toggle;       /* wirksam: Taste schaltet Senden an/aus (sonst halten = Senden) */
    bool ptt_toggle_forced;/* Tastatur ohne Loslassen-Meldung: geht nur als Umschalter */
    bool ptt_mode_toggle;  /* Wahl in den Einstellungen für Hardware-Tasten: Umschalten statt Halten */
} n8_ui_config_t;

typedef enum { N8_SD_REFRESH, N8_SD_BACKUP, N8_SD_RESTORE, N8_SD_FORMAT } n8_sd_action_t;

typedef struct {
    void (*ptt)(bool pressed);
    void (*mode)(n8_mode_t mode);
    void (*send_text)(const char *text);
    void (*settings_changed)(const n8_ui_config_t *cfg);
    void (*power)(void);
    void (*account_changed)(const n8_account_t *acc);  /* „Speichern und verbinden“ */
    void (*room_selected)(const char *room);
    void (*wifi_scan)(void);
    void (*audio_test)(void);  /* Einstellungen → Ton testen */
    void (*update_check)(void);  /* Einstellungen → Update → Jetzt prüfen */
    void (*dtmf)(char key);      /* DTMF-Tastenfeld: Ton senden */
    void (*ptt_learn)(void);     /* Einstellungen → PTT-Taste → Anlernen */
    void (*ptt_clear)(void);     /* Einstellungen → PTT-Taste → Löschen */
    void (*frn_connect)(bool on);  /* FRN-Verbindung von Hand aufbauen / trennen */
    void (*sd_action)(n8_sd_action_t a);  /* Einstellungen → SD-Karte */
    /* Anzeige am Regler „Mikrofon“ für p %: Wert (z. B. „+30 dB“) und Aufteilung (analog/digital).
     * NULL = nur Prozent */
    void (*mic_gain_text)(uint8_t p, char *value, int vn, char *detail, int dn);
} n8_ui_callbacks_t;

/* Seiten der Einstellungen (wie im N8-Client auf dem Smartphone) */
enum {
    N8_SET_HOME = -1,  /* Übersicht */
    N8_SET_ACCOUNT,    /* Konto & Server */
    N8_SET_NET,        /* Netz & WLAN */
    N8_SET_AUDIO,      /* Audio */
    N8_SET_PTT,        /* PTT & Tasten */
    N8_SET_LOOK,       /* Darstellung */
    N8_SET_UPDATE,     /* Update & Version */
    N8_SET_DATA,       /* Daten & SD-Karte */
    N8_SET_HARDWARE,   /* Hardware */
    N8_SET_ABOUT,      /* Über */
    N8_SET_COUNT,
    N8_SET_ALL = 99,   /* alle Seiten untereinander (Tests im Simulator) */
};

void n8_ui_init(const n8_ui_config_t *cfg, const n8_ui_callbacks_t *cb);

/* Neuen Zustand anzeigen; nur geänderte Teile werden neu gezeichnet. */
void n8_ui_update(const n8_model_t *m);
/* DTMF-Tastenfeld statt PTT-Taste zeigen (Umschalter „#“ neben der Betriebsart) */
void n8_ui_set_dtmf(bool on);
/* Belegte PTT-Taste anzeigen (leer = keine). Mit Taste verschwindet die PTT auf dem Display, das
 * Oszilloskop füllt die Fläche. */
/* forced: Taste kann nur umschalten (T-Deck-Tastatur) */
void n8_ui_set_ptt_key(const char *name, bool forced);
/* Wird gerade Text eingegeben (Eingabefeld im Fokus)? Dann gehört jede Taste dem Text. */
bool n8_ui_typing(void);
/* Text für Einstellungen → SD-Karte (Karte, Platz, Datenbank) */
void n8_ui_set_sd_info(const char *text);
/* Seite der Einstellungen öffnen (N8_SET_…) und abfragen */
void n8_ui_settings_category(int cat);
int n8_ui_settings_current(void);
/* Hardware-Infos für Einstellungen → Hardware. Zeilen: „#Titel“ beginnt einen Abschnitt,
 * „Name\tWert“ ist eine Zeile darin. Bei gleichem Aufbau werden nur die Werte erneuert. */
void n8_ui_set_hw_info(const char *text);

/* Stationsliste ersetzen */
void n8_ui_set_stations(const n8_station_t *list, int count);

/* Chat-Nachricht anhängen (own = selbst gesendet, system = Server-Meldung) */
void n8_ui_chat_add(const char *from, const char *time, const char *text, bool own, bool system);

/* Tastatur wurde (ab-)gesteckt oder Einstellung geändert */
void n8_ui_set_keyboard(bool present);

/* WLAN/FRN-Konto in die Einstellungen übernehmen */
void n8_ui_set_account(const n8_account_t *acc);
/* Räume des Servers für die Raumwahl (Raumname im Funkgerät antippen) */
void n8_ui_set_rooms(const char (*rooms)[32], int count);
/* Gefundene WLANs (nach wifi_scan) */
void n8_ui_set_wifi_list(const char *const *ssids, int count);
/* Zustand von WLAN und Server in den Einstellungen */
void n8_ui_set_net_info(const char *text);
/* Stand des Updates in den Einstellungen (z. B. „Neueste Version“, „Lade v0.5.0 … 42 %“) */
void n8_ui_set_update_info(const char *text);
/* Kurze Meldung oben einblenden (z. B. „Passwort falsch“) */
void n8_ui_toast(const char *text, bool error);

/* Raumwahl öffnen (wie Antippen des Raumnamens) */
void n8_ui_open_rooms(void);

void n8_ui_show_page(n8_page_t page);
n8_page_t n8_ui_page(void);
n8_layout_t n8_ui_layout(void);
const n8_ui_config_t *n8_ui_config(void);

/* Samples (8 kHz, mono), die gerade gespielt oder aufgenommen werden, im Oszilloskop zeigen */
void n8_ui_scope_push(const int16_t *pcm, int n);

/* Eingabegruppe für Tastatur/Trackball/Drehgeber */
lv_group_t *n8_ui_group(void);

/* Für die Bildschirmfotos im Simulator: Bedienelemente direkt ansteuern */
void n8_ui_set_ptt_visual(bool tx);

#ifdef __cplusplus
}
#endif
