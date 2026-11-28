// Zustand, den die Oberfläche anzeigt. Die App (FRN-Verbindung, Audio, Demo) füllt ihn,
// die Oberfläche zeichnet nur das neu, was sich geändert hat.
#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum { N8_NET_OFFLINE, N8_NET_CONNECTING, N8_NET_ONLINE, N8_NET_ERROR } n8_net_t;
typedef enum { N8_MODE_QRV, N8_MODE_QRL, N8_MODE_QRT } n8_mode_t;  /* senden+hören, nur hören, stumm */
typedef enum { N8_CHAT_AUTO, N8_CHAT_ON, N8_CHAT_OFF } n8_chat_mode_t;

#define N8_MAX_STATIONS 48

typedef struct {
    char callsign[16];
    char name[24];
    char city[32];
    char band[16];
    uint8_t type;      /* 0 PC, 1 Gateway, 2 Crosslink */
    bool talking, muted, away;
} n8_station_t;

typedef struct {
    /* Verbindung */
    n8_net_t net;
    char server[32];
    char room[32];
    uint16_t stations;
    bool wifi;
    int8_t wifi_rssi_bars;  /* 0..4 */
    int8_t wifi_rssi;       /* dBm, 0 = unbekannt */
    bool bt;

    /* Funk */
    bool rx, tx;
    char callsign[16];      /* aktiver Sprecher (oder eigenes Rufzeichen beim Senden) */
    char info[48];          /* Name · Ort */
    uint32_t talk_ms;       /* Laufzeit des Durchgangs */
    uint8_t level;          /* Pegel 0..100 */
    char last[64];          /* „Zuletzt: …“, wenn niemand spricht */
    n8_mode_t mode;

    /* Gerät */
    int8_t battery;         /* 0..100, -1 = kein Akku */
    bool charging;
    char clock[6];          /* „19:09“ */
    uint16_t unread;        /* ungelesene Chat-Nachrichten */
    char own_call[16];
} n8_model_t;

/* WLAN und FRN-Konto (Einstellungen) */
typedef struct {
    char wifi_ssid[33];
    char wifi_pass[65];
    char server[64];
    uint16_t port;
    char email[64];
    char password[64];
    char callsign[16];
    char name[32];
    char city[48];
    char country[24];
    char band[32];
    char room[32];
} n8_account_t;

#ifdef __cplusplus
}
#endif
