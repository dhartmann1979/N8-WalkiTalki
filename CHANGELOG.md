# Änderungen

## 0.5.0 – 2026-12-07

- **🦀 Vorschau: N8-WalkiTalki in Rust.** Die Firmware wird Schritt für Schritt in Rust neu gebaut, die Oberfläche
  komplett neu mit [Slint](https://slint.dev) – gleiches Aussehen wie bisher: alle Farbprofile und Funkgerät-Designs,
  Layout passt sich an das Display an, gezeichnet wird nur, was sich ändert. Dieses Release enthält dafür eine
  **Vorschau für T-Deck und T-Deck Plus** (`n8-walkitalki-rust-tdeck.bin`, `n8-walkitalki-rust-tdeck-plus.bin`):
  - Funk-Ansicht, Chat, Stationen, Raumwahl, DTMF, alle Einstellungsseiten mit Suche, Bildschirmtastatur.
  - Touch, Tastatur und Trackball (blättern, Seiten wechseln); Farbprofil, Design, Helligkeit, Drehung und
    PTT-Taste wirken sofort und werden wie bisher gespeichert (gleiche Einstellungen, nichts geht verloren).
  - **Noch nicht drin:** WLAN, FRN-Verbindung, Ton, Autoupdate, SD-Karte – die folgen in den nächsten Schritten
    (Plan: `docs/rust/plan.md`). Zum Funken also weiter die normale Firmware nehmen.
- Die normale Firmware (C/LVGL) ist unverändert gegenüber 0.4.15 und bleibt die Firmware für das Autoupdate. Die
  Rust-Vorschau wird **nicht** automatisch verteilt.
- Handbuch 3.6 und 12.5, Anleitung; neue Bildschirmfotos der Rust-Oberfläche (`docs/rust/screenshots`,
  im Release als `N8-WalkiTalki-Rust-Vorschau-Bilder.zip`).

## 0.4.15 – 2026-12-02

- **🔒 Sicherheit verbessert – Updates nur über geprüfte Verbindung:** Das Gerät prüft beim Update jetzt das Zertifikat von GitHub
  (github.com, API und Download-Server) gegen fest eingebaute Wurzelzertifikate (`include/github_roots.h`: Sectigo/USERTrust, DigiCert,
  ISRG). Bisher wurde die TLS-Verbindung ohne Prüfung aufgebaut. Passt das Zertifikat nicht, bricht das Update mit Meldung ab.
- Handbuch 3.4 und Anleitung (Updates) ergänzt.

## 0.4.14 – 2026-11-30

- **⚖️ Impressum & Datenschutz** (N8 Legal – gleiche Angaben wie in allen N8schicht-Systemen): *Einstellungen → Über* zeigt nach Version und Lizenzen das **Impressum** (Dennis Prohl · Die N8schicht, info(at)auf-der-nachtschicht.de, Verantwortlicher nach § 18 Abs. 2 MStV) und eine kurze **Datenschutzerklärung**: was auf dem Gerät und der SD-Karte bleibt, welche Verbindungen es gibt (FRN-Server, Zeitserver pool.ntp.org/time.google.com, GitHub für Updates), keine Werbung, kein Tracking, Rechte nach DSGVO. Hinweis: für die FRN-Server ist deren Betreiber verantwortlich (N8-Systeme: `/impressum`, `/datenschutz`).
- Suche in den Einstellungen findet *Impressum* und *Datenschutz*.
- Simulator: neues Bild `cyd-ueber` (blättert zur Überschrift *Impressum*); Handbuch 9.6; `IMPRESSUM.md` im Repository.

## 0.4.13 – 2026-11-29

- **Display drehen**: *Einstellungen → Darstellung → Display → Ausrichtung* dreht das Bild in 90°-Schritten im Uhrzeigersinn (0°, 90°, 180°, 270°), auf allen Geräten. Die Oberfläche baut sich sofort für die neue Lage auf (hochkant, quer oder flach), Touch-Punkte drehen mit. Bei den Farbdisplays dreht der Display-Controller selbst (MADCTL), das kostet keine Rechenzeit; das E-Paper des T-Deck Pro zeichnet nach dem Drehen einmal komplett neu. Gespeichert und in der SD-Sicherung.
- *Hardware → Display* zeigt die Auflösung in der aktuellen Lage.
- Handbuch 9.5, Anleitung; neue Bilder `tdeck-darstellung`, `tdeck-hochkant`, `tdeck-hochkant-chat`, `tembed-cc1101-quer`, `cyd-quer`.

## 0.4.12 – 2026-11-29

- **T-Embed: SD-Karte wird erkannt.** Für das T-Embed gab es noch keinen Kartenleser-Treiber, daher hieß es immer *Keine SD-Karte*. Beim CC1101 hängt die Karte jetzt am SPI-Bus des Displays (SCK 11, MISO 10, MOSI 9, CS 13), beim älteren T-Embed an einem eigenen Bus (SCK 40, MISO 38, MOSI 41, CS 39). Sichern, Wiederherstellen, Formatieren und Aufnahmen von *Ton testen* gehen damit auch hier.
- Handbuch Kapitel 10, Anleitung.

## 0.4.11 – 2026-11-28

- **T-Embed CC1101: Bild hochkant.** Das Display zeigt jetzt etwas, stand aber um 90° verdreht. Beim CC1101 läuft die Oberfläche nun hochkant mit 170×320 (wie TFT_eSPI-Drehung 2); das ältere T-Embed bleibt quer.
- Sehr schmale Displays: kleinere Schrift für das Rufzeichen, WLAN-Symbol in der Kopfzeile ausgeblendet, damit die Knöpfe nicht überlappen.
- Handbuch Kapitel 10, Bilder `tembed-cc1101` und `tembed-cc1101-einstellungen`.

## 0.4.10 – 2026-11-28

- **T-Embed CC1101: Display bleibt nicht mehr schwarz.** Die Firmware kannte nur das ältere T-Embed; das neuere T-Embed CC1101 hat andere Pins (Display an SPI 11/9, CS 41, DC 16, Licht 21, Versorgung über GPIO 15). Jetzt erkennt `tembed` beim Start die Ausführung am Ladechip (BQ27220/BQ25896 auf I2C) und nimmt die passenden Pins für Display, Drehknopf (4/5/0), Ton (I2S-Verstärker 46/40/7, PDM-Mikrofon 39/42), LEDs (8 × WS2812 an 14) und Akkustand. Die **Seitentaste** sendet, solange sie gedrückt ist.
- Ton für T-Deck Pro und T-Embed CC1101 in einem gemeinsamen Treiber (`audio_pdm.cpp`).
- Handbuch Kapitel 10 (T-Embed), Anleitung, README.

## 0.4.9 – 2026-11-28

- **Einstellungen wie im N8-Client auf dem Smartphone**: Übersicht mit Suchfeld und den Gruppen *Funkbetrieb* (Konto & Server, Netz & WLAN, Audio, PTT & Tasten, Darstellung) und *System* (Update & Version, Daten & SD-Karte, Hardware, Über) – farbige Kacheln, aktueller Stand unter jedem Namen, Pfeil. Jede Seite hat einen Kopf mit Zurück-Pfeil und aufklappbare Abschnitte; Umschalter (*Halten | Umschalten*, *An | Aus*, Chat) statt Auswahllisten. Die Auswahl *Menü* / *Alles anzeigen* entfällt.
- **Werte an den Reglern**: Lautstärke und Helligkeit in %, Mikrofon in dB mit Aufteilung (*24 dB im Mikrofon-Chip + 0 dB digital*).
- **System → Hardware**: Modell, Display, Tastatur, PTT-Taste, Chip mit Revision und Takt, Flash, PSRAM, freier Speicher, Laufzeit, Mikrofon (Wandler, Kanal, Takt, Verstärkung, Bit-Güte, Übersteuern), Akku, WLAN, IP, MAC, SD-Karte; alle 2 s aktuell.
- **Mikrofon T-Deck/T-Embed – Kratzen**: Die WAV-Aufnahmen aus 0.4.8 zeigen kein Übersteuern, sondern verlorene Bitwechsel auf der Datenleitung vom ES7210. *Ton testen* misst jetzt die Bit-Güte; ist sie schlecht, wird der Takt zum Mikrofon-Chip auf die andere Flanke gelegt und um einen zweiten Test gebeten, danach bleibt die bessere Einstellung (gespeichert, auch in der SD-Sicherung). Takte mit stärkerem Treiber, Datenleitung ohne Pull-Widerstände.
- Neue Icons (Person, Chip, Info, SD-Karte, Neu laden, Lupe, Winkel).
- Handbuch Kapitel 9 neu (9.4 Hardware-Infos, Bit-Prüfung in 9.3), Anleitung, Bilder `tdeck-audio`, `tdeck-hardware`, `tdeck-update`, `cyd-einstellungen`, `cyd-hardware`.

## 0.4.8 – 2026-11-28

- Mikrofon T-Deck/T-Embed: Der Regler stellt nur noch MIC3/4 ein (dort hängt das Mikrofon), MIC1/2 bleiben auf 0 dB wie im LilyGO-Beispiel. In 0.4.6 rauschten beide Kanäle gleich laut, die automatische Kanalwahl konnte hin- und herspringen und knacken; gewechselt wird jetzt nur noch, wenn der andere Kanal 4× lauter ist, höchstens alle 2 s.
- **Ton testen schreibt WAV-Dateien auf die SD-Karte**: `n8-walkitalki/mikrofon-8k.wav` (so wie es gesendet würde) und `mikrofon-roh.wav` (16 kHz Stereo direkt vom Wandler). Damit lässt sich am PC nachhören und messen, woher Kratzen kommt.
- Handbuch 9.3: Abtastrate (16 kHz am Mikrofon, 8 kHz bei FRN) und WAV-Aufnahme.

## 0.4.7 – 2026-11-28

- **PTT-Modus wählbar** (Einstellungen → PTT & Tasten → *Modus*): **Halten** = Senden, solange die Taste gedrückt ist, oder **Umschalten** = drücken an, nochmal aus. Gilt für GPIO-Taster, die Tastatur des T-Deck Pro und die eingebauten PTT-Tasten; die T-Deck-Tastatur kann weiterhin nur umschalten. Der Modus wird gespeichert und auf der SD-Karte mitgesichert.
- Handbuch 6.2 und Anleitung ergänzt, Bild `tdeck-ptt-einstellung` neu.

## 0.4.6 – 2026-11-28

- **Mikrofon nicht mehr kratzig** (T-Deck, T-Deck Plus, T-Embed): Der Verstärker im Mikrofon-Chip ES7210 stand fest auf 37,5 dB. Normale Sprache übersteuerte damit schon den Wandler – es klang kratzig, obwohl es nicht laut war. Jetzt stellt der Regler *Mikrofon* den Chip ein (0 % = 0 dB, 60 % = 30 dB), erst über 30 dB wird digital nachgeholfen (bis 50 dB bei 100 %).
- **Stream-Puffer für Empfang und Senden**: Empfang startet mit 0,4 s Vorlauf (Puffer bis 3 s), nach einem Aussetzer wird 0,3 s neu gepuffert statt zu knacksen, ein kurzer Rest am Ende wird nicht mehr bis zum nächsten Durchgang liegen gelassen. Senden: Puffer bis 2 s (CYD 0,75 s) statt 0,5 s – vorher gingen bei kurzen WLAN-Hängern Samples verloren, was wie Kratzen klang. Die USB-Ausgabe meldet alle 10 s Belegung, verworfene Samples und Aussetzer.
- *Ton testen* meldet *Mikrofon übersteuert*, wenn am Wandler zu viel ankommt; die USB-Ausgabe zählt übersteuerte Samples mit.
- Handbuch 9.3 und Fehlersuche angepasst.

## 0.4.5 – 2026-11-28

- **Autoupdate repariert**: Die Anzeige blieb bei „Suche nach Updates …“ stehen. Ursache: Der Update-Task wurde bei jeder Prüfung neu angelegt und fand mit laufender Oberfläche, WLAN und Ton keine 16 KB internen Speicher am Stück mehr – er startete nie, ohne Fehlermeldung. Jetzt wird er gleich beim Einschalten angelegt und wartet auf Aufträge.
- **„SSL – Memory allocation failed“ beim Update behoben** (T-Deck, T-Deck Plus, T-Deck Pro, T-Embed): Die TLS-Verbindung braucht rund 40 KB und bekam die bisher nur aus dem knappen internen RAM. Jetzt kommen die großen TLS-Puffer aus dem PSRAM.
- Jede Stufe zeigt sich unter *System → Update* (*Frage github.com …*, *Frage GitHub-API …*, *Lade … %*); TLS-Aufbau bricht nach 20 s ab, und hängt eine Stufe länger als 60 s, steht dort *keine Antwort seit 60 s bei …*.
- Handbuch 3.4 und Fehlersuche ergänzt.

## 0.4.4 – 2026-11-28

- **Einstellungen in Bereichen** wie im N8-Client: Benutzer & Zugang, Netz & WLAN, Audio, PTT & Tasten, Darstellung, SD-Karte & Daten, System. Auswahl oben neben *Menü*, *Alles anzeigen* zeigt alles untereinander.
- **FRN Verbinden / Trennen** unter Benutzer & Zugang: meldet von Hand ab und wieder an; getrennt bleibt es bis *Verbinden* oder zum nächsten Neustart.
- **SD-Karte** (T-Deck, T-Deck Plus, T-Deck Pro, CYD): Kartentyp, Größe, belegter Platz; **Sichern** und **Wiederherstellen** der Einstellungen (`n8-walkitalki/einstellungen.txt`, mit Passwörtern), **Neu einlesen**, **Formatieren** (zweimal tippen).
- **SQLite-Datenbank** auf der Karte (T-Deck, T-Deck Plus, T-Deck Pro): Stationen mit Name, Ort, Avatar-Farbe, Anzahl und Sprechzeit sowie jeder Durchgang (auch die eigenen) mit Zeit, Raum und Dauer; Zahlen in den Einstellungen.
- **Bessere Mikrofon-Qualität**: neuer Tiefpass beim Herunterrechnen von 16 auf 8 kHz (39 statt 7 Abgriffe, kein Klirren mehr durch Spiegelung), Hochpass 150 Hz gegen Brummen, Begrenzer statt hartem Abschneiden, sanfte Rauschsperre in Sprechpausen. Regler *Mikrofon* jetzt in dB: 0 % = -3 dB, 60 % = +15 dB, 100 % = +27 dB.
- **Autoupdate**: Download neu geschrieben – die Umleitung zum Download-Server wird selbst aufgelöst, jede Stufe meldet ihren Fehler genau (Server-Antwort, Abbruch bei x %, freier Speicher). Der Text steht unter *System → Update*.
- Handbuch Kapitel 3.4 (Flashen ohne Datenverlust Schritt für Schritt), 9 (Bereiche), 9.1–9.3 neu; Anleitung ergänzt; neue Bilder `tdeck-sd`, `tdeck-netz`, `cyd-sd`.

## 0.4.3 – 2026-11-28

- **PTT auf eine Taste legen** (Einstellungen → PTT-Taste → *Anlernen*): eine Taste der Tastatur oder ein Taster an einem GPIO gegen GND. T-Deck-Tastatur: drücken schaltet Senden an/aus (die Tastatur meldet kein Loslassen); T-Deck Pro und GPIO: halten = Senden. *Löschen* gibt die Taste wieder frei; gespeichert wird die Belegung im Gerät.
- Mit belegter Taste verschwindet die PTT-Taste auf dem Display; das Oszilloskop zeigt den Ton live auf der ganzen Fläche, unten steht die Taste (rot beim Senden).
- Beim Tippen in ein Eingabefeld löst die PTT-Taste nicht aus.
- Handbuch Kapitel 6.2 neu (mit Liste der möglichen GPIOs), Anleitung ergänzt, neue Bilder `tdeck-ptt-taste`, `tdeck-ptt-einstellung`, `cyd-ptt-taste`.

## 0.4.2 – 2026-11-28

- **DTMF-Tastenfeld**: Der Knopf **#** neben der Betriebsart schaltet zwischen PTT-Taste und Tastenfeld (0–9, *, #, A–D) um. Jeder Tipp tastet selbst auf, sendet den Ton und lässt wieder los; mehrere Tasten gehen als Folge in einem Durchgang. Der Ton ist leise im eigenen Lautsprecher zu hören. Gedacht zum Prüfen der Tonübertragung.
- Autoupdate prüft jetzt **zu jeder vollen Stunde** (vorher alle 12 Stunden); fällt die volle Stunde in einen Durchgang, wird direkt danach geprüft.
- WLAN-Balken in der Kopfzeile größer. Bei sehr schwachem Signal (unter -85 dBm) blieben bisher alle Balken grau, jetzt leuchtet dann ein roter Balken. Neue Stufen: über -60 dBm 4, über -70 dBm 3, über -80 dBm 2, sonst 1.
- Handbuch und Anleitung: DTMF, stündliches Update, wo WLAN-Signal und Update in den Einstellungen stehen; neue Bilder `tdeck-dtmf` und `cyd-dtmf`.

## 0.4.1 – 2026-11-28

- Startmeldungen über USB (115200 Baud), damit sich Startprobleme finden lassen.
- Anleitung und Handbuch: deutlicher Hinweis, dass im ESP Web Flasher **0x0** statt der vorgeschlagenen 0x1000 eingetragen werden muss.
- T-Deck: Display wird jetzt mit der Init-Folge aus dem LilyGO-Beispiel und ausreichenden Wartezeiten gestartet (vorher blieb das Bild bei eingeschalteter Beleuchtung dunkel).
- Scrollen repariert: Stationsliste, Chat und Einstellungen lassen sich jetzt mit dem Finger wischen; Trackball bzw. Drehknopf nehmen die Seite mit und gehen auch durch die Stationsliste.
- Touch (GT911): Beim Halten des Fingers wird nicht mehr zwischendurch „losgelassen“ gemeldet.
- Simulator: neuer Selbsttest `n8sim --wischtest` (läuft im CI).
- Neues Aussehen der Funk-Seite: zwei gleich hohe Gehäuse nebeneinander (hochkant untereinander), Seitenknöpfe genau mittig.
- Oszilloskop hinter der PTT-Taste: zeigt beim Empfang und Senden den echten Ton, in Ruhe eine flache Linie.
- Update-Prüfung über die Weiterleitung von github.com (ohne API-Limit), Fehlermeldungen nennen den Grund; Einstellungen zeigen das WLAN-Signal in dBm.
- WLAN-Anzeige mit Signalbalken in der Kopfzeile (grau mit rotem Strich ohne Verbindung); die PTT-Taste leuchtet im Takt der Stimme.
- **Autoupdate** über GitHub-Releases (Einstellungen → Update): lädt nur das Programm, WLAN und FRN-Konto bleiben erhalten. Neue Release-Datei `…-ota.bin`. CYD: neue Speicheraufteilung mit zwei App-Bereichen (einmal voll flashen).
- Einstellungen → Ton → **Ton testen**: Piepton, 3 s Aufnahme, Wiedergabe; die Meldung nennt die Mikrofon-Spitze.
- Mikrofon T-Deck/T-Embed: ES7210 wird jetzt genau wie im LilyGO-Beispiel eingestellt (alle vier Eingänge, MIC3/4 mit 37,5 dB, Codec vor I2S). Vorher waren nur MIC1/2 an und die Takte für ADC3/4 aus, deshalb kam kein Ton an.
- Mikrofon T-Deck/T-Embed und CYD (INMP441): Es wird automatisch der Kanal benutzt, auf dem Signal ankommt; über USB wird alle 10 s der Pegel beider Kanäle gemeldet.
- Handbuch und Anleitung auf 0.4.1: Mikrofon-Kanal beim INMP441, neue USB-Meldungen zum Mikrofon; PDFs neu, Bilder geprüft.
- Ab jetzt wieder normale Releases statt Test-Vorabversionen; jedes Release bringt aktuelle Doku, PDFs und Bilder mit.

## 0.4.0 – Schritt 4: Handbuch

- Handbuch (`docs/handbuch/de/Handbuch.md`) mit 13 Kapiteln: Geräte, Aufspielen, Einrichtung, Bedienung, Einstellungen, Fehlersuche, Technik, Begriffe.
- Handbuch und Anleitung als PDF in `docs/pdf`; GitHub baut sie bei jedem Push neu (`tools/make_handbuch.sh`).
- Releases: Ein Versions-Tag (z. B. `v0.4.0`) erzeugt auf GitHub automatisch ein Release mit allen sieben Images, den PDFs und den Bildern.
- Neu in den Einstellungen: **Ton** mit Lautstärke und Mikrofon-Verstärkung (werden gespeichert).
- T-Embed: Bildschirmtastatur mit dem Drehknopf – damit lassen sich WLAN und FRN-Konto auch ohne Touch eintragen.
- Neue Bilder: QRT, Farbprofil Daylight, Ton-Einstellungen, Tastatur am T-Embed.

## 0.3.0 – Schritt 3: Weitere Geräte

- Neue Images: **T-Deck Pro** (E-Paper), **T-Embed**, **CYD 2,8"** (ESP32-2432S028R, auch mit nachgerüstetem INMP441-Mikrofon) und **CYD 3,5"** (ESP32-3248S035C).
- T-Embed: Drehknopf wählt aus, gedrückt halten sendet; LED-Ring zeigt Empfang (blau) und Senden (magenta).
- T-Deck Pro: E-Paper fasst Änderungen zusammen (höchstens 2 Bilder/s, regelmäßig komplett gegen Schatten); Tastatur mit Alt-Ebene; Akku über BQ27220; Seitentaste als PTT.
- CYD: Lautsprecher über den internen DAC, RGB-LED als Statusanzeige, BOOT-Taste als PTT.
- Ohne Mikrofon meldet PTT *Kein Mikrofon*.
- T-Deck: Mikrofon läuft jetzt mit 16 kHz und MCLK 4,096 MHz wie im Beispiel von LilyGO und wird auf 8 kHz heruntergerechnet.
- Gemeinsamer Ton-Kern und SPI-Display-Treiber für alle Geräte; GitHub baut sieben Images.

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
