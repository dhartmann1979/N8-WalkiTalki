#include "app.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "../ui/n8_ui.h"

#define OUT_CAP 8192
#define CHAT_Q 8
#define TEXT_Q 4

typedef struct {
    char from[40], time[8], text[160];
    bool own, system;
} chat_t;

/* ---- nur Netzwerk-Task ---- */
static frn_client_t frn;
static uint8_t out[OUT_CAP];
static size_t out_len;
static bool reached_online, use_backup;
static uint32_t retry_ms = 3000;
static bool tx_active;
static int16_t mic[800];

/* ---- gemeinsam (unter app_lock) ---- */
static struct {
    n8_account_t acc;
    bool acc_changed;       /* → neu verbinden */
    bool fatal;             /* Anmeldung abgelehnt: erst nach Kontoänderung wieder versuchen */
    n8_net_t net;
    char detail[64];
    char wifi[64];
    bool wifi_up;
    char access[12], server_version[24];
    n8_mode_t mode;

    /* Empfang/Senden */
    bool rx, tx, tx_wait;
    char rx_call[16], rx_info[48];
    uint32_t rx_start, tx_start;
    uint8_t level;
    char last[64];

    /* UI → Netz */
    bool want_tx;
    bool user_off;     /* von Hand getrennt */
    char dtmf_q[32];
    int dtmf_n;
    char text_q[TEXT_Q][200];
    int text_n;

    /* Netz → UI */
    n8_station_t stations[N8_MAX_STATIONS];
    int station_count;
    bool stations_dirty;
    char rooms[FRN_MAX_ROOMS][32];
    int room_count;
    bool rooms_dirty;
    chat_t chat[CHAT_Q];
    int chat_n;
    char toast[160];
    bool toast_err;
    uint16_t unread;
} sh;

/* ---------------------------------------------------------------- Hilfen */

static uint8_t level_of(const int16_t *pcm, int n) {
    int peak = 0;
    for (int i = 0; i < n; i++) {
        int v = pcm[i] < 0 ? -pcm[i] : pcm[i];
        if (v > peak) peak = v;
    }
    if (peak < 33) return 0;
    float db = 20.0f * log10f((float)peak / 32768.0f);  /* -60 … 0 dBFS */
    int l = (int)((db + 48.0f) * 100.0f / 48.0f);
    return (uint8_t)(l < 0 ? 0 : (l > 100 ? 100 : l));
}

static void toast(const char *t, bool err) {
    snprintf(sh.toast, sizeof sh.toast, "%s", t);
    sh.toast_err = err;
}

static void chat_push(const char *from, const char *text, bool own, bool system) {
    if (sh.chat_n >= CHAT_Q) {
        memmove(sh.chat, sh.chat + 1, sizeof(chat_t) * (CHAT_Q - 1));
        sh.chat_n--;
    }
    chat_t *c = &sh.chat[sh.chat_n++];
    snprintf(c->from, sizeof c->from, "%s", from);
    if (!app_clock(c->time)) c->time[0] = 0;
    snprintf(c->text, sizeof c->text, "%s", text);
    c->own = own;
    c->system = system;
}

static void fmt_last(const char *call, uint32_t ms) {
    snprintf(sh.last, sizeof sh.last, "Zuletzt: %s · %lu:%02lu", call, (unsigned long)(ms / 60000),
             (unsigned long)(ms / 1000 % 60));
}

/* ---------------------------------------------------------------- FRN → gemeinsamer Zustand */

static void frn_send_cb(void *ctx, const uint8_t *d, size_t n) {
    (void)ctx;
    if (out_len + n > OUT_CAP) return;  /* Puffer voll: Verbindung hängt, wird ohnehin neu aufgebaut */
    memcpy(out + out_len, d, n);
    out_len += n;
}

static void frn_event_cb(void *ctx, const frn_event_t *e) {
    (void)ctx;
    app_lock();
    switch (e->type) {
        case FRN_EV_STATE:
            if (e->state == FRN_ONLINE) {
                sh.net = N8_NET_ONLINE;
                reached_online = true;
                retry_ms = 3000;
                snprintf(sh.access, sizeof sh.access, "%s", frn.access);
                snprintf(sh.server_version, sizeof sh.server_version, "%s", frn.server_version);
                if (frn.net_info[0]) chat_push("", frn.net_info, false, true);
            } else if (e->state == FRN_ERROR) {
                sh.net = N8_NET_ERROR;
                if (e->fatal) sh.fatal = true;
            } else if (e->state == FRN_LOGGING_IN) {
                sh.net = N8_NET_CONNECTING;
            }
            snprintf(sh.detail, sizeof sh.detail, "%s", e->text ? e->text : "");
            break;
        case FRN_EV_STATIONS:
            sh.station_count = 0;
            for (int i = 0; i < frn.station_count && i < N8_MAX_STATIONS; i++) {
                const frn_station_t *s = &frn.stations[i];
                n8_station_t *d = &sh.stations[sh.station_count++];
                memset(d, 0, sizeof *d);
                snprintf(d->callsign, sizeof d->callsign, "%s", s->callsign);
                snprintf(d->name, sizeof d->name, "%s", s->name);
                snprintf(d->city, sizeof d->city, "%s", s->city);
                snprintf(d->band, sizeof d->band, "%s", s->band);
                d->type = s->type == '1' ? 1 : (s->type == '0' ? 2 : 0);
                d->muted = s->muted;
                d->away = s->status != '0';
                d->talking = sh.rx && frn.rx_index == i + 1;
            }
            sh.stations_dirty = true;
            break;
        case FRN_EV_ROOMS:
            sh.room_count = frn.room_count;
            memcpy(sh.rooms, frn.rooms, sizeof sh.rooms);
            sh.rooms_dirty = true;
            break;
        case FRN_EV_TEXT: {
            const frn_station_t *s = frn_station_by_id(&frn, e->from_id);
            char from[48];
            if (s) snprintf(from, sizeof from, "%s%s%s%s", e->private_msg ? "privat · " : "", s->callsign,
                            s->name[0] ? " · " : "", s->name);
            else snprintf(from, sizeof from, "%s%s", e->private_msg ? "privat · " : "", e->from_id);
            chat_push(from, e->text, false, false);
            sh.unread++;
            break;
        }
        case FRN_EV_RX_START: {
            const frn_station_t *s = frn_station_by_index(&frn, e->index);
            sh.rx = sh.mode != N8_MODE_QRT;
            sh.rx_start = frn.now;
            if (s) {
                snprintf(sh.rx_call, sizeof sh.rx_call, "%s", s->callsign);
                snprintf(sh.rx_info, sizeof sh.rx_info, "%s%s%s", s->name, s->name[0] && s->city[0] ? " · " : "", s->city);
            } else {
                snprintf(sh.rx_call, sizeof sh.rx_call, "#%d", e->index);
                sh.rx_info[0] = 0;
            }
            for (int i = 0; i < sh.station_count; i++) sh.stations[i].talking = i + 1 == e->index;
            sh.stations_dirty = true;
            break;
        }
        case FRN_EV_RX_AUDIO:
            sh.level = level_of(e->pcm, FRN_PACKET_SAMPLES);
            break;
        case FRN_EV_RX_END:
            if (sh.rx_call[0]) fmt_last(sh.rx_call, frn.now - sh.rx_start);
            sh.rx = false;
            sh.level = 0;
            for (int i = 0; i < sh.station_count; i++) sh.stations[i].talking = false;
            sh.stations_dirty = true;
            break;
        case FRN_EV_TX:
            sh.tx_wait = e->tx == FRN_TX_WAITING;
            sh.tx = e->tx == FRN_TX_ON;
            if (sh.tx) sh.tx_start = frn.now;
            if (e->tx == FRN_TX_IDLE && e->text && e->text[0]) {
                char t[96];
                snprintf(t, sizeof t, "Senden beendet: %s", e->text);
                toast(t, true);
            }
            break;
        case FRN_EV_INFO:
            if (e->level >= 1) toast(e->text, e->level == 2);
            break;
    }
    app_unlock();

    /* Ton außerhalb der Sperre ausgeben (kann kurz blockieren) */
    if (e->type == FRN_EV_RX_AUDIO && sh.mode != N8_MODE_QRT) app_audio_play(e->pcm, FRN_PACKET_SAMPLES);
}

/* ---------------------------------------------------------------- Konto */

void app_init(const n8_account_t *acc, n8_mode_t mode) {
    frn_init(&frn, frn_send_cb, frn_event_cb, NULL);
    memset(&sh, 0, sizeof sh);
    sh.acc = *acc;
    sh.mode = mode;
    sh.net = N8_NET_OFFLINE;
}

bool app_configured(void) {
    return sh.acc.server[0] && sh.acc.email[0] && sh.acc.password[0] && sh.acc.callsign[0];
}

const n8_account_t *app_account(void) { return &sh.acc; }

void app_set_account(const n8_account_t *acc) {
    app_lock();
    sh.acc = *acc;
    sh.acc_changed = true;
    sh.fatal = false;
    app_unlock();
}

void app_set_room(const char *room) {
    app_lock();
    snprintf(sh.acc.room, sizeof sh.acc.room, "%s", room);
    sh.acc_changed = true;
    app_unlock();
}

/* ---------------------------------------------------------------- Netzwerk-Seite */

bool app_net_wanted(bool *reconnect) {
    app_lock();
    bool want = app_configured() && sh.wifi_up && !sh.fatal && !sh.user_off;
    *reconnect = sh.acc_changed;
    sh.acc_changed = false;
    app_unlock();
    return want;
}

bool app_net_target(char *host, size_t n, uint16_t *port) {
    app_lock();
    bool backup = use_backup && frn.backup_host[0];
    snprintf(host, n, "%s", backup ? frn.backup_host : sh.acc.server);
    *port = backup && frn.backup_port ? frn.backup_port : (sh.acc.port ? sh.acc.port : 10024);
    app_unlock();
    return host[0] != 0;
}

void app_net_connecting(const char *host, uint16_t port) {
    app_lock();
    sh.net = N8_NET_CONNECTING;
    snprintf(sh.detail, sizeof sh.detail, "%s:%u", host, port);
    app_unlock();
}

void app_net_connected(uint32_t now) {
    frn_login_t l;
    memset(&l, 0, sizeof l);
    app_lock();
    snprintf(l.host, sizeof l.host, "%s", sh.acc.server);
    l.port = sh.acc.port;
    snprintf(l.email, sizeof l.email, "%s", sh.acc.email);
    snprintf(l.password, sizeof l.password, "%s", sh.acc.password);
    snprintf(l.callsign, sizeof l.callsign, "%s", sh.acc.callsign);
    snprintf(l.name, sizeof l.name, "%s", sh.acc.name);
    snprintf(l.band, sizeof l.band, "%s", sh.acc.band[0] ? sh.acc.band : "PC Only");
    snprintf(l.description, sizeof l.description, "N8 WalkiTalki");
    snprintf(l.country, sizeof l.country, "%s", sh.acc.country);
    snprintf(l.city, sizeof l.city, "%s", sh.acc.city);
    snprintf(l.room, sizeof l.room, "%s", sh.acc.room[0] ? sh.acc.room : "Test");
    app_unlock();
    out_len = 0;
    reached_online = false;
    tx_active = false;
    frn_begin(&frn, &l, now);
}

void app_net_failed(const char *why) {
    char t[96];
    snprintf(t, sizeof t, "Keine Verbindung: %s", why);
    app_lock();
    sh.net = N8_NET_CONNECTING;
    snprintf(sh.detail, sizeof sh.detail, "%s", why);
    app_unlock();
    if (frn.backup_host[0]) use_backup = !use_backup;
    retry_ms = retry_ms * 2 > 60000 ? 60000 : retry_ms * 2;
    (void)t;
}

void app_net_closed(const char *why) {
    if (tx_active) app_audio_mic(false);
    tx_active = false;
    frn_end(&frn, why);
    app_lock();
    if (sh.net != N8_NET_ERROR || sh.user_off) sh.net = N8_NET_OFFLINE;
    if (sh.user_off) snprintf(sh.detail, sizeof sh.detail, "von Hand getrennt");
    sh.rx = sh.tx = sh.tx_wait = false;
    sh.level = 0;
    app_unlock();
    if (!reached_online) {
        if (frn.backup_host[0]) use_backup = !use_backup;
        retry_ms = retry_ms * 2 > 60000 ? 60000 : retry_ms * 2;
    } else {
        retry_ms = 3000;
    }
    out_len = 0;
}

uint32_t app_net_retry_ms(void) { return sh.fatal ? 60000 : retry_ms; }

int app_net_data(const uint8_t *d, size_t n, uint32_t now) { return frn_feed(&frn, d, n, now); }

int app_net_tick(uint32_t now) {
    /* Wünsche der Oberfläche umsetzen */
    app_lock();
    bool want_tx = sh.want_tx && sh.mode == N8_MODE_QRV;
    bool dtmf_waiting = sh.dtmf_n > 0;
    char texts[TEXT_Q][200];
    int nt = sh.text_n;
    memcpy(texts, sh.text_q, sizeof texts);
    sh.text_n = 0;
    app_unlock();

    /* DTMF: tastet selbst auf, sendet die Töne nacheinander (150 ms Ton, 100 ms Pause) und lässt
     * 400 ms nach dem letzten Ton wieder los – außer PTT wird gehalten */
    static bool dtmf_tx;
    static uint32_t dtmf_next;
    if (dtmf_waiting && frn.state == FRN_ONLINE) dtmf_tx = true;
    if (dtmf_tx && tx_active && frn.tx == FRN_TX_ON && dtmf_waiting && (int32_t)(now - dtmf_next) >= 0 &&
        !app_audio_dtmf_busy()) {
        app_lock();
        char k = sh.dtmf_q[0];
        memmove(sh.dtmf_q, sh.dtmf_q + 1, --sh.dtmf_n);
        app_unlock();
        app_audio_dtmf(k);
        dtmf_next = now + 250;
    }
    if (dtmf_tx && !dtmf_waiting && !app_audio_dtmf_busy() && (int32_t)(now - dtmf_next) >= 150) dtmf_tx = false;
    if (frn.state != FRN_ONLINE) dtmf_tx = false;
    want_tx = want_tx || dtmf_tx;

    for (int i = 0; i < nt; i++) frn_send_text(&frn, texts[i], "");

    if (want_tx && !tx_active && frn.state == FRN_ONLINE) {
        tx_active = true;
        frn_tx_begin(&frn);
        app_audio_mic(true);
    } else if (!want_tx && tx_active) {
        tx_active = false;
        app_audio_mic(false);
        /* Rest aus dem Mikrofon noch mitsenden */
        int n;
        while ((n = app_audio_record(mic, 800)) > 0) frn_tx_audio(&frn, mic, n);
        frn_tx_end(&frn);
    }
    if (tx_active) {
        int n;
        while ((n = app_audio_record(mic, 800)) > 0) {
            frn_tx_audio(&frn, mic, n);
            app_lock();
            sh.level = level_of(mic, n);
            app_unlock();
        }
        if (frn.tx == FRN_TX_IDLE && frn.state == FRN_ONLINE) {
            /* Server hat das Senden beendet (keine Freigabe) */
            app_audio_mic(false);
            tx_active = false;
            dtmf_tx = false;
            app_lock();
            sh.want_tx = false;
            sh.dtmf_n = 0;
            app_unlock();
        }
    }
    return frn_tick(&frn, now);
}

size_t app_net_take(uint8_t *buf, size_t max) {
    size_t n = out_len < max ? out_len : max;
    memcpy(buf, out, n);
    memmove(out, out + n, out_len - n);
    out_len -= n;
    return n;
}

void app_net_wifi(bool up, const char *info) {
    app_lock();
    sh.wifi_up = up;
    snprintf(sh.wifi, sizeof sh.wifi, "%s", info);
    app_unlock();
}

/* ---------------------------------------------------------------- Oberflächen-Seite */

void app_ui_ptt(bool pressed) {
    app_lock();
    sh.want_tx = pressed;
    app_unlock();
}

void app_ui_connect(bool on) {
    app_lock();
    sh.user_off = !on;
    if (on) {
        sh.fatal = false;       /* nach einem Fehler (z. B. falsches Passwort) erneut versuchen */
        sh.acc_changed = true;  /* sofort verbinden, nicht erst nach der Wartezeit */
    } else {
        sh.want_tx = false;
        sh.dtmf_n = 0;
    }
    app_unlock();
}

bool app_ui_connected_wanted(void) {
    app_lock();
    bool on = !sh.user_off;
    app_unlock();
    return on;
}

void app_ui_dtmf(char key) {
    app_lock();
    if (sh.mode == N8_MODE_QRV && sh.dtmf_n < (int)sizeof sh.dtmf_q) sh.dtmf_q[sh.dtmf_n++] = key;
    app_unlock();
}

void app_ui_mode(n8_mode_t mode) {
    app_lock();
    sh.mode = mode;
    if (mode != N8_MODE_QRV) {
        sh.want_tx = false;
        sh.dtmf_n = 0;
    }
    app_unlock();
}

void app_ui_send_text(const char *text) {
    app_lock();
    if (sh.text_n < TEXT_Q) snprintf(sh.text_q[sh.text_n++], 200, "%s", text);
    char me[40];
    snprintf(me, sizeof me, "%s", sh.acc.callsign);
    app_unlock();
    (void)me;
}

void app_ui_sync(n8_model_t *m, uint32_t now) {
    chat_t chat[CHAT_Q];
    int chat_n;
    char toast_text[160] = "";
    bool toast_err = false;
    bool st_dirty, rooms_dirty;
    static n8_station_t st[N8_MAX_STATIONS];
    int st_n = 0;
    static char rooms[FRN_MAX_ROOMS][32];
    int room_n = 0;
    char net[160];

    app_lock();
    m->net = sh.net;
    snprintf(m->room, sizeof m->room, "%s", sh.acc.room);
    m->stations = (uint16_t)sh.station_count;
    m->wifi = sh.wifi_up;
    m->mode = sh.mode;
    m->rx = sh.rx;
    m->tx = sh.tx || sh.tx_wait;
    if (m->tx) {
        snprintf(m->callsign, sizeof m->callsign, "%s", sh.acc.callsign);
        m->talk_ms = sh.tx ? now - sh.tx_start : 0;
    } else if (m->rx) {
        snprintf(m->callsign, sizeof m->callsign, "%s", sh.rx_call);
        snprintf(m->info, sizeof m->info, "%s", sh.rx_info);
        m->talk_ms = now - sh.rx_start;
    }
    m->level = sh.level;
    snprintf(m->last, sizeof m->last, "%s", sh.last);
    snprintf(m->own_call, sizeof m->own_call, "%s", sh.acc.callsign);
    m->unread = (uint16_t)(m->unread + sh.unread);
    sh.unread = 0;

    chat_n = sh.chat_n;
    memcpy(chat, sh.chat, sizeof(chat_t) * (size_t)chat_n);
    sh.chat_n = 0;
    if (sh.toast[0]) {
        snprintf(toast_text, sizeof toast_text, "%s", sh.toast);
        toast_err = sh.toast_err;
        sh.toast[0] = 0;
    }
    st_dirty = sh.stations_dirty;
    if (st_dirty) {
        st_n = sh.station_count;
        memcpy(st, sh.stations, sizeof(n8_station_t) * (size_t)st_n);
        sh.stations_dirty = false;
    }
    rooms_dirty = sh.rooms_dirty;
    if (rooms_dirty) {
        room_n = sh.room_count;
        memcpy(rooms, sh.rooms, sizeof rooms);
        sh.rooms_dirty = false;
    }
    const char *st_txt = sh.net == N8_NET_ONLINE ? "FRN online" : sh.net == N8_NET_CONNECTING ? "FRN verbinde" :
                         sh.net == N8_NET_ERROR ? "FRN Fehler" : "FRN getrennt";
    if (!app_configured()) snprintf(net, sizeof net, "%s · FRN-Konto fehlt – unten eintragen", sh.wifi[0] ? sh.wifi : "WLAN fehlt");
    else if (sh.net == N8_NET_ONLINE)
        snprintf(net, sizeof net, "%s · %s, Server %s · Zugang %s", sh.wifi, st_txt, sh.server_version, sh.access);
    else snprintf(net, sizeof net, "%s · %s %s", sh.wifi, st_txt, sh.detail);
    app_unlock();

    if (!app_clock(m->clock)) snprintf(m->clock, sizeof m->clock, "--:--");
    for (int i = 0; i < chat_n; i++) n8_ui_chat_add(chat[i].from, chat[i].time, chat[i].text, chat[i].own, chat[i].system);
    if (st_dirty) n8_ui_set_stations(st, st_n);
    if (rooms_dirty) n8_ui_set_rooms((const char(*)[32])rooms, room_n);
    if (toast_text[0]) n8_ui_toast(toast_text, toast_err);
    n8_ui_set_net_info(net);
}
