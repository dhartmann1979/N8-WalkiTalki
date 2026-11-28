// Netzwerk auf dem ESP32: WLAN, Uhrzeit (NTP) und die TCP-Verbindung zum FRN-Server.
// Läuft als eigener Task, damit Verbindungsaufbau und Wartezeiten die Oberfläche nicht bremsen.
#if defined(ARDUINO)

#include "net_esp32.h"

#include <Arduino.h>
#include <WiFi.h>
#include <time.h>

#include "app/app.h"
#include "board/board.h"

static SemaphoreHandle_t mtx;
static volatile bool wifi_restart;
static char wifi_ssid[33], wifi_pass[65];
static volatile bool scan_req;
static char scan_list[12][33];
static volatile int scan_count = -1;

/* ---------------------------------------------------------------- Plattform für app.c */

extern "C" {
void app_lock(void) {
    if (!mtx) mtx = xSemaphoreCreateRecursiveMutex();
    xSemaphoreTakeRecursive(mtx, portMAX_DELAY);
}
void app_unlock(void) { xSemaphoreGiveRecursive(mtx); }
void app_audio_play(const int16_t *pcm, int n) { board_audio_play(pcm, n); }
void app_audio_mic(bool on) { board_audio_mic(on); }
int app_audio_record(int16_t *pcm, int max) { return board_audio_record(pcm, max); }
bool app_audio_dtmf(char key) { return board_audio_dtmf(key, 150); }
bool app_audio_dtmf_busy(void) { return board_audio_dtmf_busy(); }
bool app_clock(char *hhmm) {
    time_t t = time(NULL);
    if (t < 1600000000) return false;  /* noch keine Zeit aus dem Netz */
    struct tm tm;
    localtime_r(&t, &tm);
    snprintf(hhmm, 6, "%02d:%02d", tm.tm_hour, tm.tm_min);
    return true;
}
}

/* ---------------------------------------------------------------- WLAN */

static void wifi_begin(void) {
    WiFi.disconnect(true);
    if (!wifi_ssid[0]) return;
    WiFi.mode(WIFI_STA);
    WiFi.setSleep(false);  /* sonst schwankt die Antwortzeit stark */
    WiFi.begin(wifi_ssid, wifi_pass);
}

void net_set_wifi(const char *ssid, const char *pass) {
    snprintf(wifi_ssid, sizeof wifi_ssid, "%s", ssid);
    snprintf(wifi_pass, sizeof wifi_pass, "%s", pass);
    wifi_restart = true;
}

void net_scan(void) { scan_req = true; }

int net_scan_result(char (*list)[33], int max) {
    int n = scan_count;
    if (n < 0) return -1;
    if (n > max) n = max;
    for (int i = 0; i < n; i++) memcpy(list[i], scan_list[i], 33);
    scan_count = -1;
    return n;
}

static void do_scan(void) {
    int n = WiFi.scanNetworks(false, false);
    int k = 0;
    for (int i = 0; i < n && k < 12; i++) {
        String s = WiFi.SSID(i);
        if (!s.length()) continue;
        bool dup = false;
        for (int j = 0; j < k; j++) dup |= strcmp(scan_list[j], s.c_str()) == 0;
        if (dup) continue;
        snprintf(scan_list[k++], 33, "%s", s.c_str());
    }
    WiFi.scanDelete();
    scan_count = k;
}

/* ---------------------------------------------------------------- Task */

static void net_task(void *) {
    WiFiClient tcp;
    uint8_t buf[1024];
    bool connected = false;
    uint32_t next_try = 0;
    bool ntp = false;
    wl_status_t last_wifi = WL_IDLE_STATUS;

    for (;;) {
        uint32_t now = millis();

        if (wifi_restart) {
            wifi_restart = false;
            if (connected) {
                tcp.stop();
                app_net_closed("WLAN neu");
                connected = false;
            }
            wifi_begin();
        }
        if (scan_req) {
            scan_req = false;
            do_scan();
            if (wifi_ssid[0] && WiFi.status() != WL_CONNECTED) wifi_begin();
        }

        wl_status_t ws = WiFi.status();
        if (ws != last_wifi) {
            last_wifi = ws;
            char info[64];
            if (ws == WL_CONNECTED) {
                snprintf(info, sizeof info, "WLAN %s verbunden (%s)", wifi_ssid, WiFi.localIP().toString().c_str());
                if (!ntp) {
                    /* Mitteleuropäische Zeit mit Sommerzeit */
                    configTzTime("CET-1CEST,M3.5.0,M10.5.0/3", "pool.ntp.org", "time.google.com");
                    ntp = true;
                }
            } else if (!wifi_ssid[0]) {
                snprintf(info, sizeof info, "WLAN nicht eingerichtet");
            } else {
                snprintf(info, sizeof info, "WLAN %s: verbinde …", wifi_ssid);
            }
            app_net_wifi(ws == WL_CONNECTED, info);
        }

        bool reconnect = false;
        bool want = app_net_wanted(&reconnect);
        if (connected && (!want || reconnect || !tcp.connected())) {
            bool lost = !tcp.connected();
            tcp.stop();
            app_net_closed(lost ? "Server hat getrennt" : "neu verbinden");
            connected = false;
            next_try = reconnect ? now : now + app_net_retry_ms();
        }
        if (reconnect) next_try = now;

        if (!connected && want && (int32_t)(now - next_try) >= 0) {
            char host[64];
            uint16_t port;
            if (app_net_target(host, sizeof host, &port)) {
                app_net_connecting(host, port);
                if (tcp.connect(host, port, 8000)) {
                    tcp.setNoDelay(true);
                    connected = true;
                    app_net_connected(millis());
                } else {
                    app_net_failed("Server nicht erreichbar");
                    next_try = millis() + app_net_retry_ms();
                }
            }
        }

        if (connected) {
            int avail;
            while ((avail = tcp.available()) > 0) {
                int n = tcp.read(buf, avail > (int)sizeof buf ? sizeof buf : avail);
                if (n <= 0) break;
                if (app_net_data(buf, n, millis()) < 0) {
                    tcp.stop();
                    app_net_closed("Protokollfehler");
                    connected = false;
                    next_try = millis() + app_net_retry_ms();
                    break;
                }
            }
            if (connected && app_net_tick(millis()) < 0) {
                tcp.stop();
                app_net_closed("Server antwortet nicht");
                connected = false;
                next_try = millis() + app_net_retry_ms();
            }
            size_t n;
            while (connected && (n = app_net_take(buf, sizeof buf)) > 0) tcp.write(buf, n);
        }
        vTaskDelay(pdMS_TO_TICKS(5));
    }
}

void net_start(void) {
    if (!mtx) mtx = xSemaphoreCreateRecursiveMutex();
    WiFi.persistent(false);
    WiFi.mode(WIFI_STA);
    wifi_restart = true;
    xTaskCreatePinnedToCore(net_task, "net", 8192, NULL, 4, NULL, 0);
}

#endif
