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
#include "ota_esp32.h"
#include "sd_esp32.h"
#ifdef N8_ENV
#define N8_ENV_NAME N8_ENV
#else
#define N8_ENV_NAME "lokal gebaut"
#endif
#include <WiFi.h>
#include "ui/n8_ui.h"

static board_info_t board;
static n8_model_t model;
static Preferences prefs;
static bool demo;
static bool pk_mode_toggle;  /* PTT-Hardware-Taste: Umschalten statt Halten (Einstellung „pttmode“) */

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
    prefs.putBool("autoupd", cfg->auto_update);
    board_set_brightness(cfg->brightness);
    board_audio_volume(cfg->volume);
    board_audio_mic_gain(cfg->mic_gain);
    if (cfg->ptt_mode_toggle != pk_mode_toggle) {
        pk_mode_toggle = cfg->ptt_mode_toggle;
        prefs.putBool("pttmode", pk_mode_toggle);
        Serial.printf("PTT-Modus: %s\n", pk_mode_toggle ? "Umschalten" : "Halten");
    }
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

static void on_update_check(void) { ota_start(true); }

/* ---------------------------------------------------------------- Frei belegbare PTT-Taste
 * Tastatur: T-Deck meldet nur das Drücken → Taste schaltet Senden an und aus; T-Deck Pro meldet auch
 * das Loslassen → halten = Senden. GPIO: Taste gegen GND, halten = Senden. Gespeichert als
 * „pttk_t“ (0 keine, 1 Tastatur, 2 GPIO) und „pttk_v“ (Tastencode bzw. GPIO-Nummer). */
enum { PK_NONE, PK_KEY, PK_GPIO };
static uint8_t pk_type;
static uint32_t pk_val;
static volatile bool pk_key_down;  /* Zustand über die Tastatur */
static uint32_t pk_learn_until;
static uint8_t pk_learn_high;      /* Bitmaske: Kandidaten, die beim Start des Anlernens HIGH waren */

static void pk_name(char *b, size_t n) {
    if (pk_type == PK_GPIO) snprintf(b, n, "GPIO %u", (unsigned)pk_val);
    else if (pk_type != PK_KEY) b[0] = 0;
    else if (pk_val == ' ') snprintf(b, n, "Leertaste");
    else if (pk_val == LV_KEY_ENTER) snprintf(b, n, "Enter");
    else if (pk_val == LV_KEY_BACKSPACE) snprintf(b, n, "Rücktaste");
    else if (pk_val == LV_KEY_ESC) snprintf(b, n, "Esc");
    else if (pk_val > ' ' && pk_val < 127) snprintf(b, n, "Taste %c", (char)pk_val);
    else snprintf(b, n, "Taste %u", (unsigned)pk_val);
}

static void pk_apply(bool save) {
    board_ptt_gpio = pk_type == PK_GPIO ? (int)pk_val : -1;
    if (pk_type == PK_GPIO) pinMode(pk_val, INPUT_PULLUP);
    pk_key_down = false;
    if (save) {
        prefs.putUChar("pttk_t", pk_type);
        prefs.putUInt("pttk_v", pk_val);
    }
    char nm[32];
    pk_name(nm, sizeof nm);
    n8_ui_set_ptt_key(nm, pk_type == PK_KEY && !board.kb_release);
    Serial.printf("PTT-Taste: %s\n", nm[0] ? nm : "keine");
}

static void pk_assigned(void) {
    pk_learn_until = 0;
    pk_apply(true);
    char nm[32], t[64];
    pk_name(nm, sizeof nm);
    snprintf(t, sizeof t, "PTT liegt jetzt auf %s", nm);
    n8_ui_toast(t, false);
}

static bool pk_key_hook(uint32_t key, bool down) {
    if (pk_learn_until) {
        if (!down) return true;
        if (key == LV_KEY_ESC) {  /* Esc bricht das Anlernen ab */
            pk_learn_until = 0;
            n8_ui_toast("Anlernen abgebrochen", false);
            return true;
        }
        pk_type = PK_KEY;
        pk_val = key;
        pk_assigned();
        return true;
    }
    if (pk_type != PK_KEY || key != pk_val || n8_ui_typing()) return false;
    if (board.kb_release) pk_key_down = down;
    else if (down) pk_key_down = !pk_key_down;
    return true;
}

static void on_ptt_learn(void) {
    const uint8_t *pins;
    int n = board_ptt_gpio_candidates(&pins);
    pk_learn_high = 0;
    for (int i = 0; i < n && i < 8; i++) {
        if (pk_type != PK_GPIO || pins[i] != pk_val) pinMode(pins[i], INPUT_PULLUP);
        if (digitalRead(pins[i]) == HIGH) pk_learn_high |= 1 << i;
    }
    pk_learn_until = millis() + 10000;
    char t[96] = "PTT anlernen: jetzt die Taste drücken (10 s)";
    if (!board.has_keyboard) {
        int len = snprintf(t, sizeof t, "PTT anlernen: Taste an GPIO");
        for (int i = 0; i < n && len < (int)sizeof t - 8; i++) len += snprintf(t + len, sizeof t - len, "%s %u", i ? "," : "", pins[i]);
        snprintf(t + len, sizeof t - len, " drücken");
    }
    n8_ui_toast(t, false);
}

static void on_ptt_clear(void) {
    pk_type = PK_NONE;
    pk_val = 0;
    pk_apply(true);
    n8_ui_toast("PTT-Taste gelöscht – PTT wieder auf dem Display", false);
}

/* aus loop(): Anlernen über GPIO und Zustand der PTT-Taste */
static bool pk_loop(uint32_t now) {
    if (pk_learn_until) {
        if ((int32_t)(now - pk_learn_until) > 0) {
            pk_learn_until = 0;
            n8_ui_toast("Keine Taste erkannt", true);
        } else {
            const uint8_t *pins;
            int n = board_ptt_gpio_candidates(&pins);
            for (int i = 0; i < n && i < 8; i++)
                if ((pk_learn_high & (1 << i)) && digitalRead(pins[i]) == LOW) {
                    pk_type = PK_GPIO;
                    pk_val = pins[i];
                    pk_assigned();
                    return false;
                }
        }
        return false;
    }
    if (pk_type == PK_GPIO) {
        /* entprellt: 30 ms stabil */
        static bool st, raw;
        static uint32_t since;
        bool r = digitalRead(pk_val) == LOW;
        if (r != raw) raw = r, since = now;
        else if (now - since >= 30) st = raw;
        return st;
    }
    return pk_type == PK_KEY && pk_key_down;
}

static void on_dtmf(char key) {
    Serial.printf("DTMF %c\n", key);
    if (demo) board_audio_dtmf(key, 150);  /* Demo: nur im Lautsprecher */
    else app_ui_dtmf(key);
}

/* Autoupdate: 30 s nach dem ersten WLAN-Kontakt, danach zu jeder vollen Stunde (ohne Uhrzeit aus dem
 * Netz: stündlich ab dem Start). Nie während eines Durchgangs – dann wird gleich danach geprüft. */
static void update_loop(uint32_t now) {
    static uint32_t first_at, last_at;
    static int last_hour = -1;
    static bool pending;
    bool changed, err;
    const char *st = ota_status(&changed, &err);
    if (changed) {
        n8_ui_set_update_info(st);
        /* Fortschritt nur in den Einstellungen, Wichtiges auch als Meldung */
        bool important = err || strstr(st, "installiert") || strstr(st, "verfügbar") ||
                         (strstr(st, "Lade") && !strstr(st, "%"));
        if (important) n8_ui_toast(st, err);
    }
    if (!n8_ui_config()->auto_update || WiFi.status() != WL_CONNECTED) {
        first_at = 0;
        return;
    }
    if (!first_at) {
        first_at = now + 30000;
        pending = true;  /* einmal kurz nach dem Verbinden */
    }
    time_t t = time(NULL);
    if (t > 1600000000) {
        struct tm tm;
        localtime_r(&t, &tm);
        if (last_hour < 0) last_hour = tm.tm_hour;
        if (tm.tm_hour != last_hour) {  /* volle Stunde */
            last_hour = tm.tm_hour;
            pending = true;
        }
    } else if (last_at && now - last_at >= 3600UL * 1000) {
        pending = true;
    }
    if (!pending || (int32_t)(now - first_at) < 0 || ota_busy() || model.tx || model.rx) return;
    pending = false;
    last_at = now;
    if (strcmp(N8_VERSION, "dev") != 0) ota_start(true);
}

/* ---------------------------------------------------------------- Ton-Test (Einstellungen → Ton testen)
 * 1. zwei Pieptöne über den Lautsprecher, 2. drei Sekunden aufnehmen, 3. Aufnahme abspielen.
 * Die Meldungen zeigen, ob vom Mikrofon etwas ankommt; die USB-Ausgabe nennt die Zahlen. */

enum { AT_IDLE, AT_BEEP, AT_REC, AT_PLAY };
static int at_phase;
static uint32_t at_t;
static int16_t *at_buf;
static int at_len, at_pos, at_peak;
static uint32_t at_clips;
static int16_t *at_raw;  /* Rohaufnahme 16 kHz Stereo für die SD-Karte (nur mit PSRAM) */
#define AT_RAW_FRAMES (16000 * 3 + 1600)
#define AT_MAX (AUDIO_TEST_RATE * 3)
#define AUDIO_TEST_RATE 8000

static void on_audio_test(void) {
    if (at_phase != AT_IDLE) return;
    /* 0,4 s 800 Hz und 0,4 s 1200 Hz, in kleinen Stücken erzeugt (kein großer fester Puffer: beim
     * ESP32 ohne PSRAM ist der Platz für feste Variablen knapp) */
    const int total = AUDIO_TEST_RATE * 8 / 10, half = total / 2;
    int16_t chunk[160];
    for (int pos = 0; pos < total; pos += 160) {
        for (int j = 0; j < 160; j++) {
            int i = pos + j;
            float f = i < half ? 800.0f : 1200.0f;
            int k = i % half;
            float env = k < 400 ? k / 400.0f : 1.0f;
            chunk[j] = (int16_t)(12000.0f * env * sinf(6.2832f * f * i / AUDIO_TEST_RATE));
        }
        board_audio_play(chunk, 160);
    }
    n8_ui_toast("Ton-Test: Piep – kommt etwas aus dem Lautsprecher?", false);
    Serial.println("Ton-Test: Testton gespielt");
    at_phase = AT_BEEP;
    at_t = millis();
}

static void audio_test_loop(uint32_t now) {
    switch (at_phase) {
    case AT_BEEP:
        if (now - at_t < 1500) return;
        if (!board_audio_has_mic()) {
            n8_ui_toast("Ton-Test: Kein Mikrofon gefunden", true);
            Serial.println("Ton-Test: kein Mikrofon");
            at_phase = AT_IDLE;
            return;
        }
        if (!at_buf) at_buf = (int16_t *)malloc(AT_MAX * sizeof(int16_t));
        if (!at_buf) {
            at_phase = AT_IDLE;
            return;
        }
        at_len = at_peak = 0;
        at_clips = board_audio_mic_clips();
        if (sd_present() && board_audio_raw_rate() && psramFound()) {
            if (!at_raw) at_raw = (int16_t *)ps_malloc(AT_RAW_FRAMES * 4);
            if (at_raw) board_audio_raw_arm(at_raw, AT_RAW_FRAMES);
        }
        board_audio_mic(true);
        n8_ui_toast("Ton-Test: Jetzt 3 Sekunden sprechen …", false);
        at_phase = AT_REC;
        at_t = now;
        return;
    case AT_REC: {
        int n = board_audio_record(at_buf + at_len, AT_MAX - at_len);
        for (int i = 0; i < n; i++) {
            int v = abs(at_buf[at_len + i]);
            if (v > at_peak) at_peak = v;
        }
        at_len += n;
        if (now - at_t < 3000 && at_len < AT_MAX) return;
        board_audio_mic(false);
        int raw_frames = at_raw ? board_audio_raw_stop() : 0;
        bool wav = false;
        if (sd_present()) {
            /* für die Fehlersuche: was gesendet würde (8 kHz) und was vom Wandler kam (Stereo) */
            wav = sd_write_wav("mikrofon-8k.wav", at_buf, at_len, 1, 8000);
            if (raw_frames > 0)
                wav = sd_write_wav("mikrofon-roh.wav", at_raw, raw_frames, 2, board_audio_raw_rate()) && wav;
        }
        int pct = at_peak * 100 / 32768;
        Serial.printf("Ton-Test: %d Samples aufgenommen (erwartet ~24000), Spitze %d (%d %%)\n", at_len, at_peak, pct);
        char t[128];
        if (at_len < 1000)
            snprintf(t, sizeof t, "Ton-Test: Vom Mikrofon kommen keine Daten (%d)", at_len);
        else if (pct < 2)
            snprintf(t, sizeof t, "Ton-Test: Mikrofon liefert nur Stille (Spitze %d %%)", pct);
        else if (board_audio_mic_clips() - at_clips > 20)
            snprintf(t, sizeof t, "Ton-Test: Wiedergabe … Mikrofon übersteuert – Regler Mikrofon zurücknehmen");
        else
            snprintf(t, sizeof t, "Ton-Test: Wiedergabe … Mikrofon-Spitze %d %%", pct);
        if (wav) {
            size_t l = strlen(t);
            snprintf(t + l, sizeof t - l, " (WAV auf SD)");
        }
        n8_ui_toast(t, at_len < 1000 || pct < 2);
        at_pos = 0;
        at_phase = AT_PLAY;
        at_t = now - 1000;
        return;
    }
    case AT_PLAY:
        /* in Häppchen nachfüllen: 1600 Samples = 200 ms, der Puffer fasst 1 s */
        if (now - at_t < 200) return;
        at_t = now;
        if (at_pos < at_len) {
            int n = at_len - at_pos > 1600 ? 1600 : at_len - at_pos;
            board_audio_play(at_buf + at_pos, n);
            at_pos += n;
        } else {
            at_phase = AT_IDLE;
        }
        return;
    }
}

static void on_power(void) {
    static bool off;
    off = !off;
    board_set_brightness(off ? 0 : n8_ui_config()->brightness);
}

/* ---------------------------------------------------------------- FRN verbinden / trennen, SD-Karte */

static void on_frn_connect(bool on) {
    if (demo) {
        n8_ui_toast("Demo – erst FRN-Konto eintragen", true);
        return;
    }
    app_ui_connect(on);
    n8_ui_toast(on ? "Verbinde mit FRN …" : "Von FRN getrennt", false);
}

static void sd_refresh(void) {
    char t[200];
    sd_info(t, sizeof t);
    n8_ui_set_sd_info(t);
}

static void on_sd_action(n8_sd_action_t a) {
    char msg[96] = "";
    bool ok = true;
    switch (a) {
    case N8_SD_REFRESH:
        ok = sd_rescan();
        snprintf(msg, sizeof msg, ok ? "SD-Karte gefunden" : "Keine SD-Karte gefunden");
        break;
    case N8_SD_BACKUP: ok = sd_backup(msg, sizeof msg); break;
    case N8_SD_FORMAT: ok = sd_format(msg, sizeof msg); break;
    case N8_SD_RESTORE:
        ok = sd_restore(msg, sizeof msg);
        n8_ui_toast(msg, !ok);
        if (ok) {
            /* Oberfläche die Meldung noch zeigen lassen, dann mit den neuen Einstellungen starten */
            uint32_t t0 = millis();
            while (millis() - t0 < 2000) {
                lv_timer_handler();
                delay(5);
            }
            ESP.restart();
        }
        sd_refresh();
        return;
    }
    if (msg[0]) n8_ui_toast(msg, !ok);
    sd_refresh();
}

/* Durchgänge für die Statistik festhalten (fallende Flanke von Empfang / Senden) */
static void sd_pass_loop(void) {
    static bool rx, tx;
    static char call[16], info[48];
    static uint32_t ms;
    if (demo || !sd_present()) {
        rx = model.rx;
        tx = model.tx;
        return;
    }
    if (model.rx || model.tx) {
        strlcpy(call, model.callsign, sizeof call);
        strlcpy(info, model.info, sizeof info);
        ms = model.talk_ms;
    }
    if ((rx && !model.rx) || (tx && !model.tx)) {
        bool own = tx && !model.tx;
        const char *c = call;
        if (own) c = model.own_call[0] ? model.own_call : app_account()->callsign;
        if (c[0]) {
            sd_log_pass(c, own ? "" : info, model.room, ms, own);
            if (n8_ui_page() == N8_PAGE_SETTINGS) sd_refresh();
        }
    }
    rx = model.rx;
    tx = model.tx;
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
    ota_init();  /* vor allem anderen, solange der Speicher noch am Stück frei ist */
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
    cfg.version = N8_VERSION;
    cfg.auto_update = prefs.getBool("autoupd", true);
    pk_type = prefs.getUChar("pttk_t", PK_NONE);
    pk_val = prefs.getUInt("pttk_v", 0);
    {
        /* gespeicherten GPIO nur übernehmen, wenn er an diesem Gerät erlaubt ist */
        const uint8_t *pins;
        int n = board_ptt_gpio_candidates(&pins);
        bool ok = pk_type != PK_GPIO;
        for (int i = 0; i < n; i++) ok |= pins[i] == pk_val;
        if (!ok) pk_type = PK_NONE;
    }
    pk_name(cfg.ptt_key, sizeof cfg.ptt_key);
    pk_mode_toggle = prefs.getBool("pttmode", false);
    cfg.ptt_mode_toggle = pk_mode_toggle;
    cfg.ptt_toggle_forced = pk_type == PK_KEY && !board.kb_release;
    cfg.ptt_toggle = cfg.ptt_toggle_forced || pk_mode_toggle;
    board_ptt_gpio = pk_type == PK_GPIO ? (int)pk_val : -1;
    if (pk_type == PK_GPIO) pinMode(pk_val, INPUT_PULLUP);
    board_key_hook = pk_key_hook;
    board_set_brightness(cfg.brightness);
    board_audio_volume(cfg.volume);
    board_audio_mic_gain(cfg.mic_gain);

    n8_ui_callbacks_t cb = {};
    cb.ptt = on_ptt;
    cb.dtmf = on_dtmf;
    cb.ptt_learn = on_ptt_learn;
    cb.ptt_clear = on_ptt_clear;
    cb.mode = on_mode;
    cb.send_text = on_send;
    cb.settings_changed = on_settings;
    cb.power = on_power;
    cb.account_changed = on_account;
    cb.room_selected = on_room;
    cb.wifi_scan = on_scan;
    cb.audio_test = on_audio_test;
    cb.update_check = on_update_check;
    cb.frn_connect = on_frn_connect;
    cb.sd_action = on_sd_action;
    BOOT_LOG("Oberfläche …");
    n8_ui_init(&cfg, &cb);
    BOOT_LOG("Oberfläche fertig");
    BOOT_LOG("SD-Karte …");
    sd_start();
    sd_refresh();
    BOOT_LOG("SD-Karte %s", sd_present() ? "da" : "nicht da");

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
    Serial.printf("N8-WalkiTalki %s (%s)\n", N8_VERSION, N8_ENV_NAME);
    Serial.printf("N8-WalkiTalki auf %s (%ux%u), Tastatur: %s, %s\n", board.name, board.width, board.height,
                  board.has_keyboard ? "ja" : "nein", demo ? "Demo" : "FRN");
}

static bool wifi_up;
static int8_t wifi_rssi, wifi_bars;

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
        model.wifi = wifi_up;  /* echte WLAN-Anzeige, auch im Demo-Betrieb */
        model.wifi_rssi = wifi_rssi;
        model.wifi_rssi_bars = wifi_bars;
        if (n8_ui_page() == N8_PAGE_CHAT) model.unread = 0;
        n8_ui_update(&model);
    }

    /* Alle 500 ms: WLAN-Signal, Akku, Tastatur, WLAN-Suche */
    if (now - t_slow >= 500) {
        t_slow = now;
        wifi_up = WiFi.status() == WL_CONNECTED;
        wifi_rssi = wifi_up ? (int8_t)WiFi.RSSI() : 0;
        /* verbunden heißt immer mindestens ein (roter) Balken, auch bei sehr schwachem Signal */
        wifi_bars = !wifi_up ? 0 : (wifi_rssi > -60 ? 4 : wifi_rssi > -70 ? 3 : wifi_rssi > -80 ? 2 : 1);
        static int8_t log_bars = -1;
        if (wifi_bars != log_bars) {
            log_bars = wifi_bars;
            Serial.printf("WLAN: %s, %d dBm, %d Balken\n", wifi_up ? "verbunden" : "nicht verbunden", wifi_rssi, wifi_bars);
        }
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

    /* Ton-Test und Oszilloskop (echte Samples, ~30 Bilder/s) */
    audio_test_loop(now);
    update_loop(now);
    sd_pass_loop();
    static uint32_t t_scope;
    if (now - t_scope >= 33) {
        t_scope = now;
        static int16_t sb[160];
        int n = board_audio_scope(sb, 160);
        if (n > 0) n8_ui_scope_push(sb, n);
    }

    /* PTT-Taste am Gerät (Drehknopf, BOOT- oder Seitentaste) und die frei belegte Taste */
    static bool hw_ptt, raw_prev, latched;
    bool p_key = pk_loop(now);
    bool p_board = board_ptt_pressed();  /* beide immer abfragen (T-Embed wertet dabei den Knopf aus) */
    /* T-Deck-Tastatur schaltet schon selbst um; alles andere je nach Modus halten oder umschalten */
    bool forced = pk_type == PK_KEY && !board.kb_release;
    bool raw = p_board || (p_key && !forced);
    if (raw && !raw_prev) latched = !latched;
    raw_prev = raw;
    if (!pk_mode_toggle) latched = false;
    bool p = (pk_mode_toggle ? latched : raw) || (forced && p_key);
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
