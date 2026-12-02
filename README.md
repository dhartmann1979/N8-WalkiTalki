<p align="center">
  <img src="assets/brand/n8-client-256.png" width="120" alt="N8 Logo">
</p>

<h1 align="center">N8-WalkiTalki</h1>
<p align="center"><b>FreeRadioNetwork (FRN) als Handfunkgerät – auf ESP32-Geräten wie T-Deck, CYD und T-Embed.</b><br>
Im Aussehen des <a href="https://github.com/dhartmann1979/N8-Client">N8-Client</a>.</p>

<p align="center">
  <a href="docs/handbuch/de/Handbuch.md">📖 Handbuch</a> ·
  <a href="docs/anleitung/de/README.md">📘 Anleitung</a> ·
  <a href="docs/galerie/README.md">🖼️ Galerie</a> ·
  <a href="docs/plan.md">🗺️ Plan</a> ·
  <a href="CHANGELOG.md">📝 Änderungen</a> ·
  <a href="IMPRESSUM.md">⚖️ Impressum</a>
</p>

<p align="center"><a href="docs/galerie/README.md"><img src="docs/galerie/tdeck-foto.gif" height="300" alt="N8-WalkiTalki auf dem T-Deck"> <img src="docs/galerie/cyd-foto.gif" height="300" alt="N8-WalkiTalki auf dem CYD"> <img src="docs/galerie/tembed-foto.gif" height="300" alt="N8-WalkiTalki auf dem T-Embed CC1101"></a></p>

<p align="center"><img src="docs/screenshots/geraete.png" alt="Funk-Ansicht auf T-Deck, CYD 2,8&quot;, T-Embed, CYD 3,5&quot; und T-Deck Pro"></p>

> **Stand: alle 4 Schritte fertig.** Firmware für T-Deck, T-Deck Plus, T-Deck Pro, T-Embed und CYD 2,8"/3,5":
> WLAN, FRN-Anmeldung, Sprache und Chat. Alles Wichtige steht im [Handbuch](docs/handbuch/de/Handbuch.md)
> – auch als [PDF](docs/pdf/N8-WalkiTalki-Handbuch.pdf). Fertige Images und PDFs gibt es unter
> [Releases](https://github.com/dhartmann1979/N8-WalkiTalki/releases).

## Was es kann

| | |
|---|---|
| 📻 **Funk-Ansicht wie im N8-Client** | LED-Leiste (RX blau, TX magenta, NET, BT), Uhr, Raum, Stationszahl, Akku, Display mit Sprecher, Laufzeit und Pegel als LED-Kette |
| 🎙️ **PTT** | Große PTT-Taste auf dem Touchscreen; am T-Deck zusätzlich **Trackball drücken und halten**. Betriebsart **QRV / QRL (nur hören) / QRT (stumm)** am Chip über der Taste |
| 📐 **Passt sich dem Display an** | Hochkant (240×320, 320×480), quer (320×240, 480×320) und sehr flach (320×170). Schriften und Abstände wachsen mit dem Display |
| 📡 **FRN** | WLAN-Einrichtung mit Netzsuche, FRN-Konto, Anmeldung, Räume wechseln, Stationen, Chat, Sprache mit GSM 06.10 – wie im N8-Client. Uhrzeit per NTP |
| 🔊 **Ton** | Lautsprecher und eingebautes Mikrofon (T-Deck, T-Embed, T-Deck Pro); CYD mit Lautsprecher und optionalem INMP441-Mikrofon. Echter Pegel im Display |
| 💬 **Chat nur mit Tastatur** | Der Chat erscheint, wenn eine Tastatur gefunden wird (T-Deck) – oder wenn er in den Einstellungen eingeschaltet ist. Steckt man die Tastatur ab, verschwindet er wieder |
| 👥 **Stationen** | Liste mit Rufzeichen, Name, Ort; wer spricht, ist markiert |
| 🎨 **Farbprofile und Designs** | Die 7 Farbprofile der N8-Portale und die 7 Funkgerät-Designs des N8-Client (N8 Nacht, Bernstein-LCD, Grün-LCD, OLED Schwarz, Feldfunk Oliv, Arktis Weiß, Röhre & Holz) |
| ⚡ **Flüssig** | LVGL 9 mit Bildwiederholung alle 16 ms (Ziel 60 fps). Neu gezeichnet wird nur, was sich ändert; am T-Deck läuft die Übertragung per DMA mit zwei Puffern |

<p align="center"><img src="docs/screenshots/designs.png" alt="Funkgerät-Designs"></p>

## Geräte

| Gerät | Display | Bedienung | Image |
|---|---|---|---|
| LilyGO **T-Deck Plus** | 320×240 | Touch, Tastatur, Trackball | `tdeck-plus` |
| LilyGO **T-Deck** | 320×240 | Touch, Tastatur, Trackball | `tdeck` |
| LilyGO **T-Deck Pro** | E-Paper 240×320 | Touch, Tastatur, Seitentaste | `tdeck-pro` |
| LilyGO **T-Embed** / **T-Embed CC1101** | 320×170 | Drehknopf (halten = PTT), LED-Ring; CC1101 auch Seitentaste | `tembed` (beide) |
| **CYD 2,8"** ESP32-2432S028R | 240×320 | resistiver Touch | `cyd28`, `cyd28-mic` |
| **CYD 3,5"** ESP32-3248S035C | 320×480 | kapazitiver Touch | `cyd35` |

Noch nicht an echter Hardware geprüft – Rückmeldungen bitte als Issue.

## Selbst bauen

**Firmware** mit [PlatformIO](https://platformio.org):

```bash
pio run -e tdeck-plus            # bauen
pio run -e tdeck-plus -t upload  # flashen (T-Deck per USB-C)
```

Fertige Images gibt es unter [Releases](https://github.com/dhartmann1979/N8-WalkiTalki/releases);
die neuesten Zwischenstände baut GitHub bei jedem Push (Reiter *Actions* → *Build* → *Artifacts*).
`n8-walkitalki-<gerät>.bin` wird ab Adresse `0x0` geflasht, z. B. mit dem
[ESP Web Flasher](https://espressif.github.io/esptool-js/).

**Simulator** (Bildschirmfotos ohne Hardware, Linux/macOS):

```bash
cmake -S sim -B build/sim && cmake --build build/sim -j
build/sim/n8sim docs/screenshots
build/sim/n8test test/fixtures   # Tests
```

Mehr dazu in der [Anleitung](docs/anleitung/de/README.md).

## Aufbau

```
src/
  main.cpp            Start, Einstellungen, Hauptschleife
  board/              Geräte-Schicht: je Gerät eine Datei (Display, Touch, Tastatur, Tasten, Akku, LEDs)
  board/audio_*.cpp   Ton je Gerät, gemeinsamer Teil in audio_common.cpp
  board/lcd_spi.cpp   Treiber für SPI-Displays (ILI9341, ST7789, ST7796)
  ui/                 Oberfläche (LVGL): Farbprofile, Designs, Layout, Seiten
  ui/fonts/           Schriften (IBM Plex Sans, JetBrains Mono, DSEG7, Font Awesome) – erzeugt
  app/app.c           Bindeglied zwischen FRN, Ton und Oberfläche
  app/demo.c          Demo-Daten, solange kein FRN-Konto eingetragen ist
  frn/                FRN-Protokoll und GSM-Codec (ohne Plattform-Code)
  net_esp32.cpp       WLAN, Uhrzeit, TCP-Verbindung
lib/gsm/              libgsm 1.0.16
test/                 Tests für GSM und FRN
sim/                  PC-Simulator für Bildschirmfotos
include/lv_conf.h     LVGL-Einstellungen
tools/                Skripte für Schriften und Bilder
```

## Lizenz

GNU GPL v3 wie der N8-Client (siehe [LICENSE](LICENSE)). Fremde Bestandteile: [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).
