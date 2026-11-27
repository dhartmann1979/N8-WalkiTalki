#include "demo.h"

#include <stdio.h>
#include <string.h>

#include "../ui/n8_ui.h"

static const n8_station_t stations[] = {
    {"DL2XYZ", "Anke", "Bielefeld - Mitte", "PC Only", 0, false, false, false},
    {"DG9ABC", "Jürgen", "Minden", "PC Only", 0, false, false, false},
    {"13DE123", "Mike", "Hannover", "Gateway", 1, false, false, true},
    {"DO1ADN", "Daniel", "Minden", "N8 WalkiTalki", 0, false, false, false},
    {"DB0NS", "Relais", "Porta Westfalica", "Crosslink", 2, false, false, false},
    {"DK7QRT", "Petra", "Herford", "PC Only", 0, false, true, false},
    {"DF3OPS", "Uwe", "Lübbecke", "Gateway", 1, false, false, false},
};
#define N_ST ((int)(sizeof stations / sizeof stations[0]))

static n8_station_t live[N_ST];
static int speaker = -1;
static uint32_t t_start, t_next, t_chat, rnd = 12345;
static bool tx;

static uint32_t rand32(void) {
    rnd = rnd * 1103515245u + 12345u;
    return rnd >> 8;
}

void demo_init(n8_model_t *m) {
    memset(m, 0, sizeof *m);
    m->net = N8_NET_ONLINE;
    strcpy(m->server, "frn.die-n8schicht.de");
    strcpy(m->room, "Nachtschicht");
    m->stations = N_ST;
    m->wifi = true;
    m->wifi_rssi_bars = 3;
    m->bt = true;
    m->battery = 82;
    strcpy(m->clock, "19:09");
    strcpy(m->own_call, "DO1ADN");
    strcpy(m->last, "Zuletzt: DG9ABC · 0:42 · vor 1 Min.");
    memcpy(live, stations, sizeof live);
    t_next = 1500;
}

const n8_station_t *demo_stations(int *count) {
    *count = N_ST;
    return live;
}

static void set_speaker(int i) {
    for (int k = 0; k < N_ST; k++) live[k].talking = k == i;
    speaker = i;
    n8_ui_set_stations(live, N_ST);
}

void demo_ptt(n8_model_t *m, bool pressed, uint32_t now) {
    if (pressed && m->mode == N8_MODE_QRV) {
        tx = true;
        m->rx = false;
        m->tx = true;
        strcpy(m->callsign, m->own_call);
        t_start = now;
        if (speaker >= 0) set_speaker(-1);
    } else if (!pressed && tx) {
        tx = false;
        m->tx = false;
        m->level = 0;
        snprintf(m->last, sizeof m->last, "Zuletzt: %s · %lu:%02lu · gerade eben", m->own_call,
                 (unsigned long)((now - t_start) / 60000), (unsigned long)((now - t_start) / 1000 % 60));
        t_next = now + 2000;
    }
}

void demo_tick(n8_model_t *m, uint32_t now) {
    static const char *msgs[][2] = {
        {"DG9ABC", "n'Abend in die Runde! Wer ist heute alles dabei?"},
        {"DL2XYZ", "Bin auch da – komme gleich über das Relais rein."},
        {"13DE123", "Bin kurz abwesend, bis gleich."},
        {"DG9ABC", "Das neue WalkiTalki läuft bei mir jetzt auf dem T-Deck."},
    };
    static int msg_i;

    if (tx) {
        m->talk_ms = now - t_start;
        m->level = (uint8_t)(55 + rand32() % 30);
    } else if (speaker >= 0) {
        m->talk_ms = now - t_start;
        m->level = (uint8_t)(35 + rand32() % 50);
        if (now >= t_next) {
            const n8_station_t *s = &stations[speaker];
            snprintf(m->last, sizeof m->last, "Zuletzt: %s · %lu:%02lu · gerade eben", s->callsign,
                     (unsigned long)(m->talk_ms / 60000), (unsigned long)(m->talk_ms / 1000 % 60));
            m->rx = false;
            m->level = 0;
            set_speaker(-1);
            t_next = now + 1500 + rand32() % 3000;
        }
    } else if (now >= t_next && m->mode != N8_MODE_QRT) {
        int i;
        do i = (int)(rand32() % N_ST); while (stations[i].muted || i == 3);
        const n8_station_t *s = &stations[i];
        m->rx = true;
        strncpy(m->callsign, s->callsign, sizeof m->callsign - 1);
        snprintf(m->info, sizeof m->info, "%s · %s", s->name, s->city);
        t_start = now;
        t_next = now + 4000 + rand32() % 9000;
        set_speaker(i);
    }

    if (now >= t_chat + 25000) {
        t_chat = now;
        n8_ui_chat_add(msgs[msg_i][0], m->clock, msgs[msg_i][1], false, false);
        if (n8_ui_page() != N8_PAGE_CHAT) m->unread++;
        msg_i = (msg_i + 1) % 4;
    }
}
