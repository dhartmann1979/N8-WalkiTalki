# Änderungen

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
