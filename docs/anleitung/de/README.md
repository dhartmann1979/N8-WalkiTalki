# Anleitung

> Kurzfassung. Alles ausführlich steht im [Handbuch](../../handbuch/de/Handbuch.md). Beides gibt es auch als
> PDF im Ordner [`docs/pdf`](../../pdf/).

> Stand **Schritt 3**: Firmware für T-Deck, T-Deck Plus, T-Deck Pro, T-Embed und CYD 2,8"/3,5". Alle Geräte
> verbinden sich per WLAN mit dem FRN-Server und übertragen Sprache und Chat. Solange kein FRN-Konto eingetragen
> ist, zeigen sie Demo-Daten zum Ausprobieren.

## 1. Firmware aufspielen

### Welches Image?

| Gerät | Image | Download-Modus, falls der Rechner es nicht erkennt |
|---|---|---|
| LilyGO T-Deck Plus | `n8-walkitalki-tdeck-plus.bin` | Trackball gedrückt halten, Reset drücken, loslassen |
| LilyGO T-Deck | `n8-walkitalki-tdeck.bin` | wie oben |
| LilyGO T-Deck Pro | `n8-walkitalki-tdeck-pro.bin` | Seitentaste (BOOT) gedrückt halten, Reset drücken |
| LilyGO T-Embed und T-Embed CC1101 | `n8-walkitalki-tembed.bin` (erkennt die Ausführung selbst) | Drehknopf gedrückt halten, Reset drücken |
| CYD 2,8" (ESP32-2432S028R) | `n8-walkitalki-cyd28.bin` | BOOT gedrückt halten, RST drücken |
| CYD 2,8" mit nachgerüstetem Mikrofon | `n8-walkitalki-cyd28-mic.bin` | wie oben |
| CYD 3,5" (ESP32-3248S035C, kapazitiver Touch) | `n8-walkitalki-cyd35.bin` | wie oben |

### Fertiges Image

1. Auf GitHub unter [**Releases**](https://github.com/dhartmann1979/N8-WalkiTalki/releases) das passende
   `n8-walkitalki-….bin` laden (den neuesten Zwischenstand gibt es unter *Actions → Build → Artifacts*).
2. Gerät per USB anschließen.
3. Im Browser (Chrome/Edge) den [ESP Web Flasher](https://espressif.github.io/esptool-js/) öffnen,
   *Connect*, die Datei `n8-walkitalki-….bin` an Adresse **0x0** eintragen, *Program*.
   **Achtung:** Der Flasher schlägt **0x1000** vor – das unbedingt auf **0x0** ändern, sonst bleibt das Display schwarz.
   Das gilt für alle Geräte – das Image enthält Bootloader, Partitionen und Programm.
   Das volle Image löscht dabei auch WLAN und FRN-Konto.

### Updates

Das Gerät holt neue Versionen **selbst** von GitHub (Einstellungen → Update & Version, automatische Updates *An*): kurz nach dem
Verbinden mit dem WLAN und danach zu jeder vollen Stunde. Es lädt nur das
Programm und behält alle Einstellungen – ab 0.4.15 nur über eine geprüfte HTTPS-Verbindung (Zertifikat von GitHub wird gegen eingebaute
Wurzelzertifikate geprüft). *Jetzt prüfen* sucht sofort; klappt es nicht, steht dort der genaue
Grund (z. B. *Verbindung bei 40 % abgebrochen – WLAN zu schwach?*). Bis 0.4.4 blieb die Prüfung manchmal bei
*Suche nach Updates …* stehen oder meldete *SSL – Memory allocation failed*; ab 0.4.5 ist das behoben – einmal von Hand aufspielen (siehe unten).

**Von Hand ohne Datenverlust:** beim Release `n8-walkitalki-<gerät>-ota.bin` laden (T-Deck: `…-tdeck-ota.bin`,
T-Deck Plus: `…-tdeck-plus-ota.bin`), im ESP Web Flasher verbinden, **kein** *Erase Flash*, Adresse
**0x10000** eintragen, Datei wählen, *Program*. WLAN, FRN-Konto und alle Einstellungen bleiben erhalten.
Wer ganz sicher gehen will, sichert vorher auf die SD-Karte (siehe *Einstellungen*).

### Vorschau: neue Rust-Firmware

Ab 0.5.0 liegt jedem Release eine **Vorschau der neuen Firmware in Rust** für T-Deck und T-Deck Plus bei
(`n8-walkitalki-rust-tdeck….bin`). Sie zeigt die neu gebaute Oberfläche (gleiches Aussehen, alle Designs,
Einstellungen, Tastatur, Trackball), kann aber **noch nicht funken**: WLAN, FRN, Ton, Autoupdate und SD-Karte
fehlen. Sie liest dieselben Einstellungen wie die normale Firmware. Zurück geht es von Hand mit dem normalen
Image (am sichersten das volle an 0x0). Mehr im Handbuch, Kapitel 3.6.

<p align="center"><img src="../../rust/screenshots/tdeck-funk.png" alt="Rust-Vorschau"></p>

### Selbst bauen

```bash
pip install platformio
pio run -e tdeck-plus -t upload   # oder: tdeck, tdeck-pro, tembed, cyd28, cyd28-mic, cyd35
pio device monitor                # Ausgabe ansehen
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

Geräte ohne Tastatur zeigen eine Tastatur auf dem Bildschirm: mit Touch beim Antippen eines Eingabefelds,
am T-Embed nach kurzem Drücken auf dem Feld (dann Tasten mit dem Drehknopf wählen und drücken). Die Seite rückt dann nach oben, damit das Feld sichtbar bleibt. Haken = fertig.
Am T-Deck schreibt man mit der eingebauten Tastatur.

### Raum wechseln

<p align="center"><img src="../../screenshots/tdeck-raum.png" alt="Raum wählen"></p>

Auf der Funk-Seite die **Raum**-Zeile antippen (oder mit dem Trackball auswählen und drücken). Es erscheinen
die Räume des Servers, ein Tipp wechselt hinein. Der Raum wird gespeichert.

### Ton

- **Stream-Puffer**: Empfang beginnt nach etwa 0,4 Sekunden Vorlauf, damit Schwankungen im WLAN nicht stottern;
  nach einem Aussetzer wird kurz neu gepuffert statt zu knacksen. Beim Senden fängt ein Puffer von bis zu 2 s
  (CYD 0,75 s) kurze Hänger im WLAN ab.
- **Mikrofon**: eingebautes Mikrofon (T-Deck, T-Embed, T-Deck Pro). Gesendet wird, solange PTT gedrückt ist.
  Der Pegel im Display zeigt, wie laut man ankommt – er sollte beim Sprechen im gelben Bereich liegen.
  Das CYD hat kein Mikrofon, siehe *Geräte*.
- Ton wird mit GSM 06.10 übertragen, wie bei FRN üblich (8 kHz). Vorher wird der Mikrofonton aufbereitet:
  Tiefpass, Hochpass 150 Hz gegen Brummen, Begrenzer gegen Übersteuern und eine sanfte Rauschsperre in
  Sprechpausen (Handbuch 9.3). Klingt es kratzig, den Regler *Mikrofon* zurücknehmen – *Ton testen* meldet,
  wenn das Mikrofon übersteuert.
- **Ton testen** (Einstellungen → Audio): piept zweimal, nimmt danach 3 Sekunden auf und spielt die Aufnahme ab. Beim T-Deck und T-Embed prüft es dabei, ob die Bits vom Mikrofon sauber ankommen; meldet es *Bits gestört*, stellt es den Takt zum Mikrofon-Chip selbst um – dann bitte noch einmal testen.
  Die Meldung zeigt, wie laut das Mikrofon war. Über USB (115200 Baud) meldet das Gerät außerdem alle
  10 Sekunden den Pegel beider Mikrofon-Kanäle. Im Demo-Betrieb gibt es keinen Empfangston – zum Prüfen also
  diesen Test nehmen.

## 3. Bedienung

<p align="center"><img src="../../screenshots/tdeck-funk.png" alt="Funk-Ansicht T-Deck"> <img src="../../screenshots/tdeck-senden.png" alt="Senden"></p>

### Kopfzeile

| Knopf | Seite |
|---|---|
| Sendemast | **Funk** – das Funkgerät mit PTT |
| Sprechblasen | **Chat** – nur sichtbar mit Tastatur oder wenn eingeschaltet; die rote Zahl zeigt ungelesene Nachrichten |
| Personen | **Stationen** im Raum |
| Zahnrad | **Einstellungen** |
| Balken | **WLAN-Signal** (grün gut, gelb mäßig, rot schwach; grau mit rotem Strich = kein WLAN) |
| Ein/Aus (rot) | Display aus- und wieder einschalten |

Darunter die **Statusleiste**: Verbindung zum FRN-Server und der aktuelle Raum.

### Funkgerät

- **LED-Leiste**: RX (blau) leuchtet bei Empfang, TX (magenta) beim Senden, NET bei bestehender Verbindung, BT bei Bluetooth.
- Rechts die **Uhr**. Bis die Zeit aus dem Netz da ist, zeigt sie die Laufzeit seit dem Einschalten.
- **Raum**, Zahl der **Stationen** (ST) und **Akku**.
- **Display**: Pfeil nach unten = Empfang, nach oben = Senden, dazu Rufzeichen, Laufzeit des Durchgangs,
  Name und Ort und der **Pegel** als LED-Kette (grün, gelb, rot). Spricht niemand, steht dort *BEREIT* und
  wer zuletzt gesprochen hat.
- **Oszilloskop**: Hinter der PTT-Taste läuft beim Empfang (blau) und Senden (magenta) eine Kurve mit dem echten Ton.

### Senden (PTT)

- **Touch**: PTT-Taste gedrückt halten, loslassen beendet das Senden.
- **Trackball** (T-Deck): Ist die PTT-Taste ausgewählt (Rahmen), Trackball **drücken und halten**.
  Auf der Funk-Seite ist sie immer vorausgewählt.
- **Drehknopf** (T-Embed): **gedrückt halten** sendet – auf jeder Seite. Kurz drücken wählt aus.
- **BOOT-Taste** (CYD) und **Seitentaste** (T-Deck Pro): gedrückt halten sendet.
- **Betriebsart** am grünen Chip über der Taste antippen, wechselt der Reihe nach:
  - **QRV** – hören und senden
  - **QRL** – nur hören, PTT gesperrt
  - **QRT** – stumm

<p align="center"><img src="../../screenshots/tdeck-qrl.png" alt="Betriebsart QRL"></p>

### PTT auf eine Taste legen

<p align="center"><img src="../../screenshots/tdeck-ptt-taste.png" alt="PTT auf der Leertaste"></p>

**Einstellungen → PTT & Tasten → Anlernen**, dann innerhalb von 10 s die Taste drücken: eine Taste der Tastatur
oder einen Taster an einem GPIO (gegen GND). Am T-Deck schaltet eine Tastatur-Taste das Senden **an und aus**
(die Tastatur meldet kein Loslassen). Bei GPIO-Tastern, der Tastatur des T-Deck Pro und eingebauten
PTT-Tasten wählt man unter **Modus**: **Halten** (Senden, solange gedrückt) oder **Umschalten** (drücken = an,
nochmal = aus). Mit belegter
Taste verschwindet die PTT-Taste auf dem Display und das Oszilloskop zeigt den Ton auf der ganzen Fläche.
**Löschen** gibt die Taste wieder frei. Welche GPIOs gehen, steht im Handbuch (Kapitel 6.2).

### DTMF-Töne

<p align="center"><img src="../../screenshots/tdeck-dtmf.png" alt="DTMF-Tastenfeld"></p>

Der Knopf **#** neben der Betriebsart schaltet auf ein **DTMF-Tastenfeld** um (0–9, \*, #, A–D). Jeder Tipp
tastet selbst auf, sendet den Ton und lässt wieder los – praktisch, um die Tonübertragung zu prüfen. Mit der
Tastatur des T-Deck gehen die Ziffern direkt. Noch einmal **#** bringt die PTT-Taste zurück.

### Mit Trackball und Tastatur bedienen

- Trackball **rollen** (bzw. Drehknopf **drehen**) wählt den nächsten oder vorigen Knopf (Rahmen in der Akzentfarbe).
  Die Seite scrollt mit; in der Stationsliste geht es so von Station zu Station.
- Mit Touch: Stationsliste, Chat und Einstellungen mit dem Finger **wischen**, um zu scrollen.
- Trackball **drücken** (bzw. Drehknopf **kurz drücken**) löst ihn aus.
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

<p align="center"><img src="../../screenshots/tdeck-einstellungen.png" alt="Einstellungen"> <img src="../../screenshots/tdeck-audio.png" alt="Audio"></p>

Aufgebaut wie im N8-Client auf dem Smartphone: oben **Einstellung suchen …**, darunter die Gruppen
**FUNKBETRIEB** und **SYSTEM**. Jede Zeile zeigt den aktuellen Stand; antippen öffnet die Seite, der Pfeil
oben links führt zurück. Abschnitte lassen sich mit einem Tipp auf die Überschrift zu- und aufklappen. Regler
zeigen rechts, wie viel eingestellt ist (*80 %*, *+30 dB*).

- **Konto & Server**: FRN-Konto (siehe *Einrichten*), dazu **Verbinden** und **Trennen**, um FRN von Hand
  an- und abzumelden. Getrennt bleibt es bis *Verbinden* oder bis zum nächsten Neustart.
- **Netz & WLAN**: WLAN, IP-Adresse und WLAN-Signal in dBm; WLAN-Name und Passwort.
- **Audio**: *Ton testen*, Lautstärke in %, Mikrofon-Verstärkung in dB (mit Aufteilung Chip/digital).
- **PTT & Tasten**: Senden auf eine Taste legen (Anlernen), Belegung löschen, *Halten* oder *Umschalten*.
- **Darstellung**: Farbprofil (N8 Night, Ocean, Aurora, Ember, Violet, Graphite, Daylight), Funkgerät-Design,
  Chat (Automatisch, Immer, Aus), Helligkeit in %, **Ausrichtung** (0°, 90°, 180°, 270° im Uhrzeigersinn;
  die Oberfläche ordnet sich für hochkant oder quer neu an, Touch dreht mit).
- **Update & Version**: eigene Version, *Jetzt prüfen*, automatische Updates *An/Aus*.
- **Daten & SD-Karte**: Kartentyp, Größe, belegter Platz. **Sichern** schreibt alle Einstellungen nach
  `n8-walkitalki/einstellungen.txt` auf der Karte, **Wiederherstellen** holt sie zurück und startet neu,
  **Neu einlesen** sucht die Karte nach einem Wechsel, **Formatieren** löscht die Karte (zweimal tippen).
  Achtung: Die Sicherung enthält die Passwörter im Klartext. Auf T-Deck, T-Deck Plus und T-Deck Pro
  speichert das Gerät mit Karte außerdem jede Station und jeden Durchgang in der SQLite-Datenbank
  `n8-walkitalki/n8.db` (Statistik und Avatare).
- **Hardware**: Modell, Display, Tastatur, Chip, Flash, PSRAM, freier Speicher, Laufzeit, Mikrofon (Wandler,
  Verstärkung, Bit-Güte), Akku, WLAN, IP- und MAC-Adresse, SD-Karte – alle 2 s aktuell.
- **Über**: Version, Projekt, Lizenzen.

Alles wird im Gerät gespeichert und gilt auch nach dem Neustart.

<p align="center"><img src="../../screenshots/designs.png" alt="Alle Funkgerät-Designs"></p>

## 4. Geräte

Die Oberfläche richtet sich nach dem Display. Die Bilder stammen aus dem Simulator.

| CYD 2,8" (240×320) | CYD 3,5" (320×480) | Quer 480×320 |
|---|---|---|
| <img src="../../screenshots/cyd-240x320.png" width="200"> | <img src="../../screenshots/cyd-320x480.png" width="200"> | <img src="../../screenshots/cyd-480x320.png" width="300"> |

| T-Embed (320×170) | T-Deck Pro (E-Paper 240×320) | Einstellungen quer 480×320 |
|---|---|---|
| <img src="../../screenshots/tembed-320x170.png" width="300"> | <img src="../../screenshots/tdeckpro-epaper.png" width="200"> | <img src="../../screenshots/cyd-480x320-konto.png" width="300"> |

### T-Deck und T-Deck Plus

Touch, Tastatur und Trackball. Lautsprecher und Mikrofon sind eingebaut. Der Chat erscheint, sobald die
Tastatur erkannt wird.

### T-Deck Pro

- **E-Paper**: ein neues Bild braucht rund eine halbe Sekunde. Das Gerät fasst Änderungen zusammen und
  frischt höchstens zweimal pro Sekunde auf, alle 40 Bilder einmal komplett (dabei blinkt es kurz) – das
  entfernt Schatten. Die Oberfläche ist schwarz-weiß, Farbprofile und Designs wirken sich kaum aus.
- **Tastatur**: Buchstaben direkt. **Alt** (dritte Reihe, ganz links) und dann eine Taste ergibt Zahlen und Zeichen wie
  auf der T-Deck-Tastatur, z. B. Alt+P = `@`, Alt+M = `.`, Alt+W = `1`. **Umschalt** schreibt den nächsten
  Buchstaben groß. Die Belegung stammt aus LilyGOs Beispiel – bitte melden, wenn eine Taste etwas anderes tut.
- **Ton**: nur bei der Ausführung mit Lautsprecher (PCM5102A). Bei der 4G-Ausführung sind die Pins mit dem Modem belegt.
- **Akku** wird über den Ladestands-Chip (BQ27220) angezeigt.

### T-Embed

Drehknopf, kein Touch. Drehen wählt aus, kurz drücken löst aus, **gedrückt halten sendet**. Deshalb gibt es
auf dem Display keine große PTT-Taste. Der **LED-Ring** leuchtet blau bei Empfang und magenta beim Senden.
Das neuere **T-Embed CC1101** erkennt die Firmware selbst (gleiches Image); dort sendet auch die
**Seitentaste**, solange sie gedrückt ist. Die **SD-Karte** wird ab 0.4.12 auch am T-Embed erkannt.

### CYD (Cheap Yellow Display)

- **CYD 2,8"** (ESP32-2432S028R) mit resistivem Touch und **CYD 3,5"** (ESP32-3248S035**C**) mit
  kapazitivem Touch. Die 3,5"-Ausführung mit resistivem Touch (…035**R**) wird noch nicht unterstützt.
- **Lautsprecher**: einen kleinen Lautsprecher (8 Ω) an den Stecker **SPEAK** anschließen.
- **Mikrofon**: hat das CYD nicht. Beim 2,8" kann man ein I2S-Mikrofon **INMP441** nachrüsten und das Image
  `cyd28-mic` nehmen:

  | INMP441 | CYD 2,8" |
  |---|---|
  | VDD | 3,3 V |
  | GND, L/R | GND |
  | SCK | GPIO 22 |
  | WS | GPIO 27 |
  | SD | GPIO 35 |

  Ohne Mikrofon meldet das Gerät beim Drücken von PTT *Kein Mikrofon*. Hören geht trotzdem.
- **RGB-LED** auf der Rückseite: blau bei Empfang, rot beim Senden.
- Das CYD hat **keinen Akku-Anschluss** mit Messung, die Akku-Anzeige entfällt.
- Es gibt mehrere Display-Varianten. Ist das Bild gespiegelt, verdreht oder in falschen Farben, lässt es sich in
  `platformio.ini` mit `-DCYD_MADCTL=…` und `-DCYD_INVERT=1` anpassen (siehe *Wenn etwas nicht stimmt*).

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

Die neue Rust-Oberfläche hat einen eigenen Simulator (Rust und fontconfig nötig):

```bash
cd crates/n8-ui && cargo run --release --features sim --bin n8-sim -- ../../docs/rust/screenshots
```

## 6. Wenn etwas nicht stimmt

| Problem | Lösung |
|---|---|
| Bild steht auf dem Kopf oder ist gespiegelt | In `platformio.ini` bei `build_flags` ergänzen: T-Deck `-DTDECK_MADCTL=0xA0` (180° gedreht); CYD `-DCYD_MADCTL=0x88` (180° gedreht) oder `0x08`; T-Embed `-DTEMBED_MADCTL=0x60` |
| Farben sind invertiert (Negativ) | T-Deck `-DTDECK_INVERT=0`, CYD `-DCYD_INVERT=1`, T-Embed `-DTEMBED_INVERT=0` |
| Rot und Blau vertauscht | CYD `-DCYD_MADCTL=0x40` (ohne BGR-Bit) |
| Touch trifft daneben | CYD 2,8": Randwerte mit `-DCYD_TOUCH_X_MIN=…` usw. anpassen; sonst bitte melden – die Drehung steht in `touch_read()` der jeweiligen Datei in `src/board/` |
| *Kein Mikrofon* beim CYD | Das CYD hat keins; siehe *Geräte → CYD* |
| Chat erscheint nicht | Tastatur steckt nicht richtig oder startet zu langsam; in den Einstellungen *Chat: Immer an* wählen |
| *WLAN … verbinde* bleibt stehen | Name und Passwort prüfen; alle Geräte können nur 2,4-GHz-WLAN |
| *Server nicht erreichbar* | Server und Port prüfen; das Gerät versucht es von selbst weiter |
| *falsches Passwort* o. ä. | Zugangsdaten korrigieren und *Speichern und verbinden* |
| Autoupdate klappt nicht | Text unter *Einstellungen → Update & Version* lesen; bis dahin das `…-ota.bin` von Hand an 0x10000 (siehe *Updates*) |
| SD-Karte wird nicht erkannt | FAT32 oder exFAT? *Neu einlesen*; notfalls *Formatieren* |
| Andere hören mich nicht oder sehr leise | Pegel im Display beim Sprechen beobachten; die serielle Ausgabe zeigt beim Start, welches Mikrofon gefunden wurde – bitte melden |
| Empfang stottert | WLAN-Empfang prüfen; der Vorlauf von 0,4 s fängt nur kurze Aussetzer ab |
| Kein Ton | *Einstellungen → Audio → Ton testen*. Piept es nicht, bitte die USB-Ausgabe (115200 Baud) schicken |
| Display bleibt dunkel | Einmal den Ein/Aus-Knopf oben rechts antippen (schaltet das Display um), Helligkeit prüfen |

## 7. Für Entwickler

- Neues Gerät: `src/board/board_<gerät>.cpp` anlegen (Vorlagen: `board_tembed.cpp` für SPI-Displays,
  `board_tdeck.cpp`), die Funktionen aus `src/board/board.h` umsetzen und in `platformio.ini` eine Umgebung mit
  `-DBOARD_<GERÄT>` anlegen. SPI-Displays (ILI9341, ST7789, ST7796) gehen über `lcd_spi.cpp`.
- Ton: `audio_common.cpp` erledigt Puffer, Lautstärke und Tasks. Je Gerät gibt es nur noch eine kleine Datei
  (`audio_es7210.cpp`, `audio_cyd.cpp`, `audio_tdeckpro.cpp`), die Samples schreibt und liest.
- FRN-Protokoll: `src/frn/frn_client.c` (ohne Plattform-Code, mit Tests), GSM: `src/frn/frn_gsm.c` mit
  libgsm unter `lib/gsm`. Das Bindeglied zur Oberfläche ist `src/app/app.c`, Netzwerk und WLAN laufen in
  `src/net_esp32.cpp`, der Ton in `src/board/audio_*.cpp`.
- Schriften neu erzeugen: `tools/make_fonts.sh` (braucht Node.js), Logo: `tools/make_images.py` (braucht Pillow).
- Neue Bildschirmfotos: Simulator laufen lassen (oben), die Szenen stehen in `sim/main.c`.
