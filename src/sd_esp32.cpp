// Siehe sd_esp32.h
#include "sd_esp32.h"

#include <Arduino.h>
#include <Preferences.h>
#include <dirent.h>
#include <sys/stat.h>
#include <time.h>

#include "board/board.h"

#if defined(N8_SQLITE) && N8_SQLITE
#include <sqlite3.h>
#endif

#define DIR_N8   "/sd/n8-walkitalki"
#define F_BACKUP DIR_N8 "/einstellungen.txt"
#define F_DB     DIR_N8 "/n8.db"

static bool present;

/* ---------------------------------------------------------------- Einstellungen */

/* Alle Schlüssel im Namensraum „n8“ (siehe main.cpp) mit ihrem Typ */
typedef enum { K_STR, K_U8, K_U16, K_U32, K_BOOL } ktype_t;
static const struct {
    const char *key;
    ktype_t type;
} keys[] = {
    {"ssid", K_STR},   {"wpass", K_STR},  {"server", K_STR},  {"port", K_U16},    {"email", K_STR},
    {"pass", K_STR},   {"call", K_STR},   {"name", K_STR},    {"city", K_STR},    {"country", K_STR},
    {"band", K_STR},   {"room", K_STR},   {"mode", K_U8},     {"preset", K_U8},   {"skin", K_U8},
    {"chat", K_U8},    {"bright", K_U8},  {"vol", K_U8},      {"micgain", K_U8},  {"autoupd", K_BOOL},
    {"pttk_t", K_U8},  {"pttk_v", K_U32},  {"pttmode", K_BOOL}, {"micclk", K_U8},  {"rot", K_U8},
};

/* Zeilenumbrüche und \ im Wert maskieren */
static void put_escaped(FILE *f, const char *v) {
    for (; *v; v++) {
        if (*v == '\n') fputs("\\n", f);
        else if (*v == '\\') fputs("\\\\", f);
        else fputc(*v, f);
    }
}

static void unescape(char *v) {
    char *w = v;
    for (char *r = v; *r; r++) {
        if (*r == '\\' && r[1]) {
            r++;
            *w++ = *r == 'n' ? '\n' : *r;
        } else {
            *w++ = *r;
        }
    }
    *w = 0;
}

bool sd_backup(char *msg, size_t n) {
    if (!present) {
        snprintf(msg, n, "Keine SD-Karte");
        return false;
    }
    mkdir(DIR_N8, 0775);
    FILE *f = fopen(F_BACKUP, "w");
    if (!f) {
        snprintf(msg, n, "Sichern fehlgeschlagen: Datei lässt sich nicht anlegen");
        return false;
    }
    Preferences p;
    p.begin("n8", true);
    fputs("# N8-WalkiTalki – Einstellungen (enthält WLAN- und FRN-Passwort!)\n", f);
    time_t t = time(NULL);
    if (t > 1600000000) {
        char ts[32];
        struct tm tm;
        localtime_r(&t, &tm);
        strftime(ts, sizeof ts, "%d.%m.%Y %H:%M", &tm);
        fprintf(f, "# gesichert am %s\n", ts);
    }
    int cnt = 0;
    for (size_t i = 0; i < sizeof keys / sizeof keys[0]; i++) {
        const char *k = keys[i].key;
        if (!p.isKey(k)) continue;
        fprintf(f, "%s=", k);
        switch (keys[i].type) {
        case K_STR: put_escaped(f, p.getString(k, "").c_str()); break;
        case K_U8: fprintf(f, "%u", p.getUChar(k, 0)); break;
        case K_U16: fprintf(f, "%u", p.getUShort(k, 0)); break;
        case K_U32: fprintf(f, "%lu", (unsigned long)p.getUInt(k, 0)); break;
        case K_BOOL: fprintf(f, "%u", p.getBool(k, false) ? 1 : 0); break;
        }
        fputc('\n', f);
        cnt++;
    }
    p.end();
    bool ok = fclose(f) == 0;
    snprintf(msg, n, ok ? "%d Einstellungen auf der SD-Karte gesichert" : "Sichern fehlgeschlagen", cnt);
    return ok;
}

bool sd_restore(char *msg, size_t n) {
    if (!present) {
        snprintf(msg, n, "Keine SD-Karte");
        return false;
    }
    FILE *f = fopen(F_BACKUP, "r");
    if (!f) {
        snprintf(msg, n, "Keine Sicherung auf der Karte (%s)", F_BACKUP + 3);
        return false;
    }
    Preferences p;
    p.begin("n8", false);
    char line[160];
    int cnt = 0;
    while (fgets(line, sizeof line, f)) {
        line[strcspn(line, "\r\n")] = 0;
        if (line[0] == '#' || !line[0]) continue;
        char *eq = strchr(line, '=');
        if (!eq) continue;
        *eq = 0;
        char *v = eq + 1;
        for (size_t i = 0; i < sizeof keys / sizeof keys[0]; i++) {
            if (strcmp(keys[i].key, line) != 0) continue;
            switch (keys[i].type) {
            case K_STR:
                unescape(v);
                p.putString(line, v);
                break;
            case K_U8: p.putUChar(line, (uint8_t)strtoul(v, NULL, 10)); break;
            case K_U16: p.putUShort(line, (uint16_t)strtoul(v, NULL, 10)); break;
            case K_U32: p.putUInt(line, (uint32_t)strtoul(v, NULL, 10)); break;
            case K_BOOL: p.putBool(line, v[0] == '1'); break;
            }
            cnt++;
        }
    }
    p.end();
    fclose(f);
    snprintf(msg, n, "%d Einstellungen wiederhergestellt – starte neu …", cnt);
    return cnt > 0;
}

/* ---------------------------------------------------------------- Datenbank */

#if defined(N8_SQLITE) && N8_SQLITE
static sqlite3 *db;

static void db_open(void) {
    if (db || !present) return;
    mkdir(DIR_N8, 0775);
    sqlite3_initialize();
    if (sqlite3_open(F_DB, &db) != SQLITE_OK) {
        Serial.printf("Datenbank: lässt sich nicht öffnen (%s)\n", db ? sqlite3_errmsg(db) : "?");
        if (db) sqlite3_close(db);
        db = NULL;
        return;
    }
    const char *sql =
        "CREATE TABLE IF NOT EXISTS stationen("
        " rufzeichen TEXT PRIMARY KEY, info TEXT, farbe INTEGER,"
        " erste INTEGER, letzte INTEGER, durchgaenge INTEGER DEFAULT 0, sekunden INTEGER DEFAULT 0);"
        "CREATE TABLE IF NOT EXISTS durchgaenge("
        " id INTEGER PRIMARY KEY, zeit INTEGER, rufzeichen TEXT, raum TEXT, dauer_ms INTEGER, eigen INTEGER);"
        "CREATE INDEX IF NOT EXISTS durchgaenge_zeit ON durchgaenge(zeit);";
    char *err = NULL;
    if (sqlite3_exec(db, sql, NULL, NULL, &err) != SQLITE_OK) {
        Serial.printf("Datenbank: %s\n", err ? err : "?");
        sqlite3_free(err);
    }
    Serial.println("Datenbank: geöffnet");
}

static void db_close(void) {
    if (db) sqlite3_close(db);
    db = NULL;
}

static long db_count(const char *sql) {
    if (!db) return -1;
    sqlite3_stmt *st;
    long v = -1;
    if (sqlite3_prepare_v2(db, sql, -1, &st, NULL) == SQLITE_OK) {
        if (sqlite3_step(st) == SQLITE_ROW) v = (long)sqlite3_column_int64(st, 0);
        sqlite3_finalize(st);
    }
    return v;
}

/* Farbe des Avatars aus dem Rufzeichen, damit eine Station immer gleich aussieht */
static uint32_t avatar_color(const char *call) {
    static const uint32_t pal[] = {0x4F8BFF, 0x22C55E, 0xF59E0B, 0xEF4444, 0xA855F7, 0x14B8A6, 0xEC4899, 0x84CC16};
    uint32_t h = 5381;
    for (; *call; call++) h = h * 33 + (uint8_t)*call;
    return pal[h % (sizeof pal / sizeof pal[0])];
}

void sd_log_pass(const char *call, const char *info, const char *room, uint32_t ms, bool own) {
    if (!db || !call || !call[0] || ms < 500) return;
    time_t now = time(NULL);
    long long t = now > 1600000000 ? (long long)now : 0;
    sqlite3_stmt *st;
    if (sqlite3_prepare_v2(db, "INSERT INTO durchgaenge(zeit, rufzeichen, raum, dauer_ms, eigen) VALUES(?,?,?,?,?)", -1,
                           &st, NULL) == SQLITE_OK) {
        sqlite3_bind_int64(st, 1, t);
        sqlite3_bind_text(st, 2, call, -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(st, 3, room ? room : "", -1, SQLITE_TRANSIENT);
        sqlite3_bind_int(st, 4, (int)ms);
        sqlite3_bind_int(st, 5, own ? 1 : 0);
        sqlite3_step(st);
        sqlite3_finalize(st);
    }
    if (sqlite3_prepare_v2(db,
                           "INSERT INTO stationen(rufzeichen, info, farbe, erste, letzte, durchgaenge, sekunden)"
                           " VALUES(?1, ?2, ?3, ?4, ?4, 1, ?5)"
                           " ON CONFLICT(rufzeichen) DO UPDATE SET info = CASE WHEN ?2 <> '' THEN ?2 ELSE info END,"
                           " letzte = ?4, durchgaenge = durchgaenge + 1, sekunden = sekunden + ?5",
                           -1, &st, NULL) == SQLITE_OK) {
        sqlite3_bind_text(st, 1, call, -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(st, 2, info ? info : "", -1, SQLITE_TRANSIENT);
        sqlite3_bind_int(st, 3, (int)avatar_color(call));
        sqlite3_bind_int64(st, 4, t);
        sqlite3_bind_int(st, 5, (int)(ms / 1000));
        sqlite3_step(st);
        sqlite3_finalize(st);
    }
}
#else
static void db_open(void) {}
static void db_close(void) {}
void sd_log_pass(const char *, const char *, const char *, uint32_t, bool) {}
#endif

/* ---------------------------------------------------------------- Karte */

bool sd_start(void) {
    if (!present) present = board_sd_mount();
    if (present) db_open();
    return present;
}

bool sd_present(void) { return present; }

bool sd_rescan(void) {
    db_close();
    board_sd_unmount();
    present = false;
    return sd_start();
}

static void fmt_size(char *b, size_t n, uint64_t v) {
    if (v >= 1000000000ULL) snprintf(b, n, "%.1f GB", v / 1e9);
    else snprintf(b, n, "%.0f MB", v / 1e6);
    for (char *p = b; *p; p++)
        if (*p == '.') *p = ',';
}

void sd_info(char *out, size_t n) {
    uint64_t total = 0, used = 0;
    const char *type = "SD";
    if (!present || !board_sd_size(&total, &used, &type)) {
        snprintf(out, n, "Keine SD-Karte gefunden. Karte einstecken und „Neu einlesen“ antippen.");
        return;
    }
    char t[16], u[16];
    fmt_size(t, sizeof t, total);
    fmt_size(u, sizeof u, used);
    int len = snprintf(out, n, "%s-Karte · %s, davon %s belegt", type, t, u);
#if defined(N8_SQLITE) && N8_SQLITE
    if (db) {
        time_t now = time(NULL);
        long today = -1;
        if (now > 1600000000) {
            struct tm tm;
            localtime_r(&now, &tm);
            tm.tm_hour = tm.tm_min = tm.tm_sec = 0;
            char q[96];
            snprintf(q, sizeof q, "SELECT COUNT(*) FROM durchgaenge WHERE zeit >= %ld", (long)mktime(&tm));
            today = db_count(q);
        }
        long passes = db_count("SELECT COUNT(*) FROM durchgaenge");
        long st = db_count("SELECT COUNT(*) FROM stationen");
        if (today >= 0)
            len += snprintf(out + len, n - len, "\nDatenbank: %ld Durchgänge (heute %ld), %ld Stationen", passes, today, st);
        else
            len += snprintf(out + len, n - len, "\nDatenbank: %ld Durchgänge, %ld Stationen", passes, st);
    } else {
        len += snprintf(out + len, n - len, "\nDatenbank: nicht geöffnet");
    }
#else
    len += snprintf(out + len, n - len, "\nDatenbank: an diesem Gerät nicht (zu wenig Speicher)");
#endif
    struct stat sb;
    if (stat(F_BACKUP, &sb) == 0) {
        char ts[24] = "";
        if (sb.st_mtime > 1600000000) {
            struct tm tm;
            localtime_r(&sb.st_mtime, &tm);
            strftime(ts, sizeof ts, " vom %d.%m. %H:%M", &tm);
        }
        snprintf(out + len, n - len, "\nSicherung vorhanden%s", ts);
    } else {
        snprintf(out + len, n - len, "\nNoch keine Sicherung auf der Karte");
    }
}

bool sd_format(char *msg, size_t n) {
    if (!present && !sd_start()) {
        snprintf(msg, n, "Keine SD-Karte");
        return false;
    }
    db_close();
    bool ok = board_sd_format();
    present = ok || board_sd_mount();
    if (present) db_open();
    snprintf(msg, n, ok ? "SD-Karte formatiert" : "Formatieren fehlgeschlagen");
    return ok;
}

/* ---------------------------------------------------------------- WAV für die Fehlersuche */

static void put32(FILE *f, uint32_t v) { fwrite(&v, 4, 1, f); }
static void put16(FILE *f, uint16_t v) { fwrite(&v, 2, 1, f); }

bool sd_write_wav(const char *name, const int16_t *data, int frames, int channels, int rate) {
    if (!present || !data || frames <= 0) return false;
    mkdir(DIR_N8, 0775);
    char path[96];
    snprintf(path, sizeof path, DIR_N8 "/%s", name);
    FILE *f = fopen(path, "wb");
    if (!f) return false;
    uint32_t bytes = (uint32_t)frames * channels * 2;
    fwrite("RIFF", 1, 4, f);
    put32(f, 36 + bytes);
    fwrite("WAVEfmt ", 1, 8, f);
    put32(f, 16);
    put16(f, 1);
    put16(f, (uint16_t)channels);
    put32(f, (uint32_t)rate);
    put32(f, (uint32_t)rate * channels * 2);
    put16(f, (uint16_t)(channels * 2));
    put16(f, 16);
    fwrite("data", 1, 4, f);
    put32(f, bytes);
    size_t w = fwrite(data, 1, bytes, f);
    fclose(f);
    Serial.printf("SD: %s geschrieben (%u Bytes)\n", path, (unsigned)w);
    return w == bytes;
}
