#include "frn_client.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define RX_TIMEOUT_MS    900
#define KEEPALIVE_MS     1000
#define DEAD_MS          30000
#define TX_GRANT_MS      3000
#define POLL_IDLE_MS     20

/* ---------------------------------------------------------------- Hilfen */

static void emit(frn_client_t *c, frn_event_t *e) {
    if (c->event) c->event(c->ctx, e);
}

static void info(frn_client_t *c, int level, const char *text) {
    frn_event_t e = {.type = FRN_EV_INFO, .level = level, .text = text};
    emit(c, &e);
}

static void set_state(frn_client_t *c, frn_state_t s, const char *text, bool fatal) {
    c->state = s;
    frn_event_t e = {.type = FRN_EV_STATE, .state = s, .text = text ? text : "", .fatal = fatal};
    emit(c, &e);
}

static void raw(frn_client_t *c, const uint8_t *d, size_t n) {
    if (c->send) c->send(c->ctx, d, n);
}

/* UTF-8 → Latin-1, Zeichen außerhalb werden zu „?“; <, >, CR, LF fliegen raus (würden das Protokoll stören) */
static void utf8_to_latin1(const char *in, char *out, size_t n, bool clean) {
    size_t o = 0;
    const unsigned char *p = (const unsigned char *)in;
    while (*p && o + 1 < n) {
        unsigned int cp;
        if (*p < 0x80) cp = *p++;
        else if ((*p & 0xE0) == 0xC0 && p[1]) { cp = ((p[0] & 0x1F) << 6) | (p[1] & 0x3F); p += 2; }
        else if ((*p & 0xF0) == 0xE0 && p[1] && p[2]) { cp = 0xFFFF; p += 3; }
        else if ((*p & 0xF8) == 0xF0 && p[1] && p[2] && p[3]) { cp = 0xFFFF; p += 4; }
        else { cp = '?'; p++; }
        if (clean && (cp == '<' || cp == '>')) cp = ' ';
        if (cp == '\r' || cp == '\n') { if (clean) cp = ' '; else continue; }
        out[o++] = (char)(cp <= 0xFF ? cp : '?');
    }
    out[o] = 0;
}

void frn_latin1_to_utf8(const char *in, char *out, size_t n) {
    size_t o = 0;
    for (const unsigned char *p = (const unsigned char *)in; *p && o + 1 < n; p++) {
        if (*p < 0x80) out[o++] = (char)*p;
        else {
            if (o + 2 >= n) break;
            out[o++] = (char)(0xC0 | (*p >> 6));
            out[o++] = (char)(0x80 | (*p & 0x3F));
        }
    }
    out[o] = 0;
}

static void cmd(frn_client_t *c, const char *text) {
    if (strcmp(text, "P") == 0 && !c->p_sent_ms) c->p_sent_ms = c->now ? c->now : 1;
    raw(c, (const uint8_t *)text, strlen(text));
    raw(c, (const uint8_t *)"\r\n", 2);
}

bool frn_tag(const char *line, const char *tag, char *out, size_t n) {
    char open[24], close[24];
    snprintf(open, sizeof open, "<%s>", tag);
    snprintf(close, sizeof close, "</%s>", tag);
    const char *a = strstr(line, open);
    if (!a) { if (n) out[0] = 0; return false; }
    a += strlen(open);
    const char *b = strstr(a, close);
    if (!b) { if (n) out[0] = 0; return false; }
    size_t l = (size_t)(b - a);
    if (l >= n) l = n - 1;
    memcpy(out, a, l);
    out[l] = 0;
    return true;
}

/* Latin-1-Feld lesen und als UTF-8 ablegen */
static void tag_utf8(const char *line, const char *tag, char *out, size_t n) {
    char tmp[256];
    frn_tag(line, tag, tmp, sizeof tmp);
    frn_latin1_to_utf8(tmp, out, n);
}

void frn_strip_html(char *s) {
    char *o = s;
    for (char *p = s; *p;) {
        if (*p == '<') {
            if ((p[1] == 'b' || p[1] == 'B') && (p[2] == 'r' || p[2] == 'R')) *o++ = '\n';
            char *e = strchr(p, '>');
            if (!e) break;
            p = e + 1;
        } else *o++ = *p++;
    }
    *o = 0;
    /* vorne/hinten Leerraum */
    char *a = s;
    while (*a && isspace((unsigned char)*a)) a++;
    if (a != s) memmove(s, a, strlen(a) + 1);
    size_t l = strlen(s);
    while (l && isspace((unsigned char)s[l - 1])) s[--l] = 0;
}

static void trim(char *s) {
    char *a = s;
    while (*a == ' ') a++;
    if (a != s) memmove(s, a, strlen(a) + 1);
    size_t l = strlen(s);
    while (l && (s[l - 1] == ' ')) s[--l] = 0;
}

/* ---------------------------------------------------------------- Puffer */

/* Zeile ab Position off; liefert Länge inkl. Zeilenende oder 0, wenn unvollständig */
static size_t line_at(const frn_client_t *c, size_t off, size_t *text_len) {
    for (size_t i = off; i < c->len; i++) {
        if (c->buf[i] == '\n') {
            size_t l = i - off;
            if (l && c->buf[i - 1] == '\r') l--;
            *text_len = l;
            return i - off + 1;
        }
    }
    return 0;
}

static void copy_line(const frn_client_t *c, size_t off, size_t l, char *out, size_t n) {
    if (l >= n) l = n - 1;
    memcpy(out, c->buf + off, l);
    out[l] = 0;
}

/* Liste ab off: „N\r\n“ + N Zeilen. Liefert Gesamtlänge oder 0 (unvollständig) und die Zeilenpositionen */
#define MAX_LINES 96
typedef struct { size_t off, len; } span_t;

static size_t list_at(const frn_client_t *c, size_t off, span_t *lines, int *count) {
    size_t tl, n0 = line_at(c, off, &tl);
    if (!n0) return 0;
    char num[12];
    copy_line(c, off, tl, num, sizeof num);
    int n = atoi(num);
    if (n < 0) n = 0;
    size_t pos = off + n0;
    int k = 0;
    for (int i = 0; i < n; i++) {
        size_t l, used = line_at(c, pos, &l);
        if (!used) return 0;
        if (k < MAX_LINES) { lines[k].off = pos; lines[k].len = l; k++; }
        pos += used;
    }
    *count = k;
    return pos - off;
}

/* ---------------------------------------------------------------- Empfang */

static void rx_stop(frn_client_t *c) {
    if (!c->rx_active) return;
    c->rx_active = false;
    frn_event_t e = {.type = FRN_EV_RX_END};
    emit(c, &e);
}

static void on_voice(frn_client_t *c, int index, const uint8_t *data) {
    if (c->rx_active && index != c->rx_index) rx_stop(c);
    if (!c->rx_active) {
        c->rx_active = true;
        c->rx_index = index;
        frn_gsm_destroy(c->gsm_rx);
        c->gsm_rx = frn_gsm_create();
        frn_event_t e = {.type = FRN_EV_RX_START, .index = index};
        emit(c, &e);
    }
    c->rx_last_voice_ms = c->now;
    frn_gsm_decode(c->gsm_rx, data, c->pcm);
    frn_event_t e = {.type = FRN_EV_RX_AUDIO, .index = index, .pcm = c->pcm};
    emit(c, &e);
}

static void send_voice(frn_client_t *c, const uint8_t *pkt) {
    raw(c, (const uint8_t *)"TX1\r\n", 5);
    raw(c, pkt, FRN_PACKET_BYTES);
    c->tx_packets++;
}

static void tx_close(frn_client_t *c, const char *reason) {
    cmd(c, "RX0");
    c->tx = FRN_TX_IDLE;
    c->tx_late_end = false;
    c->tx_pending_n = 0;
    c->tx_fill = 0;
    frn_event_t e = {.type = FRN_EV_TX, .tx = FRN_TX_IDLE, .text = reason ? reason : ""};
    emit(c, &e);
}

static void on_do_tx(frn_client_t *c) {
    if (c->tx == FRN_TX_WAITING) {
        c->tx = FRN_TX_ON;
        frn_event_t e = {.type = FRN_EV_TX, .tx = FRN_TX_ON, .text = ""};
        emit(c, &e);
        for (int i = 0; i < c->tx_pending_n; i++) send_voice(c, c->tx_pending[i]);
        c->tx_pending_n = 0;
        if (c->tx_late_end) tx_close(c, NULL);
    } else if (c->tx == FRN_TX_IDLE) {
        cmd(c, "RX0");  /* verspätete Freigabe – sofort wieder abgeben */
    }
}

static void parse_station(const char *line_l1, frn_station_t *s) {
    memset(s, 0, sizeof *s);
    char on[96], tmp[8];
    tag_utf8(line_l1, "ON", on, sizeof on);
    char *comma = strchr(on, ',');
    if (comma) {
        *comma = 0;
        snprintf(s->name, sizeof s->name, "%s", comma + 1);
        trim(s->name);
    }
    snprintf(s->callsign, sizeof s->callsign, "%s", on);
    trim(s->callsign);
    tag_utf8(line_l1, "CT", s->city, sizeof s->city);
    tag_utf8(line_l1, "NN", s->country, sizeof s->country);
    tag_utf8(line_l1, "BC", s->band, sizeof s->band);
    frn_tag(line_l1, "ID", s->id, sizeof s->id);
    frn_tag(line_l1, "IP", s->ip, sizeof s->ip);
    frn_tag(line_l1, "CL", tmp, sizeof tmp);
    s->type = tmp[0] ? tmp[0] : '2';
    frn_tag(line_l1, "S", tmp, sizeof tmp);
    s->status = tmp[0] ? tmp[0] : '0';
    frn_tag(line_l1, "M", tmp, sizeof tmp);
    s->muted = tmp[0] == '1';
}

/* Verarbeitet ein vollständiges Paket am Pufferanfang; liefert verbrauchte Bytes, 0 = unvollständig, -1 = Fehler */
static long parse_one(frn_client_t *c) {
    if (c->phase < 2) {
        size_t tl, used = line_at(c, 0, &tl);
        if (!used) return 0;
        char line[512];
        copy_line(c, 0, tl, line, sizeof line);
        if (c->phase == 0) {
            snprintf(c->server_version, sizeof c->server_version, "%s", line);
            c->phase = 1;
            return (long)used;
        }
        char sv[24];
        frn_tag(line, "AL", c->access, sizeof c->access);
        if (frn_tag(line, "SV", sv, sizeof sv)) snprintf(c->server_version, sizeof c->server_version, "%s", sv);
        frn_tag(line, "ID", c->own_id, sizeof c->own_id);
        frn_tag(line, "BN", c->backup_host, sizeof c->backup_host);
        char bp[8];
        frn_tag(line, "BP", bp, sizeof bp);
        c->backup_port = (uint16_t)atoi(bp);
        tag_utf8(line, "MT", c->net_info, sizeof c->net_info);
        frn_strip_html(c->net_info);
        if (strcmp(c->access, "WRONG") == 0) {
            const char *m = "FRN-Anmeldung abgelehnt: E-Mail oder Passwort falsch (oder Konto noch nicht freigeschaltet).";
            info(c, 2, m);
            set_state(c, FRN_ERROR, m, true);
            return -1;
        }
        if (strcmp(c->access, "BLOCK") == 0) {
            const char *m = "FRN-Anmeldung abgelehnt: dieses Konto ist auf dem Server gesperrt.";
            info(c, 2, m);
            set_state(c, FRN_ERROR, m, true);
            return -1;
        }
        if (!c->access[0]) {
            info(c, 2, "Unerwartete Antwort des FRN-Servers");
            set_state(c, FRN_ERROR, "Unerwartete Antwort des Servers", false);
            return -1;
        }
        c->phase = 2;
        char t[96];
        snprintf(t, sizeof t, "%s · %s", c->login.room, c->access);
        set_state(c, FRN_ONLINE, t, false);
        cmd(c, "RX0");
        cmd(c, "P");
        return (long)used;
    }

    if (c->len < 1) return 0;
    uint8_t type = c->buf[0];
    span_t lines[MAX_LINES];
    int n = 0;
    size_t used;
    char l[512];
    switch (type) {
        case 0:
            c->p_due_ms = c->now + POLL_IDLE_MS;
            return 1;
        case 1:
            if (c->len < 3) return 0;
            on_do_tx(c);
            return 3;
        case 2:
            if (c->len < 3 + FRN_PACKET_BYTES) return 0;
            on_voice(c, (c->buf[1] << 8) | c->buf[2], c->buf + 3);
            cmd(c, "P");
            return 3 + FRN_PACKET_BYTES;
        case 3:
            if (c->len < 3) return 0;
            used = list_at(c, 3, lines, &n);
            if (!used) return 0;
            c->talker_from_list = (c->buf[1] << 8) | c->buf[2];
            if (c->talker_from_list == 0 && c->rx_active && c->now - c->rx_last_voice_ms > 400) rx_stop(c);
            c->station_count = 0;
            for (int i = 0; i < n && i < FRN_MAX_STATIONS; i++) {
                copy_line(c, lines[i].off, lines[i].len, l, sizeof l);
                parse_station(l, &c->stations[c->station_count++]);
            }
            {
                frn_event_t e = {.type = FRN_EV_STATIONS};
                emit(c, &e);
            }
            cmd(c, "P");
            return (long)(3 + used);
        case 4:
            used = list_at(c, 1, lines, &n);
            if (!used) return 0;
            if (n >= 2) {
                char from[32], text[512], kind[8] = "";
                copy_line(c, lines[0].off, lines[0].len, from, sizeof from);
                copy_line(c, lines[1].off, lines[1].len, l, sizeof l);
                frn_latin1_to_utf8(l, text, sizeof text);
                frn_strip_html(text);
                if (n > 2) copy_line(c, lines[2].off, lines[2].len, kind, sizeof kind);
                trim(kind);
                frn_event_t e = {.type = FRN_EV_TEXT, .from_id = from, .text = text,
                                 .private_msg = (kind[0] == 'P' || kind[0] == 'p')};
                emit(c, &e);
            }
            cmd(c, "P");
            return (long)(1 + used);
        case 5:
            used = list_at(c, 1, lines, &n);
            if (!used) return 0;
            c->room_count = 0;
            for (int i = 0; i < n && c->room_count < FRN_MAX_ROOMS; i++) {
                copy_line(c, lines[i].off, lines[i].len, l, sizeof l);
                char u[96];
                frn_latin1_to_utf8(l, u, sizeof u);
                frn_strip_html(u);
                if (u[0]) snprintf(c->rooms[c->room_count++], sizeof c->rooms[0], "%s", u);
            }
            {
                frn_event_t e = {.type = FRN_EV_ROOMS};
                emit(c, &e);
            }
            cmd(c, "P");
            return (long)(1 + used);
        case 6: case 7: case 8: case 9: case 10:
            /* Moderationslisten: hier nicht angezeigt, nur überspringen */
            used = list_at(c, 1, lines, &n);
            if (!used) return 0;
            cmd(c, "P");
            return (long)(1 + used);
        default: {
            char m[80];
            snprintf(m, sizeof m, "Unbekannter FRN-Pakettyp %u – Verbindung wird neu aufgebaut", type);
            info(c, 1, m);
            return -1;
        }
    }
}

/* ---------------------------------------------------------------- Schnittstelle */

void frn_init(frn_client_t *c, frn_send_fn send, frn_event_fn event, void *ctx) {
    memset(c, 0, sizeof *c);
    c->send = send;
    c->event = event;
    c->ctx = ctx;
    c->cap = 8192;
    c->buf = (uint8_t *)malloc(c->cap);
}

void frn_free(frn_client_t *c) {
    frn_gsm_destroy(c->gsm_rx);
    frn_gsm_destroy(c->gsm_tx);
    free(c->buf);
    c->buf = NULL;
    c->gsm_rx = c->gsm_tx = NULL;
}

void frn_begin(frn_client_t *c, const frn_login_t *l, uint32_t now) {
    c->login = *l;
    c->now = now;
    c->len = 0;
    c->phase = 0;
    c->access[0] = c->own_id[0] = 0;
    c->station_count = c->room_count = 0;
    c->last_rx_ms = now;
    c->p_due_ms = 0;
    c->p_sent_ms = 0;
    c->tx = FRN_TX_IDLE;
    c->rx_active = false;
    set_state(c, FRN_LOGGING_IN, l->room, false);

    char email[64], pw[64], on[64], band[40], ds[56], nn[32], ct[56], nt[40], who[56];
    utf8_to_latin1(l->email, email, sizeof email, true);
    utf8_to_latin1(l->password, pw, sizeof pw, true);
    snprintf(who, sizeof who, "%s, %s", l->callsign, l->name);
    utf8_to_latin1(who, on, sizeof on, true);
    utf8_to_latin1(l->band, band, sizeof band, true);
    utf8_to_latin1(l->description, ds, sizeof ds, true);
    utf8_to_latin1(l->country, nn, sizeof nn, true);
    utf8_to_latin1(l->city, ct, sizeof ct, true);
    utf8_to_latin1(l->room, nt, sizeof nt, true);
    char line[512];
    snprintf(line, sizeof line,
             "CT:<VX>2014003</VX><EA>%s</EA><PW>%s</PW><ON>%s</ON><CL>2</CL><BC>%s</BC><DS>%s</DS><NN>%s</NN><CT>%s</CT><NT>%s</NT>",
             email, pw, on, band, ds, nn, ct, nt);
    cmd(c, line);
}

void frn_end(frn_client_t *c, const char *reason) {
    rx_stop(c);
    if (c->tx != FRN_TX_IDLE) {
        c->tx = FRN_TX_IDLE;
        frn_event_t e = {.type = FRN_EV_TX, .tx = FRN_TX_IDLE, .text = "Verbindung getrennt"};
        emit(c, &e);
    }
    c->station_count = 0;
    frn_event_t e = {.type = FRN_EV_STATIONS};
    emit(c, &e);
    c->len = 0;
    c->phase = 0;
    if (c->state != FRN_ERROR) set_state(c, FRN_OFFLINE, reason, false);
}

int frn_feed(frn_client_t *c, const uint8_t *data, size_t n, uint32_t now) {
    c->now = now;
    c->last_rx_ms = now;
    if (c->p_sent_ms) {
        float ms = (float)(now - c->p_sent_ms);
        c->rtt_ms = c->rtt_ms == 0 ? ms : c->rtt_ms * 0.9f + ms * 0.1f;
        c->p_sent_ms = 0;
    }
    if (c->len + n > c->cap) {
        size_t nc = c->cap;
        while (c->len + n > nc) nc *= 2;
        if (nc > 65536) return -1;  /* so groß wird kein FRN-Paket */
        uint8_t *nb = (uint8_t *)realloc(c->buf, nc);
        if (!nb) return -1;
        c->buf = nb;
        c->cap = nc;
    }
    memcpy(c->buf + c->len, data, n);
    c->len += n;
    for (;;) {
        long used = parse_one(c);
        if (used < 0) return -1;
        if (used == 0) break;
        memmove(c->buf, c->buf + used, c->len - (size_t)used);
        c->len -= (size_t)used;
    }
    return 0;
}

int frn_tick(frn_client_t *c, uint32_t now) {
    c->now = now;
    if (c->phase != 2) {
        if (c->phase < 2 && now - c->last_rx_ms > 15000) return -1;  /* keine Antwort auf die Anmeldung */
        return 0;
    }
    if (c->p_due_ms && (int32_t)(now - c->p_due_ms) >= 0) {
        c->p_due_ms = 0;
        cmd(c, "P");
    } else if (now - c->last_rx_ms > KEEPALIVE_MS && !c->p_sent_ms) {
        cmd(c, "P");
    }
    if (c->rx_active && now - c->rx_last_voice_ms > RX_TIMEOUT_MS) rx_stop(c);
    if (c->tx == FRN_TX_WAITING && now - c->tx_wait_since > TX_GRANT_MS) {
        info(c, 1, "Keine Sendefreigabe vom Server (Raum belegt oder stumm geschaltet)");
        tx_close(c, "keine Freigabe");
    }
    if (now - c->last_rx_ms > DEAD_MS) return -1;
    return 0;
}

void frn_tx_begin(frn_client_t *c) {
    if (c->state != FRN_ONLINE) return;
    frn_gsm_destroy(c->gsm_tx);
    c->gsm_tx = frn_gsm_create();
    c->tx_fill = 0;
    c->tx_pending_n = 0;
    c->tx_late_end = false;
    c->tx_packets = 0;
    c->tx = FRN_TX_WAITING;
    c->tx_wait_since = c->now;
    frn_event_t e = {.type = FRN_EV_TX, .tx = FRN_TX_WAITING, .text = ""};
    emit(c, &e);
    cmd(c, "TX0");
}

static void tx_packet(frn_client_t *c) {
    uint8_t pkt[FRN_PACKET_BYTES];
    frn_gsm_encode(c->gsm_tx, c->tx_buf, pkt);
    c->tx_fill = 0;
    if (c->tx == FRN_TX_ON) send_voice(c, pkt);
    else if (c->tx_pending_n < 8) memcpy(c->tx_pending[c->tx_pending_n++], pkt, FRN_PACKET_BYTES);
}

void frn_tx_audio(frn_client_t *c, const int16_t *pcm, int n) {
    if (c->tx == FRN_TX_IDLE || !c->gsm_tx) return;
    while (n > 0) {
        int k = FRN_PACKET_SAMPLES - c->tx_fill;
        if (k > n) k = n;
        memcpy(c->tx_buf + c->tx_fill, pcm, (size_t)k * 2);
        c->tx_fill += k;
        pcm += k;
        n -= k;
        if (c->tx_fill == FRN_PACKET_SAMPLES) tx_packet(c);
    }
}

void frn_tx_end(frn_client_t *c) {
    if (c->tx == FRN_TX_IDLE) return;
    if (c->tx_fill > 0 && c->gsm_tx) {
        memset(c->tx_buf + c->tx_fill, 0, (size_t)(FRN_PACKET_SAMPLES - c->tx_fill) * 2);
        tx_packet(c);
    }
    if (c->tx == FRN_TX_WAITING) {
        c->tx_late_end = true;  /* Freigabe kommt evtl. noch – dann Vorrat senden und beenden */
        return;
    }
    tx_close(c, NULL);
}

void frn_send_text(frn_client_t *c, const char *utf8, const char *to_id) {
    char m[420];
    utf8_to_latin1(utf8, m, sizeof m, true);
    trim(m);
    if (!m[0]) return;
    char line[480];
    snprintf(line, sizeof line, "TM:<ID>%s</ID><MS>%s</MS>", to_id ? to_id : "", m);
    cmd(c, line);
}

void frn_set_status(frn_client_t *c, int status) {
    char b[12];
    snprintf(b, sizeof b, "ST:%d", status);
    cmd(c, b);
}

const frn_station_t *frn_station_by_index(const frn_client_t *c, int index) {
    return index >= 1 && index <= c->station_count ? &c->stations[index - 1] : NULL;
}

const frn_station_t *frn_station_by_id(const frn_client_t *c, const char *id) {
    for (int i = 0; i < c->station_count; i++)
        if (strcmp(c->stations[i].id, id) == 0) return &c->stations[i];
    return NULL;
}
