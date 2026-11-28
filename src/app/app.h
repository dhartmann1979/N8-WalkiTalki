// Bindeglied zwischen FRN-Client, Ton und Oberfläche – ohne Plattform-Code.
//
// Zwei Seiten, die auf verschiedenen Tasks laufen dürfen:
//   - Netzwerk-Seite (app_net_*): TCP-Verbindung, FRN-Protokoll, Ton senden/empfangen
//   - Oberflächen-Seite (app_ui_*): überträgt den Zustand in die LVGL-Oberfläche
// Gemeinsame Daten schützt app_lock()/app_unlock() (die Plattform stellt die Sperre bereit).
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "../frn/frn_client.h"
#include "../ui/n8_model.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Von der Plattform bereitzustellen */
void app_lock(void);
void app_unlock(void);
void app_audio_play(const int16_t *pcm, int n);   /* Ton ausgeben (8 kHz) */
void app_audio_mic(bool on);                       /* Mikrofon an/aus */
int app_audio_record(int16_t *pcm, int max);       /* aufgenommene Samples holen (8 kHz) */
bool app_audio_dtmf(char key);                     /* DTMF-Ton (150 ms) statt Mikrofon */
bool app_audio_dtmf_busy(void);
bool app_clock(char *hhmm);                        /* Uhrzeit „19:09“, false = unbekannt */

void app_init(const n8_account_t *acc, n8_mode_t mode);
bool app_configured(void);                         /* FRN-Konto eingetragen? */
void app_set_account(const n8_account_t *acc);     /* neu verbinden */
void app_set_room(const char *room);
const n8_account_t *app_account(void);

/* ---- Netzwerk-Seite ---- */
typedef enum { APP_NET_IDLE, APP_NET_WANT_CONNECT, APP_NET_CONNECTED } app_net_phase_t;

/* Wohin verbinden? (wechselt nach Fehlversuchen auf den Backup-Server) */
bool app_net_target(char *host, size_t n, uint16_t *port);
/* Soll eine Verbindung bestehen? Wenn sich das Konto geändert hat, liefert es true für reconnect */
bool app_net_wanted(bool *reconnect);
void app_net_connecting(const char *host, uint16_t port);
void app_net_connected(uint32_t now);
void app_net_failed(const char *why);              /* Verbindungsversuch gescheitert */
int app_net_data(const uint8_t *d, size_t n, uint32_t now);  /* -1 = trennen */
int app_net_tick(uint32_t now);                     /* -1 = trennen */
void app_net_closed(const char *why);
uint32_t app_net_retry_ms(void);                    /* Wartezeit bis zum nächsten Versuch */
/* zu sendende Bytes abholen */
size_t app_net_take(uint8_t *buf, size_t max);
void app_net_wifi(bool up, const char *info);

/* ---- Oberflächen-Seite ---- */
void app_ui_ptt(bool pressed);
void app_ui_mode(n8_mode_t mode);
void app_ui_send_text(const char *text);
void app_ui_dtmf(char key);
void app_ui_connect(bool on);                      /* FRN von Hand verbinden / trennen */
bool app_ui_connected_wanted(void);                        /* DTMF-Ton senden (tastet selbst auf) */
/* Zustand in die Oberfläche übertragen (alle ~20 ms aus dem LVGL-Task) */
void app_ui_sync(n8_model_t *model, uint32_t now);

#ifdef __cplusplus
}
#endif
