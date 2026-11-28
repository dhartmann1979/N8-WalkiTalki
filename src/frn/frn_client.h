// FreeRadioNetwork-Client – Protokoll wie im N8-Client (lib/frn/frn_client.dart), SvxLink QsoFrn und
// N8 Crosslink. Reines C ohne Netzwerk-Code: die Plattform verbindet den TCP-Socket, reicht empfangene
// Bytes an frn_feed() weiter und verschickt, was der Client über send() liefert. So läuft dasselbe
// Protokoll auf dem ESP32 und im Test auf dem PC.
//
// Anmeldung:  CT:<VX>2014003</VX><EA>…</EA><PW>…</PW><ON>Rufzeichen, Name</ON><CL>2</CL><BC>…</BC>
//             <DS>…</DS><NN>Land</NN><CT>Ort</CT><NT>Raum</NT>\r\n
// Server:     Protokollversion, dann <MT>…</MT><SV>…</SV><AL>OK|ADMIN|OWNER|NETOWNER|WRONG|BLOCK</AL><BN>…</BN><BP>…</BP><ID>…</ID>
// Danach fragt der Client mit „P“ ab; der Server antwortet mit einem Typ-Byte:
//   0 nichts · 1 Sendefreigabe (+2 Byte) · 2 Sprache (+2 Byte Sprecher +325 Byte GSM)
//   3 Client-Liste (+2 Byte, Zähler, Zeilen) · 4 Text (3 Zeilen: Absender-ID, Text, A|P)
//   5 Räume · 6 Admins · 7 Zugangsliste · 8 Sperrliste · 9 Stummliste · 10 Zugangsmodus
// Senden:     TX0 → Freigabe (Typ 1) → je 200 ms „TX1\r\n“ + 325 Byte GSM → RX0
// Text:       TM:<ID>Client-ID oder leer</ID><MS>Text</MS>
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "frn_gsm.h"

#ifdef __cplusplus
extern "C" {
#endif

#define FRN_MAX_STATIONS 64
#define FRN_MAX_ROOMS 32

typedef struct {
    char callsign[16], name[32], city[48], country[24], band[32], id[24], ip[24];
    char type;      /* '0' Crosslink, '1' Gateway, '2' PC */
    char status;    /* '0' da, '1' nicht verfügbar, '2' abwesend */
    bool muted;
} frn_station_t;

typedef struct {
    char host[64];
    uint16_t port;
    char email[64], password[64];
    char callsign[16], name[32];
    char band[32], description[48], country[24], city[48], room[32];
} frn_login_t;

typedef enum { FRN_OFFLINE, FRN_CONNECTING, FRN_LOGGING_IN, FRN_ONLINE, FRN_ERROR } frn_state_t;
typedef enum { FRN_TX_IDLE, FRN_TX_WAITING, FRN_TX_ON } frn_tx_t;

typedef enum {
    FRN_EV_STATE,       /* state, text */
    FRN_EV_STATIONS,    /* Liste in c->stations */
    FRN_EV_ROOMS,       /* Liste in c->rooms */
    FRN_EV_TEXT,        /* from_id, text, private_msg */
    FRN_EV_RX_START,    /* index (1-basiert) */
    FRN_EV_RX_AUDIO,    /* index, pcm[1600] */
    FRN_EV_RX_END,
    FRN_EV_TX,          /* tx, text = Grund */
    FRN_EV_INFO,        /* level 0 info, 1 warn, 2 error; text */
} frn_event_type_t;

typedef struct {
    frn_event_type_t type;
    frn_state_t state;
    frn_tx_t tx;
    int index;
    int level;
    bool private_msg;
    bool fatal;          /* Anmeldung abgelehnt – nicht erneut versuchen */
    const char *text;
    const char *from_id;
    const int16_t *pcm;
} frn_event_t;

typedef struct frn_client frn_client_t;
typedef void (*frn_send_fn)(void *ctx, const uint8_t *data, size_t len);
typedef void (*frn_event_fn)(void *ctx, const frn_event_t *ev);

struct frn_client {
    frn_send_fn send;
    frn_event_fn event;
    void *ctx;

    frn_login_t login;
    frn_state_t state;
    char access[12], server_version[24], own_id[24], backup_host[64];
    uint16_t backup_port;
    char net_info[160];

    frn_station_t stations[FRN_MAX_STATIONS];
    int station_count;
    char rooms[FRN_MAX_ROOMS][32];
    int room_count;
    int talker_from_list;

    /* Empfang */
    uint8_t *buf;
    size_t len, cap;
    int phase;           /* 0 Version, 1 Antwort, 2 online */
    uint32_t last_rx_ms, rx_last_voice_ms, p_due_ms, p_sent_ms;
    bool rx_active;
    int rx_index;
    float rtt_ms;
    int16_t pcm[FRN_PACKET_SAMPLES];
    frn_gsm_t *gsm_rx, *gsm_tx;

    /* Senden */
    frn_tx_t tx;
    uint32_t tx_wait_since;
    int16_t tx_buf[FRN_PACKET_SAMPLES];
    int tx_fill;
    uint8_t tx_pending[8][FRN_PACKET_BYTES];
    int tx_pending_n;
    bool tx_late_end;
    uint32_t tx_packets;
    uint32_t now;
};

void frn_init(frn_client_t *c, frn_send_fn send, frn_event_fn event, void *ctx);
void frn_free(frn_client_t *c);

/* TCP steht: Anmeldung senden */
void frn_begin(frn_client_t *c, const frn_login_t *login, uint32_t now_ms);
/* TCP getrennt */
void frn_end(frn_client_t *c, const char *reason);

/* Empfangene Bytes; liefert -1 bei Protokollfehler (Verbindung neu aufbauen) */
int frn_feed(frn_client_t *c, const uint8_t *data, size_t len, uint32_t now_ms);
/* Regelmäßig aufrufen (alle 10–50 ms); liefert -1, wenn der Server nicht mehr antwortet */
int frn_tick(frn_client_t *c, uint32_t now_ms);

void frn_tx_begin(frn_client_t *c);
void frn_tx_audio(frn_client_t *c, const int16_t *pcm, int n);
void frn_tx_end(frn_client_t *c);

void frn_send_text(frn_client_t *c, const char *utf8, const char *to_id);
void frn_set_status(frn_client_t *c, int status);

const frn_station_t *frn_station_by_index(const frn_client_t *c, int index);
const frn_station_t *frn_station_by_id(const frn_client_t *c, const char *id);

/* Hilfen (auch für Tests) */
bool frn_tag(const char *line, const char *tag, char *out, size_t n);
void frn_latin1_to_utf8(const char *in, char *out, size_t n);
void frn_strip_html(char *s);

#ifdef __cplusplus
}
#endif
