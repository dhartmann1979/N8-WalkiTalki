# Plan

Vorlage ist der [N8-Client](https://github.com/dhartmann1979/N8-Client): gleiche Optik, gleiches FRN-Protokoll,
aber als Firmware für ESP32-Geräte. Jeder fertige Schritt kommt mit Code, Doku, Anleitung und Bildschirmfotos ins Repo.

## Vorgaben

- Optik wie der N8-Client (Farbprofile, Funkgerät-Designs, Funk-Ansicht).
- Der Chat erscheint nur, wenn eine Tastatur gefunden wird oder er in den Einstellungen eingeschaltet ist.
- Die Oberfläche passt sich dynamisch der Displaygröße an.
- Möglichst flüssig, Ziel um 60 fps.

## Schritte

| # | Schritt | Stand |
|---|---|---|
| 1 | **Grundgerüst und Oberfläche**: PlatformIO-Projekt, Geräte-Schicht, Funk-Ansicht in LVGL mit dynamischem Layout, Chat nur mit Tastatur, Stationen, Einstellungen, PC-Simulator mit Bildschirmfotos. Erstes Gerät: T-Deck Plus | ✅ fertig (mit Demo-Daten) |
| 2 | **FRN-Verbindung und Sprache**: WLAN-Einrichtung, FRN-Konto, Anmeldung, Räume, Stationen, Chat; GSM 06.10 aus dem N8-Client nach C portiert und gegen dieselben Referenzdaten geprüft; Ton über Mikrofon und Lautsprecher des T-Deck Plus; Uhrzeit per NTP | ✅ fertig (Ton noch nicht an echter Hardware geprüft) |
| 3 | **Weitere Geräte**: T-Deck, T-Deck Pro (E-Paper), CYD 2,8"/3,5", T-Embed – je eine Datei in `src/board/` | ✅ fertig (noch nicht an echter Hardware geprüft) |
| 4 | **Handbuch**: vollständiges Handbuch mit Bildern je Gerät, Einrichtung, Flashen, Bedienung | ✅ fertig: [Handbuch](handbuch/de/Handbuch.md), PDF bei jedem Build |

## Zur Bildrate

Die Displays hängen am SPI-Bus. Ein komplett neues Bild (320×240, 16 Bit) dauert bei 40 MHz rund 31 ms,
das sind gut 30 fps. Im Betrieb ändern sich aber nur kleine Bereiche (Pegel, LEDs, Laufzeit). LVGL zeichnet nur
diese neu, die Übertragung läuft per DMA, während schon der nächste Teil gezeichnet wird. So wirken Pegel und
Anzeigen flüssig wie 60 fps. Beim E-Paper des T-Deck Pro gilt das nicht – dort wird seltener aktualisiert.
