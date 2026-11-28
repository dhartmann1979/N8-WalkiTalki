# Änderungen

## 0.2.0 – Schritt 2: FRN-Verbindung und Sprache

- WLAN einrichten mit Netzsuche; Uhrzeit per NTP (MEZ/MESZ).
- FRN-Konto in den Einstellungen; Anmeldung, Räume, Stationen, Chat und Sprache wie im N8-Client.
- Raum wechseln über die Raum-Zeile der Funk-Seite.
- Wiederverbinden mit wachsender Wartezeit (3 s bis 1 min), Wechsel auf den Ersatz-Server; bei falschen Zugangsdaten kein Dauerversuch.
- GSM 06.10 (libgsm 1.0.16, WAV49-Paketformat von FRN), geprüft gegen die Referenzdaten des N8-Client.
- T-Deck: Lautsprecher (MAX98357) und Mikrofon (ES7210), 8 kHz, 0,3 s Vorlauf beim Empfang; echter Pegel beim Senden und Empfangen.
- Bildschirmtastatur auf Touch-Geräten ohne Tastatur.
- Tests für GSM und FRN-Protokoll (`n8test`).
- Ohne FRN-Konto laufen weiter die Demo-Daten.

## 0.1.0 – Schritt 1: Oberfläche

- PlatformIO-Projekt mit LVGL 9.2 für LilyGO T-Deck und T-Deck Plus.
- Geräte-Schicht (`src/board/`): Display per DMA, GT911-Touch, I2C-Tastatur mit Erkennung, Trackball, Akku, Helligkeit.
- Oberfläche wie der N8-Client: Kopfzeile, Statusleiste, Funkgerät mit LED-Leiste, Display, Pegel und PTT-Taste.
- 7 Farbprofile und 7 Funkgerät-Designs aus dem N8-Client.
- Layout passt sich an: hochkant, quer und sehr flach (240×320 bis 480×320, 320×170).
- Chat erscheint nur mit Tastatur oder wenn eingeschaltet; Stationsliste; Einstellungen (werden gespeichert).
- PTT per Touch oder Trackball (halten); Betriebsart QRV / QRL / QRT.
- Demo-Daten, bis die FRN-Verbindung in Schritt 2 kommt.
- PC-Simulator für Bildschirmfotos; GitHub baut Firmware und Bilder bei jedem Push.
