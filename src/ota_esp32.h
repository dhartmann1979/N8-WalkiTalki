// Autoupdate über GitHub-Releases: fragt die neueste Version ab und spielt bei Bedarf nur das
// Programm (…-ota.bin) in die zweite App-Partition. Einstellungen (WLAN, FRN-Konto) bleiben erhalten.
#pragma once

#include <stdbool.h>

/* Das CI schreibt Version und Image-Namen nach include/n8_version.h (nicht im Repository) */
#if __has_include("n8_version.h")
#include "n8_version.h"
#endif

#ifndef N8_VERSION
#define N8_VERSION "dev"
#endif

/* Gleich beim Start aufrufen: reserviert den Speicher für den Update-Task */
void ota_init(void);
/* Prüfen (und bei install auch laden und neu starten). Läuft in einem eigenen Task. */
void ota_start(bool install);
bool ota_busy(void);
/* Stand für die Oberfläche; changed = seit dem letzten Aufruf geändert */
const char *ota_status(bool *changed, bool *is_error);
/* a > b für Versionen wie „v0.4.1“ oder „v0.4.1-test3“ (Vorabversion zählt wie die Version selbst) */
bool ota_newer(const char *a, const char *b);
