// Siehe ota_esp32.h
#include "ota_esp32.h"

#include <Arduino.h>
#include <HTTPClient.h>
#include <Update.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <esp_heap_caps.h>
#include <mbedtls/platform.h>
#include <time.h>

#include "ca_bundle.h"

#ifndef N8_ENV
#define N8_ENV ""  /* Name des Images (tdeck, cyd28 …), kommt aus dem CI; leer = kein Autoupdate */
#endif

#define OTA_REPO "dhartmann1979/N8-WalkiTalki"

static volatile bool busy;
static char status_text[128] = "Noch nicht geprüft";
static volatile bool status_changed, status_error;
static portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;
static volatile uint32_t status_at;  /* wann sich der Stand zuletzt geändert hat */

static void set_status(bool err, const char *fmt, ...) {
    char b[sizeof status_text];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(b, sizeof b, fmt, ap);
    va_end(ap);
    portENTER_CRITICAL(&mux);
    memcpy(status_text, b, sizeof b);
    status_changed = true;
    status_error = err;
    status_at = millis();
    portEXIT_CRITICAL(&mux);
    Serial.printf("Update: %s\n", b);
}

const char *ota_status(bool *changed, bool *is_error) {
    /* Hängt eine Stufe länger als 60 s, das sagen – mit der Stufe, an der es hängt */
    static uint32_t warned_at;
    if (busy && status_at && millis() - status_at > 60000 && warned_at != status_at) {
        char st[sizeof status_text];
        portENTER_CRITICAL(&mux);
        memcpy(st, status_text, sizeof st);
        portEXIT_CRITICAL(&mux);
        if (!strstr(st, "keine Antwort")) set_status(true, "Update: keine Antwort seit 60 s bei „%.60s“", st);
        warned_at = status_at;
    }
    static char copy[sizeof status_text];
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
static char redir_diag[48];  /* was github.com bei Weg 1 geantwortet hat, für die Fehlermeldung */

static unsigned heap_kb(void) { return (unsigned)(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL) / 1024); }

/* 🔒 Seit 0.5.0: jede Verbindung prüft das Zertifikat des Servers gegen die Wurzelzertifikate in ca_bundle.h
 * (Mozilla-Liste, ~55 KB im Flash, im RAM nur eine Zeigertabelle). Vorher lief alles ohne Prüfung – ein
 * Angreifer im WLAN hätte dem Gerät ein fremdes Image unterschieben können, denn der Bootloader prüft nur die
 * Prüfsumme, nicht die Herkunft. */
static void secure(WiFiClientSecure &tls) {
    tls.setCACertBundle(n8_ca_bundle);
    tls.setHandshakeTimeout(20);
}

/* Die Gültigkeit eines Zertifikats lässt sich nur mit richtiger Uhrzeit prüfen. Kurz nach dem Verbinden mit
 * dem WLAN kann NTP noch fehlen – dann bis zu 15 s warten. */
static bool clock_ok(void) {
    for (int i = 0; i < 30; i++) {
        if (time(NULL) > 1735689600) return true; /* nach dem 1.1.2025 */
        if (i == 0) set_status(false, "Warte auf die Uhrzeit (NTP) …");
        delay(500);
    }
    set_status(true, "Update: keine Uhrzeit (NTP) – Zertifikate lassen sich nicht prüfen");
    return false;
}

/* Fehlertext von mbedTLS, wenn die Verbindung scheiterte (z. B. Zertifikat nicht vertrauenswürdig) */
static const char *tls_err(WiFiClientSecure &tls) {
    static char e[64];
    e[0] = 0;
    tls.lastError(e, sizeof e);
    return e;
}

static bool latest_tag_redirect(char *tag, size_t n) {
    redir_diag[0] = 0;
    set_status(false, "Frage github.com … (RAM %u KB)", heap_kb());
    WiFiClientSecure tls;
    secure(tls);
    HTTPClient http;
    http.setUserAgent("N8-WalkiTalki");
    http.setConnectTimeout(10000);
    http.setTimeout(10000);
    http.setFollowRedirects(HTTPC_DISABLE_FOLLOW_REDIRECTS);
    const char *keys[] = {"Location"};
    if (!http.begin(tls, "https://github.com/" OTA_REPO "/releases/latest")) return false;
    http.collectHeaders(keys, 1);
    int code = http.GET();
    if (code < 0) snprintf(redir_diag, sizeof redir_diag, "%s %s", http.errorToString(code).c_str(), tls_err(tls));
    else if (code != 301 && code != 302) snprintf(redir_diag, sizeof redir_diag, "Antwort %d", code);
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
    set_status(false, "Frage GitHub-API … (github.com: %s)", redir_diag[0] ? redir_diag : "?");
    WiFiClientSecure tls;
    secure(tls);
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
            set_status(true, "GitHub: zu viele Anfragen (%d), Umleitung: %s", code, redir_diag);
        else if (code < 0)
            set_status(true, "GitHub nicht erreichbar: %s %s (Umleitung: %s, RAM %u KB)",
                       http.errorToString(code).c_str(), err, redir_diag, heap_kb());
        else
            set_status(true, "GitHub antwortet mit Fehler %d (Umleitung: %s)", code, redir_diag);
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

/* Image laden und schreiben. Die Umleitung von github.com auf den Download-Server wird selbst
 * aufgelöst, mit einer frischen TLS-Verbindung je Server; jede Stufe meldet ihren Fehler genau. */
static void download(const char *tag, const char *url) {
    String loc;
    {
        WiFiClientSecure tls;
        secure(tls);
        HTTPClient http;
        http.setUserAgent("N8-WalkiTalki");
        http.setConnectTimeout(15000);
        http.setTimeout(15000);
        http.setFollowRedirects(HTTPC_DISABLE_FOLLOW_REDIRECTS);
        const char *keys[] = {"Location"};
        if (!http.begin(tls, url)) {
            set_status(true, "Update: Adresse ungültig");
            return;
        }
        http.collectHeaders(keys, 1);
        int code = http.GET();
        loc = http.header("Location");
        http.end();
        Serial.printf("Update: %s → %d, Umleitung %u Zeichen\n", url, code, (unsigned)loc.length());
        if (code == 404) {
            set_status(true, "Update: kein Image „n8-walkitalki-" N8_ENV "-ota.bin“ in %s", tag);
            return;
        }
        if (code < 0) {
            set_status(true, "Update: github.com nicht erreichbar (%s %s, RAM %u KB)", http.errorToString(code).c_str(),
                       tls_err(tls), heap_kb());
            return;
        }
        if ((code != 301 && code != 302) || !loc.length()) {
            set_status(true, "Update: github.com antwortet %d statt Umleitung", code);
            return;
        }
    }
    if (!loc.startsWith("https://")) {
        set_status(true, "Update: Download-Adresse ist nicht HTTPS – abgebrochen");
        return;
    }
    WiFiClientSecure tls;
    secure(tls);
    HTTPClient http;
    http.setUserAgent("N8-WalkiTalki");
    http.setConnectTimeout(15000);
    http.setTimeout(15000);
    if (!http.begin(tls, loc)) {
        set_status(true, "Update: Download-Adresse ungültig");
        return;
    }
    int code = http.GET();
    int total = http.getSize();
    Serial.printf("Update: Download-Server → %d, %d Bytes, RAM %u KB\n", code, total, heap_kb());
    if (code != 200) {
        if (code < 0)
            set_status(true, "Update: Download-Server nicht erreichbar (%s %s, RAM %u KB)",
                       http.errorToString(code).c_str(), tls_err(tls), heap_kb());
        else
            set_status(true, "Update: Download-Server antwortet %d", code);
        http.end();
        return;
    }
    if (total <= 0) {
        set_status(true, "Update: Größe des Images unbekannt");
        http.end();
        return;
    }
    if (!Update.begin(total, U_FLASH)) {
        set_status(true, "Update: kein Platz (%d Bytes, %s)", total, Update.errorString());
        http.end();
        return;
    }
    WiFiClient *st = http.getStreamPtr();
    static uint8_t buf[2048];
    int done = 0, last_pct = -1;
    uint32_t idle = millis();
    while (done < total) {
        size_t av = st->available();
        if (!av) {
            if (!http.connected() || millis() - idle > 20000) break;
            delay(5);
            continue;
        }
        int r = st->readBytes(buf, av > sizeof buf ? sizeof buf : av);
        if (r <= 0) continue;
        if (done == 0 && buf[0] != 0xE9) {
            Update.abort();
            set_status(true, "Update: Datei ist kein Firmware-Image");
            http.end();
            return;
        }
        if ((int)Update.write(buf, r) != r) {
            set_status(true, "Update: Schreibfehler bei %d %% (%s)", done * 100 / total, Update.errorString());
            Update.abort();
            http.end();
            return;
        }
        done += r;
        idle = millis();
        int pct = (int)((int64_t)done * 100 / total);
        if (pct / 5 != last_pct / 5) {
            last_pct = pct;
            set_status(false, "Lade %s … %d %%", tag, pct);
        }
    }
    http.end();
    if (done < total) {
        Update.abort();
        set_status(true, "Update: Verbindung bei %d %% abgebrochen – WLAN zu schwach?", done * 100 / total);
        return;
    }
    if (!Update.end(true)) {
        set_status(true, "Update: Image fehlerhaft (%s)", Update.errorString());
        return;
    }
    set_status(false, "%s installiert – starte neu …", tag);
    delay(1500);
    ESP.restart();
}

static void ota_check(bool install) {
    char tag[32];
    if (WiFi.status() != WL_CONNECTED) {
        set_status(true, "Kein WLAN – Update nicht möglich");
    } else if (!clock_ok()) {
        /* Meldung kommt aus clock_ok() */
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
            download(tag, url);
        }
    }
}

/* Der Update-Task wird gleich beim Start angelegt und wartet dann auf Aufträge. Vorher wurde er bei
 * jeder Prüfung neu erzeugt; mit LVGL, WLAN und Ton fand sich dafür aber oft kein 16-KB-Block internen
 * Speichers mehr – der Task startete nie und die Anzeige blieb bei „Suche nach Updates …“ stehen.
 * Der Stack muss intern liegen, weil beim Schreiben in den Flash der PSRAM-Cache abgeschaltet ist. */
#if defined(BOARD_HAS_PSRAM)
#define OTA_STACK 16384
#else
#define OTA_STACK 12288
#endif
static TaskHandle_t ota_handle;
static volatile bool ota_install;

static void ota_task(void *) {
    for (;;) {
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
        ota_check(ota_install);
        busy = false;
    }
}

/* TLS-Speicher in den PSRAM: mbedTLS holt sich für jede Verbindung rund 40 KB (zwei 16-KB-Puffer und
 * mehr), im Arduino-Kern nur aus dem internen RAM. Den teilen sich LVGL, WLAN und Ton, deshalb kam beim
 * Update „SSL – Memory allocation failed“. Große Blöcke kommen jetzt aus dem PSRAM, kleine bevorzugt
 * intern. */
#if defined(BOARD_HAS_PSRAM) && defined(MBEDTLS_PLATFORM_MEMORY) && !defined(MBEDTLS_PLATFORM_CALLOC_MACRO)
#define OTA_TLS_PSRAM 1
static void *tls_calloc(size_t n, size_t size) {
    size_t total = n * size;
    void *p;
    if (total >= 512)
        p = heap_caps_calloc_prefer(n, size, 2, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    else
        p = heap_caps_calloc_prefer(n, size, 2, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    return p;
}
static void tls_free(void *p) { heap_caps_free(p); }
#endif

void ota_init(void) {
#if defined(OTA_TLS_PSRAM)
    if (psramFound()) {
        mbedtls_platform_set_calloc_free(tls_calloc, tls_free);
        Serial.println("Update: TLS-Speicher im PSRAM");
    }
#else
    Serial.println("Update: TLS-Speicher intern");
#endif
    if (ota_handle) return;
    if (xTaskCreatePinnedToCore(ota_task, "ota", OTA_STACK, NULL, 2, &ota_handle, 0) != pdPASS) ota_handle = NULL;
    Serial.printf("Update: Task %s\n", ota_handle ? "bereit" : "NICHT angelegt");
}

void ota_start(bool install) {
    if (busy) return;
    if (!ota_handle) ota_init();
    if (!ota_handle) {
        set_status(true, "Update: zu wenig Speicher für den Update-Task (größter Block %u KB)", heap_kb());
        return;
    }
    busy = true;
    ota_install = install;
    set_status(false, "Suche nach Updates …");
    xTaskNotifyGive(ota_handle);
}
