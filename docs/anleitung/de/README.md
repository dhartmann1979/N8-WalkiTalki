# Anleitung

> Stand **Schritt 1**: Die Oberfläche läuft mit Demo-Daten. Sprecher, Pegel und Chat-Nachrichten sind
> Beispiele, damit man Aussehen und Bedienung ausprobieren kann. Die echte FRN-Verbindung folgt in Schritt 2.

## 1. Firmware aufspielen (T-Deck / T-Deck Plus)

### Fertiges Image

1. Auf GitHub den Reiter **Actions** öffnen, den neuesten Lauf **Build** wählen und unten bei *Artifacts*
   `firmware-tdeck-plus` (bzw. `firmware-tdeck`) laden und entpacken.
2. T-Deck per USB-C anschließen. Falls es nicht erkannt wird: Trackball gedrückt halten, kurz den
   Reset-Knopf drücken, Trackball loslassen (Download-Modus).
3. Im Browser (Chrome/Edge) den [ESP Web Flasher](https://espressif.github.io/esptool-js/) öffnen,
   *Connect*, Datei `n8-walkitalki-tdeck-plus.bin` an Adresse **0x0** eintragen, *Program*.

### Selbst bauen

```bash
pip install platformio
pio run -e tdeck-plus -t upload
pio device monitor        # Ausgabe ansehen
```

## 2. Bedienung

<p align="center"><img src="../../screenshots/tdeck-funk.png" alt="Funk-Ansicht T-Deck"> <img src="../../screenshots/tdeck-senden.png" alt="Senden"></p>

### Kopfzeile

| Knopf | Seite |
|---|---|
| Sendemast | **Funk** – das Funkgerät mit PTT |
| Sprechblasen | **Chat** – nur sichtbar mit Tastatur oder wenn eingeschaltet; die rote Zahl zeigt ungelesene Nachrichten |
| Personen | **Stationen** im Raum |
| Zahnrad | **Einstellungen** |
| Ein/Aus (rot) | Display aus- und wieder einschalten |

Darunter die **Statusleiste**: Verbindung zum FRN-Server und der aktuelle Raum.

### Funkgerät

- **LED-Leiste**: RX (blau) leuchtet bei Empfang, TX (magenta) beim Senden, NET bei bestehender Verbindung, BT bei Bluetooth.
- Rechts die **Uhr**. Bis zur Zeit aus dem Netz (Schritt 2) zeigt sie die Laufzeit seit dem Einschalten.
- **Raum**, Zahl der **Stationen** (ST) und **Akku**.
- **Display**: Pfeil nach unten = Empfang, nach oben = Senden, dazu Rufzeichen, Laufzeit des Durchgangs,
  Name und Ort und der **Pegel** als LED-Kette (grün, gelb, rot). Spricht niemand, steht dort *BEREIT* und
  wer zuletzt gesprochen hat.

### Senden (PTT)

- **Touch**: PTT-Taste gedrückt halten, loslassen beendet das Senden.
- **Trackball** (T-Deck): Ist die PTT-Taste ausgewählt (Rahmen), Trackball **drücken und halten**.
  Auf der Funk-Seite ist sie immer vorausgewählt.
- **Betriebsart** am grünen Chip über der Taste antippen, wechselt der Reihe nach:
  - **QRV** – hören und senden
  - **QRL** – nur hören, PTT gesperrt
  - **QRT** – stumm

<p align="center"><img src="../../screenshots/tdeck-qrl.png" alt="Betriebsart QRL"></p>

### Mit Trackball und Tastatur bedienen

- Trackball **rollen** wählt den nächsten oder vorigen Knopf (Rahmen in der Akzentfarbe).
- Trackball **drücken** löst ihn aus.
- In Textfeldern schreibt die **Tastatur**, **Enter** sendet.

### Chat

<p align="center"><img src="../../screenshots/tdeck-chat.png" alt="Chat"></p>

Der Chat erscheint nur, wenn eine **Tastatur** gefunden wird. Das T-Deck prüft alle zwei Sekunden, ob sie
noch da ist, und blendet den Chat entsprechend ein oder aus. In den Einstellungen lässt sich das ändern:

| Chat | Verhalten |
|---|---|
| Automatisch | sichtbar, wenn eine Tastatur da ist (Standard) |
| Immer an | immer sichtbar, z. B. mit Bildschirmtastatur in einem späteren Schritt |
| Aus | nie sichtbar |

Auf der Chat-Seite ist das Eingabefeld gleich ausgewählt: einfach tippen und **Enter** drücken.

### Stationen

<p align="center"><img src="../../screenshots/tdeck-stationen.png" alt="Stationen"></p>

Rufzeichen, Name und Ort. Rechts: Lautsprecher = spricht gerade, grün = da, gelb = abwesend, rot = stumm geschaltet.

### Einstellungen

<p align="center"><img src="../../screenshots/tdeck-einstellungen.png" alt="Einstellungen"></p>

- **Farbprofil**: N8 Night, Ocean, Aurora, Ember, Violet, Graphite, Daylight – wie in den N8-Portalen.
- **Funkgerät**: Design von Gehäuse und Display, wie im N8-Client.
- **Chat**: siehe oben.
- **Helligkeit** des Displays.

Alles wird im Gerät gespeichert und gilt auch nach dem Neustart.

<p align="center"><img src="../../screenshots/designs.png" alt="Alle Funkgerät-Designs"></p>

## 3. Andere Displaygrößen

Die Oberfläche richtet sich nach dem Display. Die Bilder stammen aus dem Simulator; die Geräte selbst kommen in Schritt 3.

| Hochkant 240×320 (CYD 2,8") | Hochkant 320×480 (CYD 3,5") | Quer 480×320 |
|---|---|---|
| <img src="../../screenshots/cyd-240x320.png" width="200"> | <img src="../../screenshots/cyd-320x480.png" width="200"> | <img src="../../screenshots/cyd-480x320.png" width="300"> |

| Sehr flach 320×170 (T-Embed) | E-Paper 240×320 (T-Deck Pro) |
|---|---|
| <img src="../../screenshots/tembed-320x170.png" width="300"> | <img src="../../screenshots/tdeckpro-epaper.png" width="200"> |

Beim T-Embed ist der Drehknopf die PTT-Taste, deshalb entfällt dort die große PTT-Taste auf dem Display.

## 4. Simulator

Der Simulator baut die Oberfläche auf dem PC und speichert Bildschirmfotos für alle Geräte und Designs.
So lassen sich Änderungen ohne Hardware prüfen. Gebraucht werden CMake, ein C-Compiler und libpng.

```bash
cmake -S sim -B build/sim && cmake --build build/sim -j
build/sim/n8sim docs/screenshots
```

LVGL wird beim ersten Bauen automatisch geladen.

## 5. Wenn etwas nicht stimmt

| Problem | Lösung |
|---|---|
| Bild steht auf dem Kopf oder ist gespiegelt | In `platformio.ini` bei `build_flags` z. B. `-DTDECK_MIRROR_X=0` oder `-DTDECK_MIRROR_Y=1` ergänzen |
| Farben sind invertiert (Negativ) | `-DTDECK_INVERT=0` ergänzen |
| Touch trifft daneben | Bitte melden – die Drehung des Touch steht in `src/board/board_tdeck.cpp` in `touch_read()` |
| Chat erscheint nicht | Tastatur steckt nicht richtig oder startet zu langsam; in den Einstellungen *Chat: Immer an* wählen |
| Display bleibt dunkel | Einmal den Ein/Aus-Knopf oben rechts antippen (schaltet das Display um), Helligkeit prüfen |

## 6. Für Entwickler

- Neues Gerät: `src/board/board_<gerät>.cpp` anlegen (Vorlage: `board_tdeck.cpp`), die Funktionen aus
  `src/board/board.h` umsetzen und in `platformio.ini` eine Umgebung mit `-DBOARD_<GERÄT>` anlegen.
- Schriften neu erzeugen: `tools/make_fonts.sh` (braucht Node.js), Logo: `tools/make_images.py` (braucht Pillow).
- Neue Bildschirmfotos: Simulator laufen lassen (oben), die Szenen stehen in `sim/main.c`.
