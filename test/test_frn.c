// FRN-Protokoll gegen einen kleinen Test-Server im Speicher – dieselben Fälle wie im N8-Client
// (test/frn_client_test.dart dort).
#include <stdlib.h>
#include <string.h>

#include "../src/frn/frn_client.h"
#include "test.h"

/* ---- Test-Server ---- */
static struct {
    uint8_t in[65536];   /* vom Client gesendet */
    size_t in_len;
    char access[12];
    int voice_packets;
    char cmds[64][512];
    int ncmds;
} srv;

static struct {
    int stations, rooms, texts, rx_start, rx_audio, rx_end, tx_on, tx_idle, errors;
    int rx_index;
    char text[256], from[32];
    bool fatal;
    frn_state_t state;
} ev;

static frn_client_t cl;
static uint32_t now = 1000;

static void on_send(void *ctx, const uint8_t *d, size_t n) {
    (void)ctx;
    memcpy(srv.in + srv.in_len, d, n);
    srv.in_len += n;
}

static void on_event(void *ctx, const frn_event_t *e) {
    (void)ctx;
    switch (e->type) {
        case FRN_EV_STATE: ev.state = e->state; ev.fatal = e->fatal; break;
        case FRN_EV_STATIONS: ev.stations++; break;
        case FRN_EV_ROOMS: ev.rooms++; break;
        case FRN_EV_TEXT:
            ev.texts++;
            snprintf(ev.text, sizeof ev.text, "%s", e->text);
            snprintf(ev.from, sizeof ev.from, "%s", e->from_id);
            break;
        case FRN_EV_RX_START: ev.rx_start++; ev.rx_index = e->index; break;
        case FRN_EV_RX_AUDIO: ev.rx_audio++; break;
        case FRN_EV_RX_END: ev.rx_end++; break;
        case FRN_EV_TX: if (e->tx == FRN_TX_ON) ev.tx_on++; else if (e->tx == FRN_TX_IDLE) ev.tx_idle++; break;
        case FRN_EV_INFO: if (e->level == 2) ev.errors++; break;
    }
}

/* Vom Client gesendete Zeilen auswerten (TX1 + 325 Byte Sprache zählen) */
static void srv_drain(void) {
    size_t pos = 0;
    for (;;) {
        uint8_t *nl = memchr(srv.in + pos, '\n', srv.in_len - pos);
        if (!nl) break;
        size_t l = (size_t)(nl - (srv.in + pos));
        char line[512];
        size_t k = l && srv.in[pos + l - 1] == '\r' ? l - 1 : l;
        if (k > 511) k = 511;
        memcpy(line, srv.in + pos, k);
        line[k] = 0;
        pos += l + 1;
        if (strcmp(line, "TX1") == 0) {
            srv.voice_packets++;
            pos += FRN_PACKET_BYTES;
            continue;
        }
        if (strcmp(line, "P") == 0) continue;
        if (srv.ncmds < 64) snprintf(srv.cmds[srv.ncmds++], 512, "%s", line);
    }
    memmove(srv.in, srv.in + pos, srv.in_len - pos);
    srv.in_len -= pos;
}

static bool has_cmd(const char *prefix) {
    for (int i = 0; i < srv.ncmds; i++)
        if (strncmp(srv.cmds[i], prefix, strlen(prefix)) == 0) return true;
    return false;
}

static int feed(const void *d, size_t n) { return frn_feed(&cl, (const uint8_t *)d, n, now); }
static int feeds(const char *s) { return feed(s, strlen(s)); }

static void setup(const char *access) {
    memset(&srv, 0, sizeof srv);
    memset(&ev, 0, sizeof ev);
    snprintf(srv.access, sizeof srv.access, "%s", access);
    frn_init(&cl, on_send, on_event, NULL);
    frn_login_t l = {.host = "127.0.0.1", .port = 10024, .email = "daniel@example.org", .password = "geheim",
                     .callsign = "DO1ADN", .name = "Daniel", .band = "PC Only", .description = "N8 WalkiTalki",
                     .country = "Germany", .city = "Minden - JO42", .room = "Test"};
    frn_begin(&cl, &l, now);
}

static int login_ok(void) {
    char r[256];
    snprintf(r, sizeof r,
             "2014003\r\n<MT>Willkommen</MT><SV>4.15.0</SV><AL>%s</AL><BN>backup.example</BN><BP>10025</BP><ID>me1</ID><NT>Test</NT>\r\n",
             srv.access);
    return feeds(r);
}

static void list(int type, const char **lines, int n) {
    uint8_t b[4096];
    size_t o = 0;
    b[o++] = (uint8_t)type;
    o += (size_t)sprintf((char *)b + o, "%d\r\n", n);
    for (int i = 0; i < n; i++) o += (size_t)sprintf((char *)b + o, "%s\r\n", lines[i]);
    feed(b, o);
}

static void clients(int talker) {
    const char *l[] = {
        "<S>0</S><M>0</M><NN>Germany</NN><CT>Minden - JO42</CT><BC>PC Only</BC><CL>2</CL><ON>DO1ADN, Daniel</ON><ID>me1</ID><DS>N8</DS><IP>ip1</IP>",
        "<S>2</S><M>1</M><NN>Germany</NN><CT>Bielefeld - Mitte</CT><BC>446.00625FM CTC88.5</BC><CL>1</CL><ON>DL2XYZ, Anke</ON><ID>c2</ID><DS></DS><IP>ip2</IP>",
        "<S>0</S><M>0</M><NN>Germany</NN><CT>L\xFC" "bbecke</CT><BC>PC Only</BC><CL>2</CL><ON>DF3OPS, J\xFCrgen</ON><ID>c3</ID><DS></DS><IP>ip3</IP>",
    };
    uint8_t b[4096];
    size_t o = 0;
    b[o++] = 3;
    b[o++] = (uint8_t)(talker >> 8);
    b[o++] = (uint8_t)talker;
    o += (size_t)sprintf((char *)b + o, "3\r\n");
    for (int i = 0; i < 3; i++) o += (size_t)sprintf((char *)b + o, "%s\r\n", l[i]);
    feed(b, o);
}

static void voice(int index) {
    uint8_t b[3 + FRN_PACKET_BYTES];
    b[0] = 2;
    b[1] = (uint8_t)(index >> 8);
    b[2] = (uint8_t)index;
    frn_gsm_t *g = frn_gsm_create();
    int16_t tone[FRN_PACKET_SAMPLES];
    for (int i = 0; i < FRN_PACKET_SAMPLES; i++) tone[i] = (i % 16) < 8 ? 6000 : -6000;
    frn_gsm_encode(g, tone, b + 3);
    frn_gsm_destroy(g);
    /* in zwei Teilen, wie über TCP üblich */
    feed(b, 100);
    feed(b + 100, sizeof b - 100);
}

void test_frn(void) {
    /* Anmeldung, Räume und Stationsliste */
    setup("OK");
    srv_drain();
    CHECK(has_cmd("CT:<VX>2014003</VX><EA>daniel@example.org</EA><PW>geheim</PW><ON>DO1ADN, Daniel</ON><CL>2</CL>"),
          "Anmeldezeile im FRN-Format");
    CHECK(strstr(srv.cmds[0], "<NT>Test</NT>") != NULL, "Raum in der Anmeldung");
    CHECK(login_ok() == 0 && cl.state == FRN_ONLINE, "Anmeldung angenommen");
    CHECK(strcmp(cl.own_id, "me1") == 0 && strcmp(cl.backup_host, "backup.example") == 0 && cl.backup_port == 10025,
          "eigene ID und Backup-Server");
    srv_drain();
    CHECK(has_cmd("RX0"), "RX0 nach der Anmeldung");
    const char *rooms[] = {"Test", "Nachtschicht"};
    list(5, rooms, 2);
    CHECK(ev.rooms == 1 && cl.room_count == 2 && strcmp(cl.rooms[1], "Nachtschicht") == 0, "Räume");
    clients(0);
    CHECK(ev.stations == 1 && cl.station_count == 3, "Stationsliste");
    const frn_station_t *s = &cl.stations[1];
    CHECK(strcmp(s->callsign, "DL2XYZ") == 0 && strcmp(s->name, "Anke") == 0, "Rufzeichen und Name getrennt");
    CHECK(s->muted && s->status == '2' && s->type == '1' && strcmp(s->ip, "ip2") == 0, "Status, stumm, Typ, IP");
    CHECK(strcmp(cl.stations[2].name, "J\xC3\xBCrgen") == 0 && strcmp(cl.stations[2].city, "L\xC3\xBC" "bbecke") == 0,
          "Umlaute (Latin-1 → UTF-8)");

    /* Empfang */
    voice(2);
    voice(2);
    CHECK(ev.rx_start == 1 && ev.rx_index == 2 && ev.rx_audio == 2, "Sprache: Beginn, Sprecher, zwei Pakete dekodiert");
    now += 1000;
    frn_tick(&cl, now);
    CHECK(ev.rx_end == 1, "Ende des Durchgangs nach Zeitüberschreitung");

    /* Text */
    const char *txt[] = {"c2", "Hallo <b>Runde</b> \xE4\xF6\xFC", "A"};
    list(4, txt, 3);
    CHECK(ev.texts == 1 && strcmp(ev.from, "c2") == 0 && strcmp(ev.text, "Hallo Runde \xC3\xA4\xC3\xB6\xC3\xBC") == 0,
          "Textnachricht ohne HTML, mit Umlauten");
    srv.ncmds = 0;
    frn_send_text(&cl, "Grüße <an> alle", "");
    srv_drain();
    CHECK(has_cmd("TM:<ID></ID><MS>Gr\xFC\xDF" "e  an  alle</MS>"), "Text senden (Latin-1, ohne < >)");

    /* Senden: TX0, Freigabe, TX1 + 325 Byte, RX0 */
    srv.ncmds = 0;
    srv.voice_packets = 0;
    frn_tx_begin(&cl);
    int16_t z[2500] = {0};
    frn_tx_audio(&cl, z, 800);   /* vor der Freigabe: wird vorgehalten */
    srv_drain();
    CHECK(has_cmd("TX0") && srv.voice_packets == 0, "TX0, noch keine Sprache vor der Freigabe");
    uint8_t grant[3] = {1, 0, 1};
    feed(grant, 3);
    CHECK(ev.tx_on == 1 && cl.tx == FRN_TX_ON, "Sendefreigabe");
    frn_tx_audio(&cl, z, 2500);
    frn_tx_end(&cl);
    srv_drain();
    CHECK(srv.voice_packets == 3, "800 + 2500 Samples = 2 volle Pakete + aufgefüllter Rest");
    CHECK(has_cmd("RX0") && cl.tx == FRN_TX_IDLE, "RX0 am Ende");

    /* Keine Freigabe */
    frn_tx_begin(&cl);
    now += 3500;
    frn_tick(&cl, now);
    CHECK(cl.tx == FRN_TX_IDLE, "ohne Freigabe nach 3 s abgebrochen");

    /* Unbekannter Pakettyp */
    uint8_t bad = 77;
    CHECK(feed(&bad, 1) == -1, "unbekannter Pakettyp → neu verbinden");
    frn_free(&cl);

    /* Falsches Passwort */
    setup("WRONG");
    CHECK(login_ok() == -1 && cl.state == FRN_ERROR && ev.fatal && ev.errors == 1, "falsches Passwort erkannt, kein Neuversuch");
    frn_free(&cl);
}
