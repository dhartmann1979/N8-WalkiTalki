# Anleitung

> Stand **Schritt 2**: Das T-Deck / T-Deck Plus verbindet sich per WLAN mit dem FRN-Server, empfängt und sendet
> Sprache und Chat. Solange kein FRN-Konto eingetragen ist, zeigt es Demo-Daten zum Ausprobieren.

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

## 2. Einrichten

Beim ersten Start ist noch nichts eingetragen, das Gerät zeigt Demo-Daten. Zum Einrichten auf das
**Zahnrad** (Einstellungen) gehen.

### WLAN

<p align="center"><img src="../../screenshots/tdeck-wlan.png" alt="WLAN einrichten"></p>

1. **Suchen** antippen – nach ein paar Sekunden erscheinen die gefundenen Netze in der Liste darunter.
   Ein Netz auswählen trägt den Namen ein. Man kann ihn auch von Hand eintippen.
2. **WLAN-Passwort** eingeben.
3. Unten bei FRN-Konto **Speichern und verbinden** antippen (speichert WLAN und Konto zusammen).

Sobald das WLAN steht, holt das Gerät die **Uhrzeit** aus dem Netz (mitteleuropäische Zeit mit Sommerzeit).

### FRN-Konto

<p align="center"><img src="../../screenshots/tdeck-konto.png" alt="FRN-Konto"></p>

Die Angaben sind dieselben wie im N8-Client oder im FRN-Client für Windows:

| Feld | Inhalt |
|---|---|
| Server, Port | FRN-Server, z. B. `frn.die-n8schicht.de` und `10024` |
| E-Mail, Passwort | das FRN-Konto (das Passwort kommt per Mail vom Server-Betreiber) |
| Rufzeichen, Name, Ort, Land | so erscheint man bei den anderen |
| Band | z. B. `PMR`, `CB` oder die Frequenz |
| Raum | der Raum nach der Anmeldung, z. B. `Test` |

**Speichern und verbinden** speichert alles im Gerät und meldet sich neu an. In der Statusleiste steht dann
*FRN Verbunden*. Klappt es nicht, steht dort der Grund (z. B. *falsches Passwort*). Bei falschen Zugangsdaten
versucht es das Gerät nicht immer wieder, sondern wartet, bis sie geändert sind. Ist der Server nicht
erreichbar, versucht es es erneut – erst nach 3 Sekunden, dann immer seltener bis einmal pro Minute – und
wechselt dabei auch auf den Ersatz-Server, wenn der Server einen nennt.

### Bildschirmtastatur

<p align="center"><img src="../../screenshots/cyd-tastatur.png" alt="Bildschirmtastatur"></p>

Geräte mit Touch, aber ohne Tastatur zeigen beim Antippen eines Eingabefelds eine Tastatur auf dem
Bildschirm. Die Seite rückt dann nach oben, damit das Feld sichtbar bleibt. Haken = fertig.
Am T-Deck schreibt man mit der eingebauten Tastatur.

### Raum wechseln

<p align="center"><img src="../../screenshots/tdeck-raum.png" alt="Raum wählen"></p>

Auf der Funk-Seite die **Raum**-Zeile antippen (oder mit dem Trackball auswählen und drücken). Es erscheinen
die Räume des Servers, ein Tipp wechselt hinein. Der Raum wird gespeichert.

### Ton

- **Lautsprecher**: Empfang beginnt nach etwa 0,3 Sekunden Vorlauf, damit Schwankungen im WLAN nicht stottern.
- **Mikrofon**: eingebautes Mikrofon des T-Deck. Gesendet wird, solange PTT gedrückt ist. Der Pegel im
  Display zeigt, wie laut man ankommt – er sollte beim Sprechen im gelben Bereich liegen.
- Ton wird mit GSM 06.10 übertragen, wie bei FRN üblich (8 kHz).

## 3. Bedienung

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
- Rechts die **Uhr**. Bis die Zeit aus dem Netz da ist, zeigt sie die Laufzeit seit dem Einschalten.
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
| Immer an | immer sichtbar, auf Touch-Geräten mit der Bildschirmtastatur |
| Aus | nie sichtbar |

Auf der Chat-Seite ist das Eingabefeld gleich ausgewählt: einfach tippen und **Enter** drücken. Die Nachricht geht an alle im Raum.

### Stationen

<p align="center"><img src="../../screenshots/tdeck-stationen.png" alt="Stationen"></p>

Rufzeichen, Name und Ort. Rechts: Lautsprecher = spricht gerade, grün = da, gelb = abwesend, rot = stumm geschaltet.

### Einstellungen

<p align="center"><img src="../../screenshots/tdeck-einstellungen.png" alt="Einstellungen"></p>

- **Farbprofil**: N8 Night, Ocean, Aurora, Ember, Violet, Graphite, Daylight – wie in den N8-Portalen.
- **Funkgerät**: Design von Gehäuse und Display, wie im N8-Client.
- **Chat**: siehe oben.
- **Helligkeit** des Displays.
- **WLAN** und **FRN-Konto**: siehe *Einrichten*.

Alles wird im Gerät gespeichert und gilt auch nach dem Neustart.

<p align="center"><img src="../../screenshots/designs.png" alt="Alle Funkgerät-Designs"></p>

## 4. Andere Displaygrößen

Die Oberfläche richtet sich nach dem Display. Die Bilder stammen aus dem Simulator; die Geräte selbst kommen in Schritt 3.

| Hochkant 240×320 (CYD 2,8") | Hochkant 320×480 (CYD 3,5") | Quer 480×320 |
|---|---|---|
| <img src="../../screenshots/cyd-240x320.png" width="200"> | <img src="../../screenshots/cyd-320x480.png" width="200"> | <img src="../../screenshots/cyd-480x320.png" width="300"> |

| Sehr flach 320×170 (T-Embed) | E-Paper 240×320 (T-Deck Pro) | Einstellungen quer 480×320 |
|---|---|---|
| <img src="../../screenshots/tembed-320x170.png" width="300"> | <img src="../../screenshots/tdeckpro-epaper.png" width="200"> | <img src="../../screenshots/cyd-480x320-konto.png" width="300"> |

Beim T-Embed ist der Drehknopf die PTT-Taste, deshalb entfällt dort die große PTT-Taste auf dem Display.

## 5. Simulator

Der Simulator baut die Oberfläche auf dem PC und speichert Bildschirmfotos für alle Geräte und Designs.
So lassen sich Änderungen ohne Hardware prüfen. Gebraucht werden CMake, ein C-Compiler und libpng.

```bash
cmake -S sim -B build/sim && cmake --build build/sim -j
build/sim/n8sim docs/screenshots
build/sim/n8test test/fixtures   # Tests: GSM-Codec und FRN-Protokoll
```

Die GSM-Tests vergleichen mit Referenzdaten aus dem N8-Client (`test/fixtures`).

LVGL wird beim ersten Bauen automatisch geladen.

## 6. Wenn etwas nicht stimmt

| Problem | Lösung |
|---|---|
| Bild steht auf dem Kopf oder ist gespiegelt | In `platformio.ini` bei `build_flags` z. B. `-DTDECK_MIRROR_X=0` oder `-DTDECK_MIRROR_Y=1` ergänzen |
| Farben sind invertiert (Negativ) | `-DTDECK_INVERT=0` ergänzen |
| Touch trifft daneben | Bitte melden – die Drehung des Touch steht in `src/board/board_tdeck.cpp` in `touch_read()` |
| Chat erscheint nicht | Tastatur steckt nicht richtig oder startet zu langsam; in den Einstellungen *Chat: Immer an* wählen |
| *WLAN … verbinde* bleibt stehen | Name und Passwort prüfen; das T-Deck kann nur 2,4-GHz-WLAN |
| *Server nicht erreichbar* | Server und Port prüfen; das Gerät versucht es von selbst weiter |
| *falsches Passwort* o. ä. | Zugangsdaten korrigieren und *Speichern und verbinden* |
| Andere hören mich nicht oder sehr leise | Pegel im Display beim Sprechen beobachten; serielle Ausgabe zeigt beim Start *Mikrofon an (ES7210)* oder *nicht gefunden* – bitte melden |
| Empfang stottert | WLAN-Empfang prüfen; der Vorlauf von 0,3 s fängt nur kurze Aussetzer ab |
| Display bleibt dunkel | Einmal den Ein/Aus-Knopf oben rechts antippen (schaltet das Display um), Helligkeit prüfen |

## 7. Für Entwickler

- Neues Gerät: `src/board/board_<gerät>.cpp` anlegen (Vorlage: `board_tdeck.cpp`), die Funktionen aus
  `src/board/board.h` umsetzen und in `platformio.ini` eine Umgebung mit `-DBOARD_<GERÄT>` anlegen.
- FRN-Protokoll: `src/frn/frn_client.c` (ohne Plattform-Code, mit Tests), GSM: `src/frn/frn_gsm.c` mit
  libgsm unter `lib/gsm`. Das Bindeglied zur Oberfläche ist `src/app/app.c`, Netzwerk und WLAN laufen in
  `src/net_esp32.cpp`, der Ton des T-Deck in `src/board/tdeck_audio.cpp`.
- Schriften neu erzeugen: `tools/make_fonts.sh` (braucht Node.js), Logo: `tools/make_images.py` (braucht Pillow).
- Neue Bildschirmfotos: Simulator laufen lassen (oben), die Szenen stehen in `sim/main.c`.
