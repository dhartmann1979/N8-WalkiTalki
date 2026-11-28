// N8-WalkiTalki – FRN-Funkgerät für ESP32-Geräte (T-Deck, CYD, T-Embed, …)
//
// Ablauf: Die Oberfläche (LVGL) läuft in loop() auf Kern 1. WLAN, FRN-Verbindung und Ton laufen in
// eigenen Tasks auf Kern 0 (net_esp32.cpp, board/*_audio.cpp). app/app.c verbindet beide Seiten.
// Ist noch kein FRN-Konto eingetragen, zeigt das Gerät Demo-Daten.

#include <Arduino.h>
#include <Preferences.h>
#include <esp_system.h>

#include "app/app.h"
#include "app/demo.h"
#include "board/board.h"
#include "lvgl.h"
#include "net_esp32.h"
#include "ui/n8_ui.h"

static board_info_t board;
static n8_model_t model;
static Preferences prefs;
static bool demo;

static uint32_t tick_cb(void) { return millis(); }

/* ---------------------------------------------------------------- Einstellungen */

static void load_account(n8_account_t *a) {
    memset(a, 0, sizeof *a);
    prefs.getString("ssid", a->wifi_ssid, sizeof a->wifi_ssid);
    prefs.getString("wpass", a->wifi_pass, sizeof a->wifi_pass);
    prefs.getString("server", a->server, sizeof a->server);
    a->port = prefs.getUShort("port", 10024);
    prefs.getString("email", a->email, sizeof a->email);
    prefs.getString("pass", a->password, sizeof a->password);
    prefs.getString("call", a->callsign, sizeof a->callsign);
    prefs.getString("name", a->name, sizeof a->name);
    prefs.getString("city", a->city, sizeof a->city);
    prefs.getString("country", a->country, sizeof a->country);
    prefs.getString("band", a->band, sizeof a->band);
    prefs.getString("room", a->room, sizeof a->room);
    if (!a->country[0]) strcpy(a->country, "Germany");
    if (!a->band[0]) strcpy(a->band, "PC Only");
}

static void save_account(const n8_account_t *a) {
    prefs.putString("ssid", a->wifi_ssid);
    prefs.putString("wpass", a->wifi_pass);
    prefs.putString("server", a->server);
    prefs.putUShort("port", a->port);
    prefs.putString("email", a->email);
    prefs.putString("pass", a->password);
    prefs.putString("call", a->callsign);
    prefs.putString("name", a->name);
    prefs.putString("city", a->city);
    prefs.putString("country", a->country);
    prefs.putString("band", a->band);
    prefs.putString("room", a->room);
}

/* ---------------------------------------------------------------- Rückmeldungen der Oberfläche */

static void on_ptt(bool pressed) {
    if (pressed && !board_audio_has_mic() && !demo) {
        n8_ui_toast("Kein Mikrofon – siehe Anleitung", true);
        return;
    }
    if (demo) {
        demo_ptt(&model, pressed, millis());
        n8_ui_update(&model);
    } else {
        app_ui_ptt(pressed);
    }
}

static void on_mode(n8_mode_t mode) {
    model.mode = mode;
    prefs.putUChar("mode", (uint8_t)mode);
    app_ui_mode(mode);
}

static void on_send(const char *text) {
    n8_ui_chat_add(model.own_call, model.clock, text, true, false);
    if (!demo) app_ui_send_text(text);
}

static void on_settings(const n8_ui_config_t *cfg) {
    prefs.putUChar("preset", (uint8_t)cfg->preset);
    prefs.putUChar("skin", (uint8_t)cfg->skin);
    prefs.putUChar("chat", (uint8_t)cfg->chat_mode);
    prefs.putUChar("bright", cfg->brightness);
    prefs.putUChar("vol", cfg->volume);
    prefs.putUChar("micgain", cfg->mic_gain);
    board_set_brightness(cfg->brightness);
    board_audio_volume(cfg->volume);
    board_audio_mic_gain(cfg->mic_gain);
}

static void on_account(const n8_account_t *a) {
    const n8_account_t *old = app_account();
    bool wifi_changed = strcmp(old->wifi_ssid, a->wifi_ssid) || strcmp(old->wifi_pass, a->wifi_pass);
    save_account(a);
    app_set_account(a);
    if (wifi_changed) net_set_wifi(a->wifi_ssid, a->wifi_pass);
    if (app_configured() && demo) {
        demo = false;  /* ab jetzt echte Daten */
        n8_ui_set_stations(NULL, 0);
        model.rx = model.tx = false;
        model.last[0] = 0;
    }
}

static void on_room(const char *room) {
    app_set_room(room);
    prefs.putString("room", room);
    char t[64];
    snprintf(t, sizeof t, "Wechsle in den Raum %s …", room);
    n8_ui_toast(t, false);
}

static void on_scan(void) { net_scan(); }

static void on_power(void) {
    static bool off;
    off = !off;
    board_set_brightness(off ? 0 : n8_ui_config()->brightness);
}

/* ---------------------------------------------------------------- Start */

void setup() {
    Serial.begin(115200);
    delay(1500);  /* USB-Anschluss Zeit geben, damit die ersten Meldungen ankommen */
    BOOT_LOG("N8-WalkiTalki startet, Grund des letzten Neustarts: %d, PSRAM: %u KB, freier RAM: %u KB",
             (int)esp_reset_reason(), (unsigned)(ESP.getPsramSize() / 1024), (unsigned)(ESP.getFreeHeap() / 1024));
    lv_init();
    lv_tick_set_cb(tick_cb);
    BOOT_LOG("LVGL bereit, Geräte-Schicht …");
    board_init(&board);
    BOOT_LOG("Geräte-Schicht fertig: %s %ux%u, Touch %d, Tastatur %d", board.name, board.width, board.height,
             board.has_touch, board.has_keyboard);
    board_audio_init();
    BOOT_LOG("Ton fertig");

    prefs.begin("n8", false);
    n8_ui_config_t cfg = {};
    cfg.width = board.width;
    cfg.height = board.height;
    cfg.has_touch = board.has_touch;
    cfg.has_keyboard = board.has_keyboard;
    cfg.has_ptt_key = board.has_ptt_key;
    cfg.has_battery = board.has_battery;
    cfg.monochrome = board.monochrome;
    cfg.chat_mode = (n8_chat_mode_t)prefs.getUChar("chat", N8_CHAT_AUTO);
    cfg.preset = prefs.getUChar("preset", 0);
    cfg.skin = prefs.getUChar("skin", 0);
    cfg.brightness = prefs.getUChar("bright", 80);
    cfg.volume = prefs.getUChar("vol", 80);
    cfg.mic_gain = prefs.getUChar("micgain", 60);
    cfg.device_name = board.name;
    board_set_brightness(cfg.brightness);
    board_audio_volume(cfg.volume);
    board_audio_mic_gain(cfg.mic_gain);

    n8_ui_callbacks_t cb = {};
    cb.ptt = on_ptt;
    cb.mode = on_mode;
    cb.send_text = on_send;
    cb.settings_changed = on_settings;
    cb.power = on_power;
    cb.account_changed = on_account;
    cb.room_selected = on_room;
    cb.wifi_scan = on_scan;
    BOOT_LOG("Oberfläche …");
    n8_ui_init(&cfg, &cb);
    BOOT_LOG("Oberfläche fertig");

    n8_account_t acc;
    load_account(&acc);
    n8_mode_t mode = (n8_mode_t)prefs.getUChar("mode", N8_MODE_QRV);
    app_init(&acc, mode);
    n8_ui_set_account(&acc);
    BOOT_LOG("Netzwerk …");
    net_start();
    net_set_wifi(acc.wifi_ssid, acc.wifi_pass);
    BOOT_LOG("Netzwerk gestartet");

    demo = !app_configured();
    if (demo) {
        demo_init(&model);
        int n;
        n8_ui_set_stations(demo_stations(&n), n);
        n8_ui_toast("Demo – bitte WLAN und FRN-Konto in den Einstellungen eintragen", false);
    } else {
        memset(&model, 0, sizeof model);
    }
    model.mode = mode;
    if (!board.has_battery) model.battery = -1;
    n8_ui_update(&model);
    Serial.printf("N8-WalkiTalki auf %s (%ux%u), Tastatur: %s, %s\n", board.name, board.width, board.height,
                  board.has_keyboard ? "ja" : "nein", demo ? "Demo" : "FRN");
}

void loop() {
    static uint32_t t_model, t_slow;
    uint32_t now = millis();

    /* Zustand alle 20 ms – gezeichnet wird nur, was sich geändert hat */
    if (now - t_model >= 20) {
        t_model = now;
        if (demo) {
            demo_tick(&model, now);
            app_ui_sync(&model, now);  /* WLAN-Status und Meldungen auch im Demo-Betrieb */
            if (demo) {                /* Demo-Daten nicht überschreiben */
                model.net = N8_NET_ONLINE;
                strcpy(model.room, "Nachtschicht");
                model.stations = 7;
            }
        } else {
            app_ui_sync(&model, now);
        }
        if (n8_ui_page() == N8_PAGE_CHAT) model.unread = 0;
        n8_ui_update(&model);
    }

    /* Alle 500 ms: Akku, Tastatur, WLAN-Suche */
    if (now - t_slow >= 500) {
        t_slow = now;
        static uint8_t k;
        if (++k % 4 == 0) {
            if (board.has_battery) model.battery = (int8_t)board_battery_percent();
            bool kb = board_keyboard_present();
            if (kb != board.has_keyboard) {
                board.has_keyboard = kb;
                n8_ui_set_keyboard(kb);
            }
        }
        char list[12][33];
        int n = net_scan_result(list, 12);
        if (n >= 0) {
            const char *p[12];
            for (int i = 0; i < n; i++) p[i] = list[i];
            n8_ui_set_wifi_list(p, n);
            if (!n) n8_ui_toast("Kein WLAN gefunden", true);
        }
    }

    /* PTT-Taste am Gerät (Drehknopf, BOOT- oder Seitentaste) */
    static bool hw_ptt;
    bool p = board_ptt_pressed();
    if (p != hw_ptt) {
        hw_ptt = p;
        on_ptt(p);
    }
    board_status_led(model.tx ? 2 : (model.rx ? 1 : 0));

    board_loop();
    uint32_t wait = lv_timer_handler();
    if (wait > 5) wait = 5;
    delay(wait);
}
