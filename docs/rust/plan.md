# Umbau auf Rust – Plan

Stand: 2026-12-06 (Oberfläche: komplett Rust, Slint läuft in der Firmware) · Zweig `claude/project-thread-fl5cxm`

Ziel: Die Firmware von N8-WalkiTalki läuft in Rust statt in C/C++ mit Arduino. Geräte, Optik, Bedienung,
Einstellungen und das automatische Update bleiben gleich. Wer schon eine C-Firmware hat, bekommt die
Rust-Firmware ganz normal per Update und behält WLAN, FRN-Konto und alle Einstellungen.

## Bestand (C/C++, Version 0.4.15)

| Teil | Dateien | Zeilen (ohne Schriften) | Abhängig von |
|---|---|---|---|
| FRN-Protokoll | `src/frn/frn_client.c` | ~570 | nichts (reines C, Tests auf dem PC) |
| GSM 06.10 (WAV49) | `lib/gsm`, `src/frn/frn_gsm.c` | ~3 500 | nichts |
| Programmlogik | `src/app/app.c`, `src/main.cpp` | ~1 350 | Arduino, LVGL |
| Oberfläche | `src/ui/*.c` | ~3 400 + Schriften/Bilder | LVGL 9.2 |
| Geräte-Schicht | `src/board/*.cpp` | ~2 900 | Arduino, esp_lcd, I2S, GxEPD2 |
| WLAN, NTP, Update, SD | `src/*_esp32.cpp` | ~900 | Arduino, HTTPUpdate, SQLite |

Die Schichten sind schon sauber getrennt (Protokoll ohne Netzwerk-Code, Geräte-Schicht hinter `board.h`).
Das macht einen schrittweisen Umbau möglich.

## Grundentscheidungen (Vorschlag)

1. **Rust mit `std` auf ESP-IDF** (`esp-idf-svc`, `esp-idf-hal`) statt `no_std`/`esp-hal`.
   WLAN, HTTPS mit Zertifikatsprüfung, NVS, FAT auf SD, OTA und FreeRTOS-Tasks gibt es dort fertig und erprobt.
   Arduino fällt weg.
2. **Schrittweise statt alles auf einmal.** Jeder Schritt ergibt eine lauffähige Firmware, die per Update
   verteilt werden kann. Bis die Rust-Firmware alles kann, bleiben die Releases bei der C-Firmware.
3. **Oberfläche komplett in Rust** (Entscheidung Daniel, 2026-12-06) mit [Slint](https://slint.dev)
   (Software-Renderer, zeichnet nur geänderte Bereiche, Zeile für Zeile, daher auch auf dem CYD ohne PSRAM).
   Slint ist unter GPLv3 nutzbar, passt also zur Lizenz des Projekts. Optik, Farbprofile, Funkgerät-Designs,
   Schriften und Symbole werden aus `src/ui` nachgebaut, das dynamische Layout (quer, hochkant, Streifen)
   bleibt. Die Slint-Oberfläche liegt in `crates/n8-ui` und läuft gleich im PC-Simulator (`n8-sim`,
   Bildschirmfotos in `docs/rust/screenshots`) und auf dem Gerät. Die übergangsweise LVGL-Komponente ist
   seit R2c wieder raus.
4. **Gleiche Partitionstabellen und NVS-Schlüssel** wie die Arduino-Firmware (`default_16MB.csv`,
   `min_spiffs.csv`), damit das Update von C auf Rust die Einstellungen behält.
5. **Gleiche Release-Dateien**: `n8-walkitalki-<gerät>.bin` (ab 0x0) und `n8-walkitalki-<gerät>-ota.bin`.

## Schritte

| # | Schritt | Bauen/Testen |
|---|---|---|
| R1 | **Kern-Crate `n8-core`** (`no_std` + `alloc`): FRN-Protokoll und GSM 06.10 in Rust, gegen dieselben Testfälle und Referenzdaten wie heute (`test/fixtures`) | lokal und in CI (`cargo test`) |
| R2 | **Firmware-Gerüst** (`firmware/`, ESP-IDF + Rust): Start, NVS, T-Deck/T-Deck Plus Display, Tastatur, Trackball, Touch; übergangsweise LVGL-Oberfläche. CI baut für ESP32-S3 | ✅ CI baut |
| R2b | **Oberfläche in Rust (Slint)**: Funk-Ansicht, Kopfzeile, Stationen, Chat, Raumwahl, DTMF, Einstellungen (alle Seiten, Suche), Bildschirmtastatur, Farbprofile, Designs, Layouts; PC-Simulator mit Bildschirmfotos | ✅ Simulator + CI |
| R2c | **Slint in der Firmware**: Display Zeile für Zeile per DMA (nur Geänderte Bereiche), Touch, Tastatur, Trackball (blättern, Seiten wechseln, Klick = PTT), Einstellungen wirken sofort und landen im NVS, Drehung | ✅ CI baut (Abbild 6,4 MB, App-Bereich zu 97 % voll – wird in R3 verkleinert), wartet auf Test am T-Deck |
| R3 | **FRN + Ton auf dem T-Deck**: Verbindung, Empfang, Senden, ES7210/I2S | CI + Daniels T-Deck |
| R4 | **Update, SD, Einstellungen**: OTA über GitHub-Releases (HTTPS, eingebaute Wurzelzertifikate), SD-Sicherung, Datenbank | CI + T-Deck |
| R5 | **Weitere Geräte**: T-Deck Pro (E-Paper), T-Embed (alt/CC1101), CYD 2,8"/3,5" (ESP32 klassisch, Xtensa) | CI |
| R6 | **Umstellung**: Rust-Firmware wird die Release-Firmware, C-Code wandert in `legacy/`, Changelog, Doku, Anleitung, Handbuch, PDFs und Bildschirmfotos neu | Release |

LVGL und der C-Code fallen mit R6 ganz weg.

## Risiken

- **Speicher auf dem CYD** (ESP32 ohne PSRAM): Rust mit `std` braucht etwas mehr Flash/RAM als Arduino.
  Muss in R5 gemessen werden.
- **Bauen nur in GitHub Actions**: Die Xtensa-Werkzeuge (espup) und ESP-IDF lassen sich in der Cloud-Umgebung
  nicht laden. Der Kern (R1) wird lokal gebaut und getestet, die Firmware in CI.
- **Hardware-Tests**: Jeder Geräteschritt muss am echten Gerät geprüft werden (T-Deck bei Daniel).
