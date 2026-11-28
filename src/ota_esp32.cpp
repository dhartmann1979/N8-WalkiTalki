// Siehe ota_esp32.h
#include "ota_esp32.h"

#include <Arduino.h>
#include <HTTPClient.h>
#include <HTTPUpdate.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <esp_heap_caps.h>

#ifndef N8_ENV
#define N8_ENV ""  /* Name des Images (tdeck, cyd28 …), kommt aus dem CI; leer = kein Autoupdate */
#endif

#define OTA_REPO "dhartmann1979/N8-WalkiTalki"

static volatile bool busy;
static char status_text[96] = "Noch nicht geprüft";
static volatile bool status_changed, status_error;
static portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;

static void set_status(bool err, const char *fmt, ...) {
    char b[96];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(b, sizeof b, fmt, ap);
    va_end(ap);
    portENTER_CRITICAL(&mux);
    memcpy(status_text, b, sizeof b);
    status_changed = true;
    status_error = err;
    portEXIT_CRITICAL(&mux);
    Serial.printf("Update: %s\n", b);
}

const char *ota_status(bool *changed, bool *is_error) {
    static char copy[96];
    portENTER_CRITICAL(&mux);
    memcpy(copy, status_text, sizeof copy);
    if (changed) *changed = status_changed;
    if (is_error) *is_error = status_error;
    status_changed = false;
    portEXIT_CRITICAL(&mux);
    return copy;
}

bool ota_busy(void) { return busy; }

/* „v1.2.3-xyz“ → 1, 2, 3 und ob ein Zusatz folgt */
static bool parse(const char *v, int n[3], bool *pre) {
    if (*v == 'v' || *v == 'V') v++;
    for (int i = 0; i < 3; i++) {
        if (*v < '0' || *v > '9') return false;
        n[i] = (int)strtol(v, (char **)&v, 10);
        if (i < 2) {
            if (*v != '.') return false;
            v++;
        }
    }
    *pre = *v == '-';
    return true;
}

bool ota_newer(const char *a, const char *b) {
    int x[3], y[3];
    bool xp, yp;
    if (!parse(a, x, &xp)) return false;
    if (!parse(b, y, &yp)) return true;  /* eigene Version unbekannt („dev“): jede echte ist neuer */
    for (int i = 0; i < 3; i++)
        if (x[i] != y[i]) return x[i] > y[i];
    return yp && !xp;  /* gleiche Nummer: die fertige Version ist neuer als eine Vorabversion */
}

/* Weg 1: github.com/…/releases/latest leitet auf …/releases/tag/<version> um. Kurze Antwort, kein
 * Anfragen-Limit wie bei der API. */
static bool latest_tag_redirect(char *tag, size_t n) {
    WiFiClientSecure tls;
    tls.setInsecure();
    HTTPClient http;
    http.setUserAgent("N8-WalkiTalki");
    http.setConnectTimeout(10000);
    http.setTimeout(10000);
    http.setFollowRedirects(HTTPC_DISABLE_FOLLOW_REDIRECTS);
    const char *keys[] = {"Location"};
    if (!http.begin(tls, "https://github.com/" OTA_REPO "/releases/latest")) return false;
    http.collectHeaders(keys, 1);
    int code = http.GET();
    String loc = http.header("Location");
    http.end();
    int p = loc.lastIndexOf("/tag/");
    Serial.printf("Update: github.com antwortet %d, %s\n", code, loc.c_str());
    if ((code != 301 && code != 302) || p < 0) return false;
    snprintf(tag, n, "%s", loc.substring(p + 5).c_str());
    return tag[0] != 0;
}

/* Weg 2: GitHub-API */
static bool latest_tag_api(char *tag, size_t n) {
    WiFiClientSecure tls;
    tls.setInsecure();  /* GitHub wechselt Zertifikate; das Image prüft der Bootloader selbst */
    HTTPClient http;
    http.setUserAgent("N8-WalkiTalki");
    http.setTimeout(10000);
    http.setConnectTimeout(10000);
    Serial.printf("Update: freier RAM intern %u KB, größter Block %u KB\n",
                  (unsigned)(heap_caps_get_free_size(MALLOC_CAP_INTERNAL) / 1024),
                  (unsigned)(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL) / 1024));
    if (!http.begin(tls, "https://api.github.com/repos/" OTA_REPO "/releases/latest")) return false;
    http.addHeader("Accept", "application/vnd.github+json");
    int code = http.GET();
    if (code != 200) {
        char err[64] = "";
        if (code < 0) tls.lastError(err, sizeof err);
        if (code == 403 || code == 429)
            set_status(true, "GitHub: zu viele Anfragen, später erneut (%d)", code);
        else if (code < 0)
            set_status(true, "GitHub nicht erreichbar: %s %s", http.errorToString(code).c_str(), err);
        else
            set_status(true, "GitHub antwortet mit Fehler %d", code);
        http.end();
        return false;
    }
    /* Nur bis „tag_name“ lesen, die Antwort ist sonst recht groß */
    WiFiClient *s = http.getStreamPtr();
    char win[24] = {0};
    const char *key = "\"tag_name\":\"";
    size_t kl = strlen(key);
    uint32_t until = millis() + 10000;
    bool found = false;
    size_t got = 0;
    while (millis() < until && (http.connected() || s->available())) {
        int c = s->read();
        if (c < 0) {
            delay(5);
            continue;
        }
        if (!found) {
            memmove(win, win + 1, kl - 1);
            win[kl - 1] = (char)c;
            if (memcmp(win, key, kl) == 0) found = true;
        } else {
            if (c == '"' || got + 1 >= n) break;
            tag[got++] = (char)c;
        }
    }
    tag[got] = 0;
    http.end();
    if (!got) set_status(true, "Keine Version auf GitHub gefunden");
    return got > 0;
}

static void ota_task(void *arg) {
    bool install = (bool)(intptr_t)arg;
    char tag[32];
    if (WiFi.status() != WL_CONNECTED) {
        set_status(true, "Kein WLAN – Update nicht möglich");
    } else if (latest_tag_redirect(tag, sizeof tag) || latest_tag_api(tag, sizeof tag)) {
        if (!ota_newer(tag, N8_VERSION)) {
            set_status(false, "Aktuell – neueste Version ist %s", tag);
        } else if (!install || !N8_ENV[0]) {
            set_status(false, "Neue Version %s verfügbar", tag);
        } else {
            set_status(false, "Lade %s …", tag);
            char url[160];
            snprintf(url, sizeof url, "https://github.com/" OTA_REPO "/releases/download/%s/n8-walkitalki-" N8_ENV "-ota.bin",
                     tag);
            WiFiClientSecure tls;
            tls.setInsecure();
            httpUpdate.setFollowRedirects(HTTPC_FORCE_FOLLOW_REDIRECTS);
            httpUpdate.rebootOnUpdate(false);
            static int last_pct = -1;
            last_pct = -1;
            httpUpdate.onProgress([&](int cur, int total) {
                int pct = total > 0 ? (int)((int64_t)cur * 100 / total) : 0;
                if (pct / 5 != last_pct / 5) {
                    last_pct = pct;
                    set_status(false, "Lade %s … %d %%", tag, pct);
                }
            });
            t_httpUpdate_return r = httpUpdate.update(tls, url);
            if (r == HTTP_UPDATE_OK) {
                set_status(false, "%s installiert – starte neu …", tag);
                delay(1500);
                ESP.restart();
            } else {
                set_status(true, "Update fehlgeschlagen: %s", httpUpdate.getLastErrorString().c_str());
            }
        }
    }
    busy = false;
    vTaskDelete(NULL);
}

void ota_start(bool install) {
    if (busy) return;
    busy = true;
    set_status(false, "Suche nach Updates …");
    if (xTaskCreatePinnedToCore(ota_task, "ota", 16384, (void *)(intptr_t)install, 2, NULL, 0) != pdPASS) busy = false;
}
