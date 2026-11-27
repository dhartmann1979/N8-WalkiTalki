// N8-WalkiTalki – FRN-Funkgerät für ESP32-Geräte (T-Deck, CYD, T-Embed, …)
//
// Schritt 1: Oberfläche wie der N8-Client mit Demo-Daten. Die FRN-Verbindung und der Ton
// kommen in Schritt 2 dazu (siehe docs/plan.md).

#include <Arduino.h>
#include <Preferences.h>

#include "app/demo.h"
#include "board/board.h"
#include "lvgl.h"
#include "ui/n8_ui.h"

static board_info_t board;
static n8_model_t model;
static Preferences prefs;

static uint32_t tick_cb(void) { return millis(); }

static void on_ptt(bool pressed) {
    demo_ptt(&model, pressed, millis());
    n8_ui_update(&model);
}

static void on_mode(n8_mode_t mode) {
    model.mode = mode;
    prefs.putUChar("mode", (uint8_t)mode);
}

static void on_send(const char *text) {
    char t[6];
    snprintf(t, sizeof t, "%s", model.clock);
    n8_ui_chat_add(model.own_call, t, text, true, false);
}

static void on_settings(const n8_ui_config_t *cfg) {
    prefs.putUChar("preset", (uint8_t)cfg->preset);
    prefs.putUChar("skin", (uint8_t)cfg->skin);
    prefs.putUChar("chat", (uint8_t)cfg->chat_mode);
    prefs.putUChar("bright", cfg->brightness);
    board_set_brightness(cfg->brightness);
}

static void on_power(void) {
    /* Schritt 1: Display aus/an. Später: Verbindung trennen bzw. Tiefschlaf. */
    static bool off;
    off = !off;
    board_set_brightness(off ? 0 : n8_ui_config()->brightness);
}

void setup() {
    Serial.begin(115200);
    lv_init();
    lv_tick_set_cb(tick_cb);
    board_init(&board);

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
    cfg.device_name = board.name;
    board_set_brightness(cfg.brightness);

    n8_ui_callbacks_t cb = {};
    cb.ptt = on_ptt;
    cb.mode = on_mode;
    cb.send_text = on_send;
    cb.settings_changed = on_settings;
    cb.power = on_power;
    n8_ui_init(&cfg, &cb);

    demo_init(&model);
    model.mode = (n8_mode_t)prefs.getUChar("mode", N8_MODE_QRV);
    if (!board.has_battery) model.battery = -1;
    int n;
    n8_ui_set_stations(demo_stations(&n), n);
    n8_ui_update(&model);
    Serial.printf("N8-WalkiTalki auf %s (%ux%u), Tastatur: %s\n", board.name, board.width, board.height,
                  board.has_keyboard ? "ja" : "nein");
}

void loop() {
    static uint32_t t_model, t_slow;
    uint32_t now = millis();

    /* Zustand alle 20 ms – gezeichnet wird nur, was sich geändert hat */
    if (now - t_model >= 20) {
        t_model = now;
        demo_tick(&model, now);
        uint32_t up = now / 60000;  /* bis zur Zeit aus dem Netz (Schritt 2): Laufzeit seit dem Start */
        snprintf(model.clock, sizeof model.clock, "%02lu:%02lu", (unsigned long)(up / 60 % 24), (unsigned long)(up % 60));
        if (n8_ui_page() == N8_PAGE_CHAT) model.unread = 0;
        n8_ui_update(&model);
    }

    /* Alle 2 s: Akku und Tastatur */
    if (now - t_slow >= 2000) {
        t_slow = now;
        if (board.has_battery) model.battery = (int8_t)board_battery_percent();
        bool kb = board_keyboard_present();
        if (kb != board.has_keyboard) {
            board.has_keyboard = kb;
            n8_ui_set_keyboard(kb);
        }
    }

    board_loop();
    uint32_t wait = lv_timer_handler();
    if (wait > 5) wait = 5;
    delay(wait);
}
