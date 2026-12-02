// PC-Simulator: baut die Oberfläche für verschiedene Geräte und Displaygrößen auf und speichert
// Bildschirmfotos. So lässt sich das Aussehen ohne Hardware prüfen (und die Doku aktuell halten).
//
//   n8sim <Ausgabeordner>

#include <math.h>
#include <png.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "lvgl.h"
#include "../src/app/demo.h"
#include "../src/ui/n8_ui.h"

static uint32_t now_ms;
static uint32_t tick_cb(void) { return now_ms; }

static uint16_t *fb;
static int fb_w, fb_h;

static void flush_cb(lv_display_t *d, const lv_area_t *a, uint8_t *px) {
    (void)a; (void)px;
    lv_display_flush_ready(d);
}

static int save_png(const char *path) {
    FILE *f = fopen(path, "wb");
    if (!f) return -1;
    png_structp p = png_create_write_struct(PNG_LIBPNG_VER_STRING, NULL, NULL, NULL);
    png_infop info = png_create_info_struct(p);
    png_init_io(p, f);
    png_set_IHDR(p, info, fb_w, fb_h, 8, PNG_COLOR_TYPE_RGB, PNG_INTERLACE_NONE, PNG_COMPRESSION_TYPE_DEFAULT,
                 PNG_FILTER_TYPE_DEFAULT);
    png_write_info(p, info);
    uint8_t *rowb = malloc(fb_w * 3);
    for (int y = 0; y < fb_h; y++) {
        for (int x = 0; x < fb_w; x++) {
            uint16_t c = fb[y * fb_w + x];
            uint8_t r = (c >> 11) & 0x1F, g = (c >> 5) & 0x3F, b = c & 0x1F;
            rowb[x * 3] = (r << 3) | (r >> 2);
            rowb[x * 3 + 1] = (g << 2) | (g >> 4);
            rowb[x * 3 + 2] = (b << 3) | (b >> 2);
        }
        png_write_row(p, rowb);
    }
    png_write_end(p, NULL);
    png_destroy_write_struct(&p, &info);
    free(rowb);
    fclose(f);
    return 0;
}

typedef enum { SC_IDLE, SC_RX, SC_TX } scene_state_t;

typedef enum { EX_NONE, EX_SCROLL_WLAN, EX_SCROLL_FRN, EX_ROOMS, EX_KEYBOARD, EX_SCROLL_TON, EX_ENC_KEYBOARD, EX_DTMF, EX_PTT_KEY, EX_PTT_SETTINGS, EX_CAT_SD, EX_CAT_NET, EX_CAT_AUDIO, EX_CAT_HW, EX_CAT_UPDATE, EX_CAT_LOOK, EX_CAT_ABOUT } extra_t;

typedef struct {
    const char *file, *device;
    int w, h;
    bool keyboard, ptt_key, battery, mono;
    int preset, skin;
    n8_page_t page;
    scene_state_t state;
    n8_mode_t mode;
    extra_t extra;
    int rot;  /* Einstellungen → Darstellung → Ausrichtung (w/h sind schon gedreht) */
} shot_t;

/* Regler „Mikrofon“ wie am T-Deck: halbe Prozent in dB, davon bis 30 dB in 3-dB-Stufen im ES7210 */
static void mic_text(uint8_t p, char *v, int vn, char *d, int dn) {
    int want = p / 2, a = want / 3 * 3;
    if (a > 30) a = 30;
    snprintf(v, vn, "+%d dB", want);
    snprintf(d, dn, "%d dB im Mikrofon-Chip + %d dB digital. Normale Sprache: um +12 dB; kratzt es, "
                    "zurücknehmen.", a, want - a);
}

#define HW_DEMO                                                                                        \
    "#Gerät\nModell\tLilyGO T-Deck Plus\nDisplay\t320×240, Touch\nTastatur\tja (I2C 0x55)\n"            \
    "PTT-Taste\tTrackball-Klick\n#Prozessor & Speicher\nChip\tESP32-S3 Rev. 0.2, 2 Kerne, 240 MHz\n"       \
    "Flash\t16 MB\nPSRAM\t8 MB, frei 7,6 MB\nArbeitsspeicher\tfrei 142 kB (kleinster 98 kB)\n"             \
    "Laufzeit\t2 h 14 min\n#Mikrofon\nWandler\tES7210 · 16 kHz → 8 kHz\nKanal\tlinks · Takt normal\n"     \
    "Verstärkung\t+30 dB (30 dB Chip + 0 dB digital)\nBit-Güte\t3,41 (sauber)\n#Akku & Netz\n"           \
    "Akku\t78 % · 3,98 V\nWLAN\tFunkbude · −58 dBm · Kanal 6\nIP-Adresse\t192.168.1.42\n"                \
    "MAC\t34:85:18:A1:B2:C3\nSD-Karte\tSDHC 14,8 GB"

/* sichtbares Label mit genau diesem Text suchen (z. B. die Überschrift „Impressum“) */
static lv_obj_t *find_text(lv_obj_t *o, const char *txt) {
    if (lv_obj_has_flag(o, LV_OBJ_FLAG_HIDDEN)) return NULL;
    if (lv_obj_check_type(o, &lv_label_class) && !strcmp(lv_label_get_text(o), txt)) return o;
    for (uint32_t i = 0; i < lv_obj_get_child_count(o); i++) {
        lv_obj_t *r = find_text(lv_obj_get_child(o, (int32_t)i), txt);
        if (r) return r;
    }
    return NULL;
}

/* Objekt o oben in seiner scrollbaren Seite zeigen (Abstand off) */
static void scroll_top(lv_obj_t *o, int off) {
    lv_obj_t *p = lv_obj_get_parent(o);
    while (p && !lv_obj_has_flag(p, LV_OBJ_FLAG_SCROLLABLE)) p = lv_obj_get_parent(p);
    if (!p) return;
    lv_area_t a, b;
    lv_obj_get_coords(o, &a);
    lv_obj_get_coords(p, &b);
    lv_obj_scroll_to_y(p, a.y1 - b.y1 + lv_obj_get_scroll_y(p) - off, LV_ANIM_OFF);
}

static int seen;
static lv_obj_t *find_type_r(lv_obj_t *o, const lv_obj_class_t *cls, int skip);
static lv_obj_t *find_type(lv_obj_t *o, const lv_obj_class_t *cls, int skip) {
    seen = 0;
    return find_type_r(o, cls, skip);
}
static lv_obj_t *find_type_r(lv_obj_t *o, const lv_obj_class_t *cls, int skip) {
    if (!o) return NULL;
    if (lv_obj_has_flag(o, LV_OBJ_FLAG_HIDDEN)) return NULL;
    if (lv_obj_check_type(o, cls)) {
        if (seen++ == skip) return o;
    }
    for (uint32_t i = 0; i < lv_obj_get_child_count(o); i++) {
        lv_obj_t *r = find_type_r(lv_obj_get_child(o, i), cls, skip);
        if (r) return r;
    }
    return NULL;
}

static void fill_chat(void) {
    n8_ui_chat_add("", "", "Willkommen auf der NachtSchicht – Runde jeden Abend ab 21 Uhr.", false, true);
    n8_ui_chat_add("DG9ABC · Jürgen", "18:56", "n'Abend in die Runde! Wer ist heute alles dabei?", false, false);
    n8_ui_chat_add("", "18:57", "Moin Jürgen, ich höre dich 5/9 hier in Minden.", true, false);
    n8_ui_chat_add("DL2XYZ · Anke", "18:59", "Bin auch da – komme gleich über das Relais rein.", false, false);
}

static lv_display_t *disp;

static void render(const shot_t *s, const char *dir) {
    if (disp) lv_display_delete(disp);
    fb_w = s->w;
    fb_h = s->h;
    free(fb);
    fb = calloc(fb_w * fb_h, 2);
    disp = lv_display_create(fb_w, fb_h);
    lv_display_set_color_format(disp, LV_COLOR_FORMAT_RGB565);
    lv_display_set_buffers(disp, fb, NULL, fb_w * fb_h * 2, LV_DISPLAY_RENDER_MODE_DIRECT);
    lv_display_set_flush_cb(disp, flush_cb);
    lv_display_set_default(disp);

    n8_ui_config_t cfg = {
        .width = s->w, .height = s->h, .has_touch = true, .has_keyboard = s->keyboard, .has_ptt_key = s->ptt_key,
        .has_battery = s->battery, .monochrome = s->mono, .chat_mode = N8_CHAT_AUTO, .preset = s->preset,
        .skin = s->skin, .brightness = 80, .volume = 80, .mic_gain = 60, .device_name = s->device,
        .version = "v0.4.13", .auto_update = true, .rotation = (uint8_t)s->rot,
    };
    n8_ui_callbacks_t cb = {.mic_gain_text = mic_text};
    n8_ui_init(&cfg, &cb);
    n8_account_t acc = {.wifi_ssid = "Funkbude", .wifi_pass = "geheim123", .server = "frn.die-n8schicht.de",
                        .port = 10024, .email = "do1adn@example.org", .password = "geheim",
                        .callsign = "DO1ADN", .name = "Daniel", .city = "Minden - JO42", .country = "Germany",
                        .band = "PC Only", .room = "Nachtschicht"};
    n8_ui_set_account(&acc);
    static const char rooms[][32] = {"Test", "Nachtschicht", "Ruhrgebiet", "Hamburg"};
    n8_ui_set_rooms(rooms, 4);
    n8_ui_set_net_info("WLAN Funkbude verbunden (192.168.1.42) · FRN online, Server 4.15.0 · Zugang OK");
    n8_ui_set_sd_info("SDHC-Karte · 14,8 GB, davon 0,3 GB belegt\nDatenbank: 214 Durchgänge (heute 12), 37 Stationen\nLetzte Sicherung: 28.11. 19:05");
    n8_ui_set_hw_info(HW_DEMO);
    /* Einstellungen: der Wisch-Test nimmt alle Seiten untereinander, die Bilder die passende Seite */
    int cat = N8_SET_HOME;
    switch (s->extra) {
        case EX_SCROLL_WLAN: case EX_ENC_KEYBOARD: case EX_CAT_NET: cat = N8_SET_NET; break;
        case EX_SCROLL_FRN: case EX_KEYBOARD: cat = N8_SET_ACCOUNT; break;
        case EX_SCROLL_TON: case EX_CAT_AUDIO: cat = N8_SET_AUDIO; break;
        case EX_PTT_SETTINGS: cat = N8_SET_PTT; break;
        case EX_CAT_SD: cat = N8_SET_DATA; break;
        case EX_CAT_HW: cat = N8_SET_HARDWARE; break;
        case EX_CAT_UPDATE: cat = N8_SET_UPDATE; break;
        case EX_CAT_ABOUT: cat = N8_SET_ABOUT; break;
        case EX_CAT_LOOK: cat = N8_SET_LOOK; break;
        default: break;
    }
    if (!strcmp(s->file, "wischtest")) cat = N8_SET_ALL;
    n8_ui_settings_category(cat);

    n8_model_t m;
    demo_init(&m);
    m.mode = s->mode;
    if (!s->battery) m.battery = -1;
    int n;
    const n8_station_t *st = demo_stations(&n);
    n8_station_t list[16];
    memcpy(list, st, sizeof(n8_station_t) * n);
    if (s->state == SC_RX) {
        m.rx = true;
        strcpy(m.callsign, "DL2XYZ");
        strcpy(m.info, "Anke · Bielefeld - Mitte");
        m.talk_ms = 21000;
        m.level = 80;
        list[0].talking = true;
    } else if (s->state == SC_TX) {
        m.tx = true;
        strcpy(m.callsign, "DO1ADN");
        m.talk_ms = 14000;
        m.level = 86;
    }
    if (strstr(s->file, "offline")) {  /* ohne WLAN: graue Balken mit rotem Strich */
        m.wifi = false;
        m.wifi_rssi_bars = 0;
        m.net = N8_NET_OFFLINE;
        m.rx = false;
    }
    n8_ui_set_stations(list, n);
    if (s->keyboard) {
        fill_chat();
        m.unread = s->page == N8_PAGE_CHAT ? 0 : 1;
    }
    n8_ui_update(&m);
    n8_ui_show_page(s->page);
    lv_obj_t *scr = lv_screen_active();
    lv_obj_t *settings = scr;  /* die anderen Seiten sind versteckt und werden übersprungen */
    if (s->extra == EX_SCROLL_WLAN) {
        lv_obj_update_layout(scr);
        /* zum Abschnitt WLAN blättern */
        lv_obj_t *ta = find_type(settings, &lv_textarea_class, 0);
        if (ta) scroll_top(ta, 70);
    } else if (s->extra == EX_SCROLL_TON) {
        lv_obj_update_layout(scr);
        lv_obj_t *sl = find_type(settings, &lv_slider_class, 0);  /* Lautstärke, danach Mikrofon */
        if (sl) scroll_top(sl, 70);
    } else if (s->extra == EX_CAT_LOOK) {
        lv_obj_update_layout(scr);
        lv_obj_t *sl = find_type(settings, &lv_slider_class, 0);  /* Helligkeit, darunter Ausrichtung */
        if (sl) scroll_top(sl, 80);
    } else if (s->extra == EX_CAT_ABOUT) {
        lv_obj_update_layout(scr);
        lv_obj_t *t = find_text(settings, "Impressum");     /* ⚖️ Impressum & Datenschutz */
        if (t) scroll_top(t, 30);
    } else if (s->extra == EX_ROOMS) {
        n8_ui_open_rooms();
    } else if (s->extra == EX_DTMF) {
        n8_ui_set_dtmf(true);
    } else if (s->extra == EX_PTT_KEY) {
        n8_ui_set_ptt_key("Leertaste", true);
    } else if (s->extra == EX_PTT_SETTINGS) {
        n8_ui_set_ptt_key("GPIO 0", false);
    } else if (s->extra == EX_KEYBOARD) {
        lv_obj_update_layout(scr);
        lv_obj_t *ta = find_type(settings, &lv_textarea_class, 4);
        if (ta) {
            lv_group_focus_obj(ta);
            lv_obj_send_event(ta, LV_EVENT_CLICKED, NULL);
        }
    } else if (s->extra == EX_ENC_KEYBOARD) {
        /* Drehknopf: Feld auswählen und drücken (Bearbeiten-Modus) */
        lv_obj_update_layout(scr);
        lv_obj_t *ta = find_type(settings, &lv_textarea_class, 0);
        if (ta) {
            lv_textarea_set_text(ta, "Funkbu");
            lv_group_t *g = lv_obj_get_group(ta);
            lv_group_focus_obj(ta);
            lv_group_set_editing(g, true);
        }
    }
    now_ms += 100;
    lv_refr_now(disp);

    char path[512];
    snprintf(path, sizeof path, "%s/%s.png", dir, s->file);
    if (save_png(path) == 0) printf("  %-28s %dx%d\n", s->file, s->w, s->h);

}

/* ---- Wisch-Test: ein virtueller Finger zieht über die Seite, danach muss sie gescrollt sein ---- */

static lv_point_t finger;
static bool finger_down;

static void finger_read(lv_indev_t *in, lv_indev_data_t *d) {
    (void)in;
    d->point = finger;
    d->state = finger_down ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
}

static int enc_steps;

static void enc_read(lv_indev_t *in, lv_indev_data_t *d) {
    (void)in;
    d->enc_diff = (int16_t)enc_steps;
    enc_steps = 0;
    d->state = LV_INDEV_STATE_RELEASED;
}

static int32_t max_scroll(lv_obj_t *o) {
    if (lv_obj_has_flag(o, LV_OBJ_FLAG_HIDDEN)) return 0;
    int32_t m = lv_obj_get_scroll_y(o);
    for (uint32_t i = 0; i < lv_obj_get_child_count(o); i++) {
        int32_t c = max_scroll(lv_obj_get_child(o, (int32_t)i));
        if (c > m) m = c;
    }
    return m;
}

static int swipe_test(const char *dir) {
    static const struct { const char *name; n8_page_t page; int x; } t[] = {
        {"Stationen", N8_PAGE_STATIONS, 160},
        {"Einstellungen", N8_PAGE_SETTINGS, 40},
        {"Einstellungen (auf Schieberegler)", N8_PAGE_SETTINGS, 250},
    };
    int fails = 0;
    for (size_t i = 0; i < sizeof t / sizeof t[0]; i++) {
        shot_t s = {"wischtest", "T-Deck", 320, 240, true, true, true, false, 0, 0, t[i].page, SC_IDLE, N8_MODE_QRV};
        render(&s, dir);
        lv_indev_t *in = lv_indev_create();
        lv_indev_set_type(in, LV_INDEV_TYPE_POINTER);
        lv_indev_set_read_cb(in, finger_read);
        finger.x = t[i].x;
        finger.y = 200;
        finger_down = true;
        for (int k = 0; k < 60; k++) {
            if (k > 2 && finger.y > 70) finger.y -= 12;
            if (k == 16) finger_down = false;
            now_ms += 30;
            lv_timer_handler();
        }
        int32_t y = max_scroll(lv_screen_active());
        printf("  Wischen %-36s scroll_y=%d %s\n", t[i].name, (int)y, y > 20 ? "ok" : "FEHLER");
        if (y <= 20) fails++;
        lv_indev_delete(in);
    }
    /* Trackball/Drehknopf: Schritte nach unten müssen die Liste bzw. Seite mitnehmen */
    static const struct { const char *name; n8_page_t page; } e[] = {
        {"Stationen", N8_PAGE_STATIONS}, {"Einstellungen", N8_PAGE_SETTINGS}};
    for (size_t i = 0; i < sizeof e / sizeof e[0]; i++) {
        shot_t s = {"wischtest", "T-Deck", 320, 240, true, true, true, false, 0, 0, e[i].page, SC_IDLE, N8_MODE_QRV};
        render(&s, dir);
        lv_indev_t *enc = lv_indev_create();
        lv_indev_set_type(enc, LV_INDEV_TYPE_ENCODER);
        lv_indev_set_read_cb(enc, enc_read);
        lv_indev_set_group(enc, n8_ui_group());
        int32_t y = 0;
        for (int k = 0; k < 40; k++) {
            enc_steps = 1;
            now_ms += 40;
            lv_timer_handler();
            for (int j = 0; j < 10; j++) { now_ms += 30; lv_timer_handler(); }  /* Scroll-Animation */
            int32_t v = max_scroll(lv_screen_active());
            if (v > y) y = v;
        }
        printf("  Trackball %-34s scroll_y=%d %s\n", e[i].name, (int)y, y > 20 ? "ok" : "FEHLER");
        if (y <= 20) fails++;
        lv_indev_delete(enc);
    }
    return fails;
}

/* ---- Animation für die Produktbilder: Empfang, Pause, Senden – 10 Bilder pro Sekunde ----
 *   n8sim --anim <Ordner> <Name> <Breite> <Höhe> <Tastatur 0/1> <PTT-Taste 0/1>
 * schreibt <Ordner>/<Name>-000.png … */
static int anim(int argc, char **argv) {
    if (argc < 8) return 2;
    const char *dir = argv[2], *name = argv[3];
    int w = atoi(argv[4]), h = atoi(argv[5]);
    bool kb = atoi(argv[6]), pk = atoi(argv[7]);
    shot_t s = {"anim-start", name, w, h, kb, pk, true, false, 0, 0, N8_PAGE_RADIO, SC_IDLE, N8_MODE_QRV};
    render(&s, dir);
    n8_model_t m;
    demo_init(&m);
    int n;
    n8_station_t list[16];
    memcpy(list, demo_stations(&n), sizeof(n8_station_t) * n);
    if (kb) m.unread = 1;
    const int FRAMES = 96;
    uint32_t seed = 12345;
    int16_t pcm[800];
    for (int f = 0; f < FRAMES; f++) {
        double t = f / 10.0;
        bool rx = t >= 0.8 && t < 4.6, tx = t >= 5.4 && t < 8.8;
        m.rx = rx;
        m.tx = tx;
        list[0].talking = rx;
        n8_ui_set_stations(list, n);
        /* Sprachähnliche Hüllkurve: Silben mit 3–5 Hz, dazu etwas Zufall */
        seed = seed * 1103515245u + 12345u;
        double env = 0.55 + 0.45 * sin(t * 2 * 3.14159 * (rx ? 3.3 : 4.1)) * sin(t * 2 * 3.14159 * 0.9 + 1.0);
        env = env < 0.1 ? 0.1 : env;
        env *= 0.8 + 0.2 * ((seed >> 16) % 100) / 100.0;
        if (rx) {
            strcpy(m.callsign, "DL2XYZ");
            strcpy(m.info, "Anke · Bielefeld - Mitte");
            m.talk_ms = 18000 + (uint32_t)((t - 0.8) * 1000);
        } else if (tx) {
            strcpy(m.callsign, "DO1ADN");
            strcpy(m.info, "Du sendest");
            m.talk_ms = (uint32_t)((t - 5.4) * 1000);
        }
        m.level = (rx || tx) ? (uint8_t)(35 + 60 * env) : 0;
        n8_ui_update(&m);
        if (rx || tx) {
            double f0 = rx ? 180 : 130;
            for (int i = 0; i < 800; i++) {
                double x = (f * 800 + i) / 8000.0;
                double v = sin(2 * 3.14159 * f0 * x) + 0.6 * sin(2 * 3.14159 * f0 * 2.02 * x + 0.5) +
                           0.35 * sin(2 * 3.14159 * f0 * 3.1 * x + 1.3);
                pcm[i] = (int16_t)(v * 9000 * env * (0.7 + 0.3 * sin(2 * 3.14159 * 7 * x)));
            }
            n8_ui_scope_push(pcm, 800);
        }
        now_ms += 100;
        lv_timer_handler();
        lv_refr_now(disp);
        char path[512];
        snprintf(path, sizeof path, "%s/%s-%03d.png", dir, name, f);
        save_png(path);
    }
    printf("  %s: %d Bilder %dx%d\n", name, FRAMES, w, h);
    return 0;
}

int main(int argc, char **argv) {
    lv_init();
    lv_tick_set_cb(tick_cb);
    if (argc > 2 && !strcmp(argv[1], "--wischtest")) return swipe_test(argv[2]) ? 1 : 0;
    if (argc > 1 && !strcmp(argv[1], "--anim")) return anim(argc, argv);
    const char *dir = argc > 1 ? argv[1] : ".";

    const shot_t shots[] = {
        /* T-Deck / T-Deck Plus: 320×240 quer, Tastatur → Chat sichtbar */
        {"tdeck-funk", "T-Deck Plus", 320, 240, true, true, true, false, 0, 0, N8_PAGE_RADIO, SC_RX, N8_MODE_QRV},
        {"tdeck-senden", "T-Deck Plus", 320, 240, true, true, true, false, 0, 0, N8_PAGE_RADIO, SC_TX, N8_MODE_QRV},
        {"tdeck-chat", "T-Deck Plus", 320, 240, true, true, true, false, 0, 0, N8_PAGE_CHAT, SC_IDLE, N8_MODE_QRV},
        {"tdeck-stationen", "T-Deck Plus", 320, 240, true, true, true, false, 0, 0, N8_PAGE_STATIONS, SC_RX, N8_MODE_QRV},
        {"tdeck-einstellungen", "T-Deck Plus", 320, 240, true, true, true, false, 0, 0, N8_PAGE_SETTINGS, SC_IDLE, N8_MODE_QRV},
        {"tdeck-bereit", "T-Deck Plus", 320, 240, true, true, true, false, 0, 0, N8_PAGE_RADIO, SC_IDLE, N8_MODE_QRV},
        {"tdeck-qrl", "T-Deck Plus", 320, 240, true, true, true, false, 0, 0, N8_PAGE_RADIO, SC_RX, N8_MODE_QRL},
        {"tdeck-offline", "T-Deck Plus", 320, 240, true, true, true, false, 0, 0, N8_PAGE_RADIO, SC_IDLE, N8_MODE_QRV},
        {"tdeck-qrt", "T-Deck Plus", 320, 240, true, true, true, false, 0, 0, N8_PAGE_RADIO, SC_IDLE, N8_MODE_QRT},
        {"tdeck-daylight", "T-Deck Plus", 320, 240, true, true, true, false, 6, 0, N8_PAGE_RADIO, SC_RX, N8_MODE_QRV},
        /* Funkgerät-Designs am T-Deck */
        {"design-bernstein", "T-Deck Plus", 320, 240, true, true, true, false, 0, 1, N8_PAGE_RADIO, SC_RX, N8_MODE_QRV},
        {"design-gruen", "T-Deck Plus", 320, 240, true, true, true, false, 0, 2, N8_PAGE_RADIO, SC_RX, N8_MODE_QRV},
        {"design-oled", "T-Deck Plus", 320, 240, true, true, true, false, 0, 3, N8_PAGE_RADIO, SC_RX, N8_MODE_QRV},
        {"design-feldfunk", "T-Deck Plus", 320, 240, true, true, true, false, 0, 4, N8_PAGE_RADIO, SC_RX, N8_MODE_QRV},
        {"design-arktis", "T-Deck Plus", 320, 240, true, true, true, false, 6, 5, N8_PAGE_RADIO, SC_RX, N8_MODE_QRV},
        {"design-roehre", "T-Deck Plus", 320, 240, true, true, true, false, 3, 6, N8_PAGE_RADIO, SC_TX, N8_MODE_QRV},
        /* CYD: 2,8" 240×320 hochkant (ohne Tastatur → kein Chat) und 3,5" 320×480 / 480×320 */
        {"cyd-240x320", "CYD 2,8\"", 240, 320, false, false, false, false, 0, 0, N8_PAGE_RADIO, SC_RX, N8_MODE_QRV},
        {"cyd-240x320-senden", "CYD 2,8\"", 240, 320, false, false, false, false, 0, 0, N8_PAGE_RADIO, SC_TX, N8_MODE_QRV},
        {"cyd-320x480", "CYD 3,5\"", 320, 480, false, false, false, false, 1, 0, N8_PAGE_RADIO, SC_RX, N8_MODE_QRV},
        {"cyd-480x320", "CYD 3,5\"", 480, 320, false, false, false, false, 0, 0, N8_PAGE_RADIO, SC_RX, N8_MODE_QRV},
        /* T-Embed: 320×170, sehr flach, PTT über den Drehknopf */
        {"tembed-320x170", "T-Embed", 320, 170, false, true, true, false, 0, 0, N8_PAGE_RADIO, SC_RX, N8_MODE_QRV},
        /* T-Embed CC1101: hochkant 170×320 */
        {"tembed-cc1101", "T-Embed CC1101", 170, 320, false, true, true, false, 0, 0, N8_PAGE_RADIO, SC_RX, N8_MODE_QRV},
        /* Gedreht (Einstellungen → Darstellung → Ausrichtung) */
        {"tdeck-hochkant", "T-Deck Plus", 240, 320, true, true, true, false, 0, 0, N8_PAGE_RADIO, SC_RX, N8_MODE_QRV, EX_NONE, 1},
        {"tdeck-hochkant-chat", "T-Deck Plus", 240, 320, true, true, true, false, 0, 0, N8_PAGE_CHAT, SC_IDLE, N8_MODE_QRV, EX_NONE, 1},
        {"tdeck-darstellung", "T-Deck Plus", 320, 240, true, true, true, false, 0, 0, N8_PAGE_SETTINGS, SC_IDLE, N8_MODE_QRV, EX_CAT_LOOK, 0},
        {"tembed-cc1101-quer", "T-Embed CC1101", 320, 170, false, true, true, false, 0, 0, N8_PAGE_RADIO, SC_RX, N8_MODE_QRV, EX_NONE, 1},
        {"cyd-quer", "CYD 2,8\"", 320, 240, false, false, false, false, 0, 0, N8_PAGE_RADIO, SC_RX, N8_MODE_QRV, EX_NONE, 1},
        {"tembed-cc1101-einstellungen", "T-Embed CC1101", 170, 320, false, true, true, false, 0, 0, N8_PAGE_SETTINGS, SC_IDLE, N8_MODE_QRV},
        /* Einstellungen: WLAN und FRN-Konto, Raumwahl, Bildschirmtastatur */
        {"tdeck-wlan", "T-Deck Plus", 320, 240, true, true, true, false, 0, 0, N8_PAGE_SETTINGS, SC_IDLE, N8_MODE_QRV, EX_SCROLL_WLAN},
        {"tdeck-konto", "T-Deck Plus", 320, 240, true, true, true, false, 0, 0, N8_PAGE_SETTINGS, SC_IDLE, N8_MODE_QRV, EX_SCROLL_FRN},
        {"tdeck-ton", "T-Deck Plus", 320, 240, true, true, true, false, 0, 0, N8_PAGE_SETTINGS, SC_IDLE, N8_MODE_QRV, EX_SCROLL_TON},
        {"tdeck-raum", "T-Deck Plus", 320, 240, true, true, true, false, 0, 0, N8_PAGE_RADIO, SC_IDLE, N8_MODE_QRV, EX_ROOMS},
        {"tdeck-dtmf", "T-Deck Plus", 320, 240, true, true, true, false, 0, 0, N8_PAGE_RADIO, SC_TX, N8_MODE_QRV, EX_DTMF},
        {"tdeck-sd", "T-Deck Plus", 320, 240, true, true, true, false, 0, 0, N8_PAGE_SETTINGS, SC_IDLE, N8_MODE_QRV, EX_CAT_SD},
        {"tdeck-netz", "T-Deck Plus", 320, 240, true, true, true, false, 0, 0, N8_PAGE_SETTINGS, SC_IDLE, N8_MODE_QRV, EX_CAT_NET},
        {"cyd-sd", "CYD 2,8\"", 240, 320, false, false, false, false, 0, 0, N8_PAGE_SETTINGS, SC_IDLE, N8_MODE_QRV, EX_CAT_SD},
        {"tdeck-audio", "T-Deck Plus", 320, 240, true, true, true, false, 0, 0, N8_PAGE_SETTINGS, SC_IDLE, N8_MODE_QRV, EX_CAT_AUDIO},
        {"tdeck-hardware", "T-Deck Plus", 320, 240, true, true, true, false, 0, 0, N8_PAGE_SETTINGS, SC_IDLE, N8_MODE_QRV, EX_CAT_HW},
        {"tdeck-update", "T-Deck Plus", 320, 240, true, true, true, false, 0, 0, N8_PAGE_SETTINGS, SC_IDLE, N8_MODE_QRV, EX_CAT_UPDATE},
        {"cyd-ueber", "CYD 3,5\"", 320, 480, false, false, false, false, 0, 0, N8_PAGE_SETTINGS, SC_IDLE, N8_MODE_QRV, EX_CAT_ABOUT},
        {"cyd-einstellungen", "CYD 2,8\"", 240, 320, false, false, false, false, 0, 0, N8_PAGE_SETTINGS, SC_IDLE, N8_MODE_QRV},
        {"cyd-hardware", "CYD 3,5\"", 320, 480, false, false, false, false, 0, 0, N8_PAGE_SETTINGS, SC_IDLE, N8_MODE_QRV, EX_CAT_HW},
        {"tdeck-ptt-taste", "T-Deck Plus", 320, 240, true, true, true, false, 0, 0, N8_PAGE_RADIO, SC_RX, N8_MODE_QRV, EX_PTT_KEY},
        {"tdeck-ptt-einstellung", "T-Deck Plus", 320, 240, true, true, true, false, 0, 0, N8_PAGE_SETTINGS, SC_IDLE, N8_MODE_QRV, EX_PTT_SETTINGS},
        {"cyd-ptt-taste", "CYD 2,8\"", 240, 320, false, false, false, false, 0, 0, N8_PAGE_RADIO, SC_TX, N8_MODE_QRV, EX_PTT_KEY},
        {"cyd-dtmf", "CYD 2,8\"", 240, 320, false, false, false, false, 0, 0, N8_PAGE_RADIO, SC_IDLE, N8_MODE_QRV, EX_DTMF},
        {"cyd-tastatur", "CYD 2,8\"", 240, 320, false, false, false, false, 0, 0, N8_PAGE_SETTINGS, SC_IDLE, N8_MODE_QRV, EX_KEYBOARD},
        {"cyd-480x320-konto", "CYD 3,5\"", 480, 320, false, false, false, false, 0, 0, N8_PAGE_SETTINGS, SC_IDLE, N8_MODE_QRV, EX_SCROLL_FRN},
        /* T-Deck Pro: E-Paper 240×320, schwarz-weiß */
        {"tembed-tastatur", "T-Embed", 320, 170, false, false, true, false, 0, 0, N8_PAGE_SETTINGS, SC_IDLE, N8_MODE_QRV, EX_ENC_KEYBOARD},
        {"tdeckpro-epaper", "T-Deck Pro", 240, 320, true, true, true, true, 0, 0, N8_PAGE_RADIO, SC_RX, N8_MODE_QRV},
    };
    printf("Bildschirmfotos nach %s:\n", dir);
    for (size_t i = 0; i < sizeof shots / sizeof shots[0]; i++) render(&shots[i], dir);
    return 0;
}
