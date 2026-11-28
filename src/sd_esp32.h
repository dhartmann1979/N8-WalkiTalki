// SD-Karte: Karte erkennen, Einstellungen sichern und wiederherstellen, und – auf Geräten mit
// PSRAM – eine SQLite-Datenbank mit Stationen (für Avatare) und Durchgängen (für die Statistik).
// Alles liegt im Ordner /sd/n8-walkitalki.
#pragma once

#include <stddef.h>
#include <stdint.h>

/* Karte suchen und einhängen, Datenbank öffnen; true = Karte da */
bool sd_start(void);
bool sd_present(void);
/* Karte neu einhängen (gewechselt oder entnommen) */
bool sd_rescan(void);
/* Text für die Einstellungen (Karte, Platz, Datenbank, letzte Sicherung) */
void sd_info(char *out, size_t n);
/* Einstellungen als Textdatei sichern bzw. zurückholen; Meldung für die Oberfläche in msg */
bool sd_backup(char *msg, size_t n);
bool sd_restore(char *msg, size_t n);
bool sd_format(char *msg, size_t n);
/* Einen Durchgang festhalten (Empfang oder eigenes Senden) */
void sd_log_pass(const char *call, const char *info, const char *room, uint32_t ms, bool own);
/* Aufnahme als WAV in /sd/n8-walkitalki/<name> schreiben (16 Bit, channels 1 oder 2) */
bool sd_write_wav(const char *name, const int16_t *data, int frames, int channels, int rate);
