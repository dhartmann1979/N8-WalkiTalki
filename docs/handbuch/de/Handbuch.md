---
title: "N8-WalkiTalki"
subtitle: "Handbuch – FreeRadioNetwork als Handfunkgerät"
lang: de
version: "0.5.0"
---

<p align="center"><img src="../../../assets/brand/n8-client-256.png" width="120" alt="N8-Logo"></p>

# N8-WalkiTalki – Handbuch

Version 0.5.0 · für T-Deck, T-Deck Plus, T-Deck Pro, T-Embed und CYD 2,8"/3,5"

Dieses Handbuch beschreibt alles von der Firmware bis zum ersten Durchgang. Wer nur schnell loslegen will,
findet die Kurzfassung in der [Anleitung](../../anleitung/de/README.md). Als PDF liegt das Handbuch im Ordner
[`docs/pdf`](../../pdf/N8-WalkiTalki-Handbuch.pdf) und bei jedem [Release](https://github.com/dhartmann1979/N8-WalkiTalki/releases).

**Inhalt**

1. [Was ist das N8-WalkiTalki?](#1-was-ist-das-n8-walkitalki)
2. [Die Geräte](#2-die-geräte)
3. [Firmware aufspielen](#3-firmware-aufspielen)
4. [Erste Einrichtung](#4-erste-einrichtung)
5. [Die Oberfläche](#5-die-oberfläche)
6. [Funken](#6-funken)
7. [Chat](#7-chat)
8. [Stationen](#8-stationen)
9. [Einstellungen](#9-einstellungen)
10. [Die Geräte im Einzelnen](#10-die-geräte-im-einzelnen)
11. [Wenn etwas nicht stimmt](#11-wenn-etwas-nicht-stimmt)
12. [Technik](#12-technik)
13. [Begriffe](#13-begriffe)

---

## 1. Was ist das N8-WalkiTalki?

Das **FreeRadioNetwork (FRN)** verbindet Funkgeräte und PCs über das Internet. Wer in einem *Raum* eines
FRN-Servers sendet, ist bei allen anderen in diesem Raum zu hören – egal ob sie am PC, am Handy oder an einem
Funkgerät mit Internet-Anbindung sitzen.

Das **N8-WalkiTalki** macht aus kleinen ESP32-Geräten mit Display ein FRN-Handfunkgerät: WLAN an, Taste
drücken, sprechen. Es sieht aus und funktioniert wie der [N8-Client](https://github.com/dhartmann1979/N8-Client)
für PC und Handy – mit denselben Farbprofilen und Funkgerät-Designs.

<p align="center"><img src="../../screenshots/geraete.png" alt="Das N8-WalkiTalki auf verschiedenen Geräten"></p>

**Was man braucht**

- eines der unterstützten Geräte (Kapitel 2),
- ein **WLAN mit 2,4 GHz** (die ESP32-Chips können kein 5 GHz),
- ein **FRN-Konto** auf einem FRN-Server: Server-Adresse, Port, E-Mail und Passwort. Die Zugangsdaten
  bekommt man vom Betreiber des Servers bzw. bei der ersten Anmeldung per E-Mail,
- einen PC mit Chrome oder Edge zum Aufspielen der Firmware.

**Was es kann**

| | |
|---|---|
| Sprechen und hören | Sprache wie bei FRN üblich mit GSM 06.10 (8 kHz), Pegelanzeige beim Senden und Empfang |
| Räume | Räume des Servers auswählen, Stationen im Raum sehen |
| Chat | Textnachrichten an den Raum – sichtbar, sobald eine Tastatur da ist |
| Aussehen | 7 Farbprofile und 7 Funkgerät-Designs wie im N8-Client; passt sich jeder Displaygröße an |
| Uhrzeit | automatisch aus dem Internet, mitteleuropäische Zeit mit Sommerzeit |
| Demo | ohne FRN-Konto zeigt das Gerät Beispieldaten, um alles auszuprobieren |

---

## 2. Die Geräte

| Gerät | Display | Bedienung | Ton | Image |
|---|---|---|---|---|
| LilyGO **T-Deck Plus** | 2,8" 320×240 | Touch, Tastatur, Trackball | Lautsprecher, Mikrofon | `tdeck-plus` |
| LilyGO **T-Deck** | 2,8" 320×240 | Touch, Tastatur, Trackball | Lautsprecher, Mikrofon | `tdeck` |
| LilyGO **T-Deck Pro** | 3,1" E-Paper 240×320 | Touch, Tastatur, Seitentaste | Lautsprecher*, Mikrofon | `tdeck-pro` |
| LilyGO **T-Embed** | 1,9" 320×170 | Drehknopf | Lautsprecher, Mikrofon | `tembed` |
| **CYD 2,8"** (ESP32-2432S028R) | 2,8" 240×320 | resistiver Touch | Lautsprecher-Anschluss | `cyd28` |
| CYD 2,8" mit INMP441 | 2,8" 240×320 | resistiver Touch | Lautsprecher, nachgerüstetes Mikrofon | `cyd28-mic` |
| **CYD 3,5"** (ESP32-3248S035C) | 3,5" 320×480 | kapazitiver Touch | Lautsprecher-Anschluss | `cyd35` |

\* nur die Ausführung mit Lautsprecher, nicht die 4G-Ausführung.

Was bei den einzelnen Geräten anders ist, steht in [Kapitel 10](#10-die-geräte-im-einzelnen).

---

## 3. Firmware aufspielen

### 3.1 Image herunterladen

Auf GitHub unter [**Releases**](https://github.com/dhartmann1979/N8-WalkiTalki/releases) beim neuesten Release
das passende Image laden, z. B. `n8-walkitalki-tdeck.bin`.

> Den neuesten Zwischenstand gibt es unter **Actions → Build → Artifacts** (Paket entpacken; dafür muss man
> bei GitHub angemeldet sein).

### 3.2 Aufspielen im Browser

1. Gerät per USB anschließen.
2. In Chrome oder Edge den [ESP Web Flasher](https://espressif.github.io/esptool-js/) öffnen.
3. **Connect** klicken und den seriellen Anschluss des Geräts wählen.
4. Die Datei `n8-walkitalki-….bin` wählen und bei *Flash Address* **0x0** eintragen.
   **Achtung:** Der Flasher schlägt von sich aus **0x1000** vor – das muss auf **0x0** geändert werden.
   In der Ausgabe muss dann `Writing at 0x0...` stehen. Steht dort `Writing at 0x1000...`, startet das Gerät nicht.
5. **Program** klicken und warten, bis *Leaving…* erscheint.
6. Reset drücken oder das Gerät kurz vom Strom nehmen.

Das Image enthält Bootloader, Partitionstabelle und Programm. Deshalb kommt es bei **allen** Geräten an
Adresse 0x0.

### 3.3 Wenn der PC das Gerät nicht findet

Dann muss das Gerät in den **Download-Modus**:

| Gerät | So geht's |
|---|---|
| T-Deck / T-Deck Plus | Trackball gedrückt halten, Reset drücken, Trackball loslassen |
| T-Deck Pro | Seitentaste (BOOT) gedrückt halten, Reset drücken, loslassen |
| T-Embed | Drehknopf gedrückt halten, Reset drücken, loslassen |
| CYD | Taste **BOOT** gedrückt halten, **RST** drücken, BOOT loslassen |

Fehlt unter Windows der Treiber: Das CYD nutzt meist einen CH340-Chip (Treiber vom Hersteller WCH), die
LilyGO-Geräte brauchen keinen.

### 3.4 Update

**Automatisch (empfohlen):** Ab Version 0.4.1 holt sich das Gerät neue Versionen selbst von GitHub.
30 Sekunden nach dem Verbinden mit dem WLAN und danach **zu jeder vollen Stunde** schaut es nach (solange
die Uhrzeit aus dem Netz noch fehlt: stündlich ab dem Start). Läuft gerade ein Durchgang, wird direkt danach
geprüft. Gibt es eine neuere Version, lädt es nur das Programm (`…-ota.bin`), startet neu und behält
**WLAN, FRN-Konto und alle Einstellungen**. Ab **0.4.15** lädt es nur noch über eine **geprüfte HTTPS-Verbindung**: Das Zertifikat von
GitHub wird gegen fest eingebaute Wurzelzertifikate geprüft (Sectigo/USERTrust, DigiCert, ISRG). Passt es nicht, bricht das Update mit
einer Meldung ab, statt ein fremdes Image zu laden. Unter **Einstellungen → Update & Version** stehen die eigene Version, der
letzte Stand und der Knopf **Jetzt prüfen**; *Automatisch: Aus* schaltet das selbstständige Laden ab.
Vorabversionen (z. B. `v0.4.1-test4`) werden nicht automatisch verteilt.

> Wer noch eine Version **vor 0.4.1** hat, findet unter *Einstellungen* weder *Update* noch *WLAN-Signal*.
> Dann einmal das volle Image einer aktuellen Version an 0x0 aufspielen; ab da läuft alles von selbst.

**Von Hand, ohne Datenverlust:** Das volle Image an 0x0 überschreibt auch den Speicher der Einstellungen –
danach müssen WLAN und FRN-Konto neu eingetragen werden. Wer die Einstellungen behalten will:

1. Beim [Release](https://github.com/dhartmann1979/N8-WalkiTalki/releases/latest) die Datei
   `n8-walkitalki-<gerät>-ota.bin` laden (T-Deck: `…-tdeck-ota.bin`, T-Deck Plus: `…-tdeck-plus-ota.bin`).
2. Im ESP Web Flasher verbinden, **nicht** *Erase Flash* drücken.
3. Als Adresse **0x10000** eintragen (nicht 0x0), die Datei wählen und **Program**.

Danach startet das Gerät mit allen bisherigen Einstellungen. Zusätzlich lassen sich die Einstellungen vorher
auf die SD-Karte sichern (Kapitel 9.2).

> Bis einschließlich 0.4.4 konnte die Prüfung bei *Suche nach Updates …* stehen bleiben oder mit
> *SSL – Memory allocation failed* abbrechen (zu wenig interner Speicher für Task und TLS). Ab **0.4.5** ist das behoben – wer davor ist, spielt 0.4.5 einmal von Hand als
> `…-ota.bin` an 0x10000 auf (siehe unten), danach geht es automatisch.

**Wenn das Autoupdate nicht klappt:** Unter **Einstellungen → Update & Version** steht nach *Jetzt prüfen*
jede Stufe (*Frage github.com …*, *Frage GitHub-API …*, *Lade … %*) und bei einem Fehler genau, an welcher
Stelle es hängt, z. B. *keine Antwort seit 60 s bei „Frage github.com …“*, *github.com nicht erreichbar*, *Download-Server antwortet 403*
oder *Verbindung bei 40 % abgebrochen – WLAN zu schwach?*. Diesen Text bitte bei Fehlermeldungen mitschicken.

> Beim CYD hat sich mit 0.4.1 die Aufteilung des Speichers geändert (Platz für das Autoupdate). Einmal muss
> deshalb das volle Image an 0x0, danach geht es automatisch.

### 3.5 Selbst bauen

Wer selbst bauen möchte, braucht [PlatformIO](https://platformio.org):

```bash
pip install platformio
pio run -e tdeck -t upload    # tdeck-plus, tdeck-pro, tembed, cyd28, cyd28-mic, cyd35
pio device monitor            # Ausgabe ansehen
```

### 3.6 Vorschau: die neue Rust-Firmware

Die Firmware wird gerade in **Rust** neu gebaut, mit einer neuen Oberfläche in **Slint**. Sie sieht aus wie
gewohnt – gleiche Farbprofile, Funkgerät-Designs und Seiten –, ist aber von Grund auf neu geschrieben.
Ab 0.5.0 liegt jedem Release eine **Vorschau für T-Deck und T-Deck Plus** bei:

| Datei | Inhalt |
|---|---|
| `n8-walkitalki-rust-tdeck.bin` / `…-tdeck-plus.bin` | volles Image für **0x0** (löscht die Einstellungen) |
| `n8-walkitalki-rust-tdeck-ota.bin` / `…-tdeck-plus-ota.bin` | nur das Programm für **0x10000** |

<p align="center"><img src="../../rust/screenshots/tdeck-funk.png" alt="Rust-Vorschau: Funk-Ansicht"> <img src="../../rust/screenshots/tdeck-einstellungen.png" alt="Rust-Vorschau: Einstellungen"></p>

**Was die Vorschau kann:** Funk-Ansicht in allen Designs, Chat, Stationen, Raumwahl, DTMF-Tasten, alle
Einstellungsseiten mit Suche, Bildschirmtastatur, Touch, Tastatur und Trackball (hoch/runter blättert,
links/rechts wechselt die Seite). Farbprofil, Design, Helligkeit, Drehung und PTT-Taste wirken sofort und
werden gespeichert – an denselben Stellen wie bei der normalen Firmware, sie liest also deren Einstellungen.

**Was noch fehlt:** WLAN, FRN-Verbindung, Ton, Autoupdate und SD-Karte. Zum Funken bleibt deshalb die normale
Firmware die richtige. Die Vorschau holt sich **keine Updates**; zurück geht es von Hand:

1. Am sichersten das volle Image der normalen Firmware an **0x0** (löscht die Einstellungen) oder
2. das `n8-walkitalki-tdeck-ota.bin` der normalen Firmware an **0x10000**.

> Das `…-ota.bin` an 0x10000 landet im ersten Programm-Bereich. Hat das Gerät zuletzt per Autoupdate in den
> zweiten Bereich geschrieben, startet es weiter von dort und die neue Datei bleibt ungenutzt. Dann hilft nur das
> volle Image an 0x0.

Rückmeldungen zur Vorschau – vor allem, ob sich die Oberfläche flüssig anfühlt – bitte als
[Issue](https://github.com/dhartmann1979/N8-WalkiTalki/issues).

---

## 4. Erste Einrichtung

### 4.1 Demo-Betrieb

Nach dem ersten Start ist noch nichts eingetragen. Das Gerät zeigt **Demo-Daten**: Stationen, die sprechen,
einen Pegel und Chat-Nachrichten. So lässt sich alles ausprobieren. Oben erscheint der Hinweis, WLAN und
FRN-Konto einzutragen. Sobald ein FRN-Konto gespeichert ist, verschwinden die Demo-Daten.

### 4.2 WLAN

<p align="center"><img src="../../screenshots/tdeck-wlan.png" alt="WLAN einrichten"></p>

1. In der Kopfzeile auf das **Zahnrad** (Einstellungen) gehen und **Netz & WLAN** öffnen.
2. **Suchen** antippen. Nach ein paar Sekunden stehen die gefundenen Netze in der Liste darunter.
   Ein Netz auswählen trägt den Namen ein. Man kann den Namen auch von Hand schreiben.
3. Das **WLAN-Passwort** eingeben.
4. Weiter unten bei *FRN-Konto* auf **Speichern und verbinden** – das speichert WLAN und Konto zusammen.

In der Statusleiste steht danach kurz *WLAN … verbunden*. Kurz darauf stimmt auch die Uhr.

### 4.3 FRN-Konto

<p align="center"><img src="../../screenshots/tdeck-konto.png" alt="FRN-Konto eintragen"></p>

| Feld | Bedeutung | Beispiel |
|---|---|---|
| Server | Adresse des FRN-Servers | `frn.example.org` |
| Port | Port des Servers | `10024` |
| E-Mail | E-Mail des FRN-Kontos | |
| Passwort | Passwort des FRN-Kontos | |
| Rufzeichen | so erscheint man bei den anderen | `DO1ABC` |
| Name | Vorname | `Daniel` |
| Ort | Ort, gern mit Locator | `Minden - JO42` |
| Land | Land auf Englisch | `Germany` |
| Band / Beschreibung | z. B. `PMR`, `CB` oder `PC Only` | `PC Only` |
| Raum | Raum nach der Anmeldung | `Test` |

**Speichern und verbinden** speichert alles im Gerät und meldet sich an. In der Statusleiste steht dann
**FRN Verbunden**, rechts der Raum.

Klappt es nicht, steht dort der Grund:

- *falsches Passwort* oder *gesperrt*: Das Gerät versucht es **nicht** dauernd neu, sondern wartet, bis die
  Zugangsdaten geändert und erneut gespeichert sind.
- *Server nicht erreichbar*: Das Gerät versucht es selbst wieder – zuerst nach 3 Sekunden, dann immer
  seltener, höchstens einmal pro Minute. Nennt der Server einen Ersatz-Server, wechselt es abwechselnd dorthin.

### 4.4 Texte eingeben

- **T-Deck, T-Deck Pro**: mit der eingebauten Tastatur.
- **CYD und andere Touch-Geräte ohne Tastatur**: Beim Antippen eines Feldes erscheint eine
  **Bildschirmtastatur**. Die Seite rückt nach oben, damit das Feld sichtbar bleibt. Der Haken schließt sie.
- **T-Embed**: Feld mit dem Drehknopf auswählen und **kurz drücken** – die Bildschirmtastatur erscheint.
  **Drehen** wählt die Taste, **drücken** tippt sie. Der **Haken** unten rechts beendet die Eingabe.

<p align="center"><img src="../../screenshots/tembed-tastatur.png" alt="Bildschirmtastatur am T-Embed"></p>

<p align="center"><img src="../../screenshots/cyd-tastatur.png" alt="Bildschirmtastatur am CYD"></p>

---

## 5. Die Oberfläche

<p align="center"><img src="../../screenshots/tdeck-funk.png" alt="Funk-Ansicht beim Empfang"></p>

### 5.1 Kopfzeile

| Knopf | Funktion |
|---|---|
| N8-Logo | – |
| Sendemast | **Funk** – das Funkgerät mit PTT |
| Sprechblasen | **Chat** – nur mit Tastatur oder wenn eingeschaltet; die rote Zahl zählt ungelesene Nachrichten |
| Personen | **Stationen** im Raum |
| Zahnrad | **Einstellungen** |
| Balken | **WLAN-Signal** (die Zahl in dBm steht unter *Einstellungen → Netz & WLAN*): 4 grün = sehr gut (über -60 dBm), 3 grün = gut, 2 gelb = mäßig, 1 rot = schwach (unter -80 dBm; dann können auch Updates und Ton aussetzen); grau mit rotem Strich = kein WLAN |
| Ein/Aus (rot) | Display aus- und wieder einschalten (das Gerät bleibt verbunden) |

<p align="center"><img src="../../screenshots/tdeck-offline.png" alt="Ohne WLAN"></p>

### 5.2 Statusleiste

Darunter steht die Verbindung zum FRN-Server (grüner Punkt = verbunden) und der aktuelle Raum.
Meldungen wie *WLAN verbunden* oder *Server nicht erreichbar* erscheinen hier kurz als Hinweis.

### 5.3 Das Funkgerät

- **LED-Leiste**: **RX** (blau) bei Empfang, **TX** (magenta) beim Senden, **NET** bei bestehender Verbindung,
  **BT** ist für Bluetooth vorgesehen.
- **Uhr** rechts oben. Bis die Zeit aus dem Internet da ist, zeigt sie die Laufzeit seit dem Einschalten.
- **Raum** (antippen zum Wechseln), Zahl der **Stationen** (ST) und **Akku** in Prozent.
- **Display**:
  - Pfeil nach unten = Empfang, Pfeil nach oben = Senden,
  - **Rufzeichen** und Laufzeit des Durchgangs,
  - **Name und Ort**,
  - **Pegel** als LED-Kette: grün = normal, gelb = laut, rot = zu laut.
- Spricht niemand, steht dort **BEREIT** und wer zuletzt gesprochen hat und wann.

Daneben (quer) bzw. darunter (hochkant) sitzt ein zweites Gehäuse im selben Design: oben die
**Betriebsart**, darunter ein **Oszilloskop** mit der **PTT-Taste** in der Mitte. Beim Empfang läuft die
Kurve blau, beim Senden magenta mit – sie zeigt den echten Ton, der gerade gespielt bzw. aufgenommen wird.
In Ruhe steht eine flache Linie; dann wird auch nichts nachgezeichnet.

<p align="center"><img src="../../screenshots/tdeck-bereit.png" alt="Bereit"> <img src="../../screenshots/tdeck-senden.png" alt="Senden"></p>

### 5.4 Größe und Ausrichtung

Die Oberfläche richtet sich nach dem Display: hochkant, quer oder sehr flach. Schriften, Abstände und
Knöpfe wachsen mit. Auf sehr flachen Displays (T-Embed) sitzt alles in einer Zeile, die PTT-Taste entfällt.

| Hochkant 240×320 | Hochkant 320×480 | Sehr flach 320×170 |
|---|---|---|
| <img src="../../screenshots/cyd-240x320.png" width="180"> | <img src="../../screenshots/cyd-320x480.png" width="180"> | <img src="../../screenshots/tembed-320x170.png" width="260"> |

---

## 6. Funken

### 6.1 Senden

| Gerät | Senden |
|---|---|
| alle mit Touch | große **PTT-Taste** gedrückt halten |
| T-Deck / T-Deck Plus | Trackball **drücken und halten**, wenn die PTT-Taste ausgewählt ist (auf der Funk-Seite immer) |
| T-Embed | Drehknopf **gedrückt halten** – auf jeder Seite |
| CYD | zusätzlich Taste **BOOT** gedrückt halten |
| T-Deck Pro | zusätzlich **Seitentaste** gedrückt halten |
| alle | eine selbst gewählte **PTT-Taste** (Kapitel 6.2) |

Loslassen beendet das Senden. Das Gerät fragt beim Server an, ob es senden darf. Ist der Kanal frei, leuchtet
**TX** und das Display zeigt das eigene Rufzeichen und den Pegel.

**Tipps**

- Erst drücken, kurz warten, dann sprechen – so geht der Anfang nicht verloren.
- Etwa eine Handbreit Abstand zum Mikrofon. Der Pegel sollte beim Sprechen bis in den **gelben** Bereich gehen,
  aber selten rot werden. Sonst in den Einstellungen unter **Audio → Mikrofon** anpassen.
- Nach dem Loslassen kurz Pause lassen, damit andere antworten können.

### 6.2 PTT auf eine Taste legen

<p align="center"><img src="../../screenshots/tdeck-ptt-einstellung.png" alt="PTT-Taste anlernen"> <img src="../../screenshots/tdeck-ptt-taste.png" alt="Funk-Seite mit PTT-Taste"></p>

Unter **Einstellungen → PTT & Tasten** lässt sich das Senden auf eine Taste legen:

1. **Anlernen** antippen.
2. Innerhalb von 10 Sekunden die gewünschte Taste drücken: eine Taste der **Tastatur** (z. B. die
   Leertaste) oder einen **Taster an einem GPIO**. *Esc* bricht ab.
3. Die Meldung zeigt die neue Belegung, sie wird gespeichert.

Für Hardware-Tasten wählt man darunter den **Modus**:

| Modus | Verhalten |
|---|---|
| **Halten** (Voreinstellung) | Senden, solange die Taste gedrückt ist |
| **Umschalten** | einmal drücken = Senden an, nochmal drücken = aus |

| Taste | Modus |
|---|---|
| Tastatur T-Deck / T-Deck Plus | immer **Umschalten** (die Tastatur meldet kein Loslassen) |
| Tastatur T-Deck Pro | wählbar |
| GPIO-Taster | wählbar |
| eingebaute PTT (Drehknopf T-Embed, BOOT/Seitentaste) | wählbar |

Mögliche GPIOs (Taster zwischen Pin und **GND**, der Pull-up ist im Chip eingeschaltet):

| Gerät | GPIO |
|---|---|
| T-Deck / T-Deck Plus | 0 (Trackball drücken – der Trackball wählt dann nichts mehr aus) |
| T-Deck Pro | 0 (Seitentaste) |
| T-Embed | 43, 44 (UART-Stecker); der Drehknopf ist ohnehin PTT |
| CYD 2,8" | 0 (BOOT), 22, 27 (Stecker CN1/P3; nicht beim Image mit Mikrofon) |
| CYD 3,5" | 0 (BOOT) |

Ist eine Taste belegt, **verschwindet die PTT-Taste auf dem Display**. Das Oszilloskop zeigt dann auf der ganzen
Fläche den Ton live, unten steht die belegte Taste; beim Senden leuchtet dieser Hinweis rot. Beim Tippen in ein
Eingabefeld (z. B. Chat) gehört die Taste dem Text, nicht dem Senden.

**Löschen** in denselben Einstellungen gibt die Taste wieder frei, die PTT-Taste auf dem Display kommt zurück.

### 6.3 Empfangen

Spricht jemand im Raum, leuchtet **RX**, das Display zeigt Rufzeichen, Name und Ort. Der Ton beginnt nach
etwa 0,4 Sekunden – dieser Vorlauf (Stream-Puffer) fängt kurze Aussetzer im WLAN ab. Reißt der Strom
doch ab, wartet das Gerät kurz 0,3 s Vorrat ab, statt zu knacksen. Beim Senden puffert es bis zu 2 s
(CYD 0,75 s), wenn das WLAN kurz hängt; über USB meldet es alle 10 s Belegung und Aussetzer. Die Lautstärke stellt man unter
**Audio → Lautstärke** ein.

### 6.4 Betriebsarten

Der grüne Chip über der PTT-Taste zeigt die Betriebsart. Antippen wechselt der Reihe nach:

| | Betriebsart | Bedeutung |
|---|---|---|
| **QRV** | hören und senden | normaler Betrieb |
| **QRL** | nur hören | PTT ist gesperrt, man hört weiter mit |
| **QRT** | stumm | kein Ton, keine Empfangsanzeige, PTT gesperrt |

<p align="center"><img src="../../screenshots/tdeck-qrl.png" alt="QRL"> <img src="../../screenshots/tdeck-qrt.png" alt="QRT"></p>

Die Betriebsart bleibt nach einem Neustart erhalten.

### 6.5 DTMF-Töne senden

<p align="center"><img src="../../screenshots/tdeck-dtmf.png" alt="DTMF-Tastenfeld"> <img src="../../screenshots/cyd-dtmf.png" alt="DTMF am CYD"></p>

Der Knopf **#** neben der Betriebsart schaltet zwischen PTT-Taste und **DTMF-Tastenfeld** um (0–9, \*, #,
A–D). Ein Tipp auf eine Taste tastet selbst auf, sendet den Ton (150 ms) und lässt danach wieder los.
Mehrere Tasten schnell hintereinander werden als Folge in einem Durchgang gesendet (Pause 100 ms). Leise
ist der Ton auch im eigenen Lautsprecher zu hören. Mit Tastatur (T-Deck) gehen die Ziffern direkt, wenn das
Tastenfeld ausgewählt ist. Gedacht ist das vor allem zum **Prüfen der Tonübertragung**, ohne ins Mikrofon zu
sprechen. Gesendet wird nur in **QRV**; im Demo-Betrieb ist der Ton nur im Lautsprecher zu hören.
Noch einmal **#** antippen bringt die PTT-Taste zurück. Am T-Embed (PTT am Drehknopf) gibt es das
Tastenfeld noch nicht.

### 6.6 Raum wechseln

<p align="center"><img src="../../screenshots/tdeck-raum.png" alt="Raum wählen"></p>

Auf der Funk-Seite die **Raum-Zeile** antippen (oder mit Trackball/Drehknopf auswählen und drücken).
Es erscheinen die Räume des Servers, der aktuelle mit Haken. Ein Tipp wechselt hinein. Der Raum wird
gespeichert und gilt auch nach dem Neustart.

---

## 7. Chat

<p align="center"><img src="../../screenshots/tdeck-chat.png" alt="Chat"></p>

Im Chat schreibt man Textnachrichten an alle im Raum. Eigene Nachrichten stehen rechts, die der anderen links
mit Rufzeichen und Uhrzeit.

**Wann der Chat erscheint** (Einstellung *Chat*):

| Einstellung | Verhalten |
|---|---|
| Automatisch | sichtbar, sobald eine Tastatur da ist (Standard). Das T-Deck prüft alle zwei Sekunden |
| Immer an | immer sichtbar; auf Touch-Geräten schreibt man mit der Bildschirmtastatur |
| Aus | nie sichtbar |

Auf der Chat-Seite ist das Eingabefeld gleich ausgewählt: tippen und **Enter**. Neue Nachrichten, die man
nicht gesehen hat, zählt die rote Zahl an der Sprechblase.

---

## 8. Stationen

<p align="center"><img src="../../screenshots/tdeck-stationen.png" alt="Stationen"></p>

Alle Stationen im Raum mit Rufzeichen, Name und Ort. Rechts der Zustand:

| Zeichen | Bedeutung |
|---|---|
| Lautsprecher | spricht gerade |
| grüner Punkt | da |
| gelber Punkt | abwesend |
| roter Punkt | stumm geschaltet |

---

## 9. Einstellungen

<p align="center"><img src="../../screenshots/tdeck-einstellungen.png" alt="Übersicht der Einstellungen"> <img src="../../screenshots/tdeck-audio.png" alt="Seite Audio"></p>

Die Einstellungen sind seit 0.4.9 **genau so aufgebaut wie im N8-Client auf dem Smartphone**:

- **Übersicht**: oben ein Suchfeld (*Einstellung suchen …*, nur mit Tastatur oder Touch), darunter die
  Gruppen **FUNKBETRIEB** und **SYSTEM** als Karten. Jede Zeile hat eine farbige Kachel, den Namen, darunter
  den aktuellen Stand (z. B. *DO1ADN · Daniel* oder *Lautstärke 80 % · Mikrofon +30 dB · Test*) und rechts
  einen Pfeil. Antippen (oder mit Trackball/Drehknopf anwählen und drücken) öffnet die Seite.
- **Seite**: oben ein Kopf mit **Zurück-Pfeil**, Kachel, kurzem Hinweis und Titel. Darunter stehen
  **aufklappbare Abschnitte**; ein Tipp auf die Überschrift klappt einen Abschnitt zu oder wieder auf.
- **Regler** zeigen rechts in Akzentfarbe, **wie viel eingestellt ist** (*80 %*, *+30 dB*); beim Mikrofon
  steht darunter, wie viel davon der Mikrofon-Chip und wie viel die Software verstärkt.
- **Umschalter** (z. B. *Halten | Umschalten*, *An | Aus*) zeigen die Wahl als hervorgehobenes Feld.

| Gruppe | Seite | Inhalt |
|---|---|---|
| Funkbetrieb | **Konto & Server** | FRN-Konto (Server … Raum), **Speichern und verbinden** (4.3); **Verbinden**, **Trennen** (9.1) |
| | **Netz & WLAN** | Verbindung mit WLAN, IP-Adresse und **WLAN-Signal** in dBm; WLAN-Name, Passwort, **Suchen** (4.2) |
| | **Audio** | **Schnelltest** (*Ton testen*, 11.1), **Wiedergabe** (Lautstärke in %), **Mikrofon** (Verstärkung in dB, 9.3) |
| | **PTT & Tasten** | **Sendetaste**: Anlernen, Löschen, *Halten* oder *Umschalten* (6.2) |
| | **Darstellung** | **Stilvorlagen** (Farbprofil, Funkgerät), **Chat** (Automatisch, Immer, Aus – Kapitel 7), **Display** (Helligkeit in %, **Ausrichtung** 0°/90°/180°/270°, 9.5) |
| System | **Update & Version** | Version, *Jetzt prüfen*, automatische Updates *An/Aus* (3.4) |
| | **Daten & SD-Karte** | Karte, Platz, Datenbank, *Neu einlesen*, *Formatieren*; *Sichern*, *Wiederherstellen* (9.2) |
| | **Hardware** | Gerät, Prozessor & Speicher, Mikrofon, Akku & Netz (9.4) |
| | **Über** | Version, Projekt, Lizenzen, Impressum, Datenschutz |

Alles wird im Gerät gespeichert und gilt nach dem Neustart weiter.

### 9.1 FRN verbinden und trennen

Unter **Konto & Server** stehen im Abschnitt *Verbindung* die Knöpfe **Verbinden** und **Trennen**.
*Trennen* meldet das Gerät vom FRN-Server ab; es bleibt so lange getrennt, bis *Verbinden* oder
*Speichern und verbinden* getippt wird; nach einem Neustart verbindet es sich wieder von selbst. Die
Statusleiste zeigt FRN dann als getrennt. Das WLAN bleibt verbunden, das Autoupdate läuft weiter.

### 9.2 SD-Karte, Sicherung und Datenbank

<p align="center"><img src="../../screenshots/tdeck-sd.png" alt="SD-Karte"> <img src="../../screenshots/cyd-sd.png" alt="SD-Karte am CYD"></p>

Steckt eine microSD-Karte (FAT32 oder exFAT), zeigt **Daten & SD-Karte** Kartentyp, Größe und belegten
Platz. Alle Dateien des Geräts liegen im Ordner `n8-walkitalki` auf der Karte.

| Knopf | Wirkung |
|---|---|
| **Sichern** | schreibt alle Einstellungen nach `n8-walkitalki/einstellungen.txt` |
| **Wiederherstellen** | liest diese Datei zurück und startet neu |
| **Neu einlesen** | Karte neu suchen, z. B. nach dem Wechseln |
| **Formatieren** | löscht die Karte. Zur Sicherheit zweimal tippen: Beim ersten Mal steht *Wirklich löschen?* auf dem Knopf, nach 5 s ohne zweiten Tipp wird abgebrochen |

> Die Sicherung enthält **WLAN- und FRN-Passwort im Klartext**. Die Karte daher nicht herumliegen lassen.
> Praktisch ist die Sicherung vor einem Update von Hand an 0x0 oder beim Umzug auf ein zweites Gerät.

**Datenbank (T-Deck, T-Deck Plus, T-Deck Pro):** Mit Karte legt das Gerät die SQLite-Datenbank
`n8-walkitalki/n8.db` an. Darin steht jede Station, die gesprochen hat (Rufzeichen, Name und Ort, erster und
letzter Durchgang, Anzahl, Sprechzeit, Avatar-Farbe), und jeder Durchgang mit Zeit, Raum und Dauer –
auch die eigenen. Die Einstellungen zeigen, wie viele Durchgänge und Stationen gespeichert sind und wie
viele davon heute. Am PC lässt sich die Datei z. B. mit *DB Browser for SQLite* öffnen. Ohne Karte läuft
alles wie bisher, nur ohne Statistik. CYD und T-Embed haben für die Datenbank keinen PSRAM; beim CYD gehen
Sichern, Wiederherstellen und Formatieren trotzdem. Der T-Embed hat (noch) keinen Kartenleser.

### 9.3 Mikrofon-Aufbereitung

Seit 0.4.4 bereitet das Gerät den Mikrofonton auf, bevor er an FRN geht:

1. **Tiefpass beim Herunterrechnen** auf 8 kHz (39 Abgriffe): Zischen und Rauschen über 4 kHz werden nicht
   mehr als Klirren in den Sprachbereich gespiegelt.
2. **Hochpass 150 Hz**: nimmt Brummen, Gleichanteil und Griffgeräusche heraus.
3. **Verstärkung** nach dem Regler *Mikrofon*. T-Deck und T-Embed (ES7210): 0 % = 0 dB, 60 % = 30 dB,
   100 % = 50 dB; bis 30 dB macht das der Verstärker im Mikrofon-Chip, darüber wird digital nachgeholfen.
   Bis 0.4.5 stand der Chip fest auf 37,5 dB – normale Sprache übersteuerte damit schon den Wandler und
   klang kratzig, auch wenn sie leise ankam. CYD und T-Deck Pro: 0 % = -3 dB, 60 % = +15 dB, 100 % = +27 dB.
4. **Begrenzer**: Laute Stellen werden weich heruntergeregelt statt abgeschnitten – kein Übersteuern mehr.
5. **Rauschsperre**: In Sprechpausen wird es 12 dB leiser, damit das Grundrauschen nicht durchgeht.

Klingt die Stimme dumpf oder leise, den Regler erhöhen; klingt sie kratzig oder rauscht es stark, den Regler
zurücknehmen und näher ans Mikrofon (beim T-Deck unten neben der Tastatur) sprechen. **Audio → Ton testen**
meldet *Mikrofon übersteuert*, wenn schon am Wandler zu viel ankommt; über USB steht alle 10 s
*übersteuert bisher …*.

**Was der Regler einstellt:** Rechts am Regler steht die Gesamtverstärkung in dB, darunter die Aufteilung,
z. B. *24 dB im Mikrofon-Chip + 0 dB digital (48 %)*. Für normale Sprache passt etwa **+12 dB** (Regler um
25 %); bei leiser Stimme oder großem Abstand mehr.

**Bit-Prüfung (T-Deck, T-Deck Plus, T-Embed):** Die Aufnahmen aus 0.4.8 haben gezeigt, dass das Kratzen nicht
vom Übersteuern kam: Auf der Datenleitung vom Mikrofon-Chip gingen **Bitwechsel verloren** (die Werte klebten
an Zweierpotenzen wie 32, 64, −256). *Ton testen* misst das jetzt: Bei Sprache wechseln die unteren 8 Bit im
Mittel etwa 3,4-mal zwischen Nachbarbits (*Bits sauber*); deutlich darunter (*Bits gestört*, z. B. 1,9) stimmt
die Übergabe nicht. Dann schaltet das Gerät den **Takt zum Mikrofon-Chip auf die andere Flanke** um und bittet
um einen zweiten Test. Nach beiden Tests bleibt die bessere Einstellung gespeichert. Den Stand zeigt
**Hardware → Mikrofon** (*Takt normal/umgedreht*, *Bit-Güte*).

**Abtastrate:** Das Mikrofon wird mit **16 kHz** abgetastet. FRN überträgt Sprache aber immer mit GSM 06.10
bei **8 kHz** (wie alle FRN-Programme); deshalb rechnet das Gerät mit dem Tiefpass aus Schritt 1 auf 8 kHz
herunter. Höhere Raten kann das Protokoll nicht übertragen.

**Aufnahme zum Nachhören:** Steckt eine SD-Karte, legt *Ton testen* zwei Dateien in `n8-walkitalki` ab:
`mikrofon-8k.wav` ist der Ton so, wie er gesendet würde, `mikrofon-roh.wav` kommt unverändert vom Wandler
(16 kHz, Stereo, beide Kanäle). Klingt schon die Rohdatei kratzig, liegt es am Mikrofon oder Wandler,
sonst an der Aufbereitung danach.

### 9.4 Hardware-Infos

<p align="center"><img src="../../screenshots/tdeck-hardware.png" alt="Hardware"> <img src="../../screenshots/cyd-hardware.png" alt="Hardware am CYD 3,5 Zoll"></p>

**System → Hardware** zeigt, was im Gerät steckt, und erneuert die Werte alle 2 Sekunden, solange die Seite
offen ist:

| Abschnitt | Zeilen |
|---|---|
| Gerät | Modell und Build, Display (Größe, Touch, E-Paper), Tastatur, PTT-Taste |
| Prozessor & Speicher | Chip mit Revision, Kernen und Takt, Flash, PSRAM (gesamt, frei), Arbeitsspeicher (frei, kleinster Stand seit dem Start), Laufzeit, Firmware |
| Mikrofon | Wandler und Rate, Kanal, Takt, Verstärkung (Chip + digital), Bit-Güte, übersteuerte Samples |
| Akku & Netz | Akku in %, WLAN mit Signal und Kanal, IP-Adresse, MAC-Adresse, SD-Karte |

Bei Fehlermeldungen hilft ein Bildschirmfoto dieser Seite.

### Farbprofile und Designs

<p align="center"><img src="../../screenshots/designs.png" alt="Alle Funkgerät-Designs"></p>

Die 7 Designs: **N8 Nacht**, **Bernstein-LCD**, **Grün-LCD**, **OLED Schwarz**, **Feldfunk Oliv**,
**Arktis Weiß** und **Röhre & Holz**. Das Farbprofil bestimmt Hintergrund, Kopfzeile und Akzentfarbe,
das Design das Funkgerät selbst. Beides lässt sich frei kombinieren.

<p align="center"><img src="../../screenshots/tdeck-daylight.png" alt="Farbprofil Daylight"></p>

---

### 9.5 Display drehen

<p align="center"><img src="../../screenshots/tdeck-darstellung.png" alt="Ausrichtung in Darstellung"></p>

Unter **Darstellung → Display → Ausrichtung** lässt sich das Bild in 90°-Schritten **im Uhrzeigersinn**
drehen (*0°*, *90°*, *180°*, *270°*). 0° ist die übliche Lage des Geräts. Die Oberfläche baut sich sofort
neu auf und ordnet sich für die neue Lage an: hochkant stehen Funkdisplay und PTT untereinander, quer
nebeneinander, beim flachen T-Embed bleibt nur das Funkdisplay. Touch dreht mit, Trackball und
Drehknopf sind ohnehin richtungslos. Die Wahl bleibt nach dem Neustart erhalten und steht in der
SD-Sicherung. Das Display dreht im Controller selbst, das kostet keine Rechenzeit; am E-Paper (T-Deck Pro)
wird nach dem Drehen einmal komplett neu gezeichnet.

<p align="center"><img src="../../screenshots/tdeck-hochkant.png" alt="T-Deck hochkant"> <img src="../../screenshots/tdeck-hochkant-chat.png" alt="Chat am T-Deck hochkant"> <img src="../../screenshots/cyd-quer.png" alt="CYD 2,8 quer"></p>
<p align="center"><img src="../../screenshots/tembed-cc1101-quer.png" alt="T-Embed CC1101 quer"></p>

### 9.6 Impressum & Datenschutz

Unter **Einstellungen → Über** stehen nach Version und Lizenzen das **Impressum** (Dennis Prohl · Die N8schicht,
info(at)auf-der-nachtschicht.de) und die **Datenschutzerklärung** des Geräts: WLAN-Zugang, FRN-Konto und Einstellungen bleiben
auf dem Gerät und in der Sicherung auf deiner SD-Karte; Verbindungen gibt es nur zum eingetragenen FRN-Server, zu Zeitservern
und für Updates zu GitHub. Für die FRN-Server ist deren Betreiber verantwortlich – N8-Systeme zeigen dessen Angaben unter
`/impressum` und `/datenschutz`.

<p align="center"><img src="../../screenshots/cyd-ueber.png" alt="Über: Impressum und Datenschutz"></p>

## 10. Die Geräte im Einzelnen

### T-Deck und T-Deck Plus

- **Touch**, **Tastatur** und **Trackball**. Trackball rollen wählt Knöpfe aus (Rahmen in Akzentfarbe),
  drücken löst aus, auf der PTT-Taste drücken und halten sendet. Die Seite scrollt dabei mit, in der
  Stationsliste geht der Trackball von Station zu Station.
- Lange Seiten (Stationen, Chat, Einstellungen) mit dem **Finger wischen**, um zu scrollen.
- Lautsprecher und Mikrofon eingebaut.
- Der Chat erscheint, sobald die Tastatur erkannt wird. Steckt man sie ab, verschwindet er.
- Der Plus hat zusätzlich GPS und einen größeren Akku – für das N8-WalkiTalki macht das keinen Unterschied.

### T-Deck Pro

<p align="center"><img src="../../screenshots/tdeckpro-epaper.png" alt="T-Deck Pro" width="200"></p>

- **E-Paper**: Ein neues Bild braucht rund eine halbe Sekunde. Das Gerät fasst Änderungen zusammen und frischt
  höchstens zweimal pro Sekunde auf. Alle 40 Bilder kommt einmal ein komplettes Bild (es blinkt kurz) – das
  entfernt Schatten. Die Oberfläche ist schwarz-weiß; Farbprofile und Designs wirken sich kaum aus.
- **Tastatur**: Buchstaben direkt. **Alt** (dritte Reihe, ganz links) und dann eine Taste ergibt Zahlen und
  Zeichen: z. B. Alt+W = `1`, Alt+E = `2`, Alt+P = `@`, Alt+M = `.`, Alt+N = `,`. **Umschalt** schreibt den
  nächsten Buchstaben groß. Rücktaste und Enter wie gewohnt.
- **Seitentaste** (BOOT) gedrückt halten sendet.
- **Akku** über den Ladestands-Chip.
- **Ton** nur bei der Ausführung mit Lautsprecher. Bei der 4G-Ausführung belegt das Modem diese Pins.

### T-Embed

<p align="center"><img src="../../screenshots/tembed-320x170.png" alt="T-Embed" width="300"></p>

- **Drehknopf**: drehen wählt aus, kurz drücken löst aus, **gedrückt halten sendet** (ab 0,3 s).
- Kein Touch, keine Tastatur: Texte wie WLAN-Passwort und FRN-Konto tippt man mit der **Bildschirmtastatur**
  (Feld auswählen, kurz drücken, Tasten mit dem Drehknopf wählen, Haken zum Beenden). Das dauert etwas, ist aber
  nur einmal nötig.
- **LED-Ring**: blau bei Empfang, magenta beim Senden.
- Lautsprecher und Mikrofon wie beim T-Deck.
- **Zwei Ausführungen, ein Image:** Das ältere T-Embed und das neuere **T-Embed CC1101** (mit Funkmodul,
  Ladechip und Seitentaste) haben andere Pins für Display, Drehknopf und Ton. Die Firmware erkennt beim Start,
  welches Gerät es ist (am Ladechip auf I2C) – `n8-walkitalki-tembed.bin` passt für beide. Beim CC1101
  sendet zusätzlich die **Seitentaste**, solange sie gedrückt ist; der Akkustand kommt vom Ladechip, das
  Mikrofon ist ein PDM-Mikrofon. *Hardware* in den Einstellungen zeigt, welche Ausführung erkannt wurde.
  Bis 0.4.9 kannte die Firmware nur das ältere Gerät; am CC1101 blieb das Display schwarz.
- Beim **CC1101** steht das Bild **hochkant** (170×320), so wie man das Gerät hält; das WLAN-Symbol in der
  Kopfzeile entfällt dort aus Platzgründen (Signal unter *Netz & WLAN*).
- **SD-Karte** (ab 0.4.12): Beim CC1101 sitzt der Kartenleser am selben SPI-Bus wie das Display (CS 13),
  beim älteren T-Embed an einem eigenen Bus (CS 39). Bis 0.4.11 wurde am T-Embed keine Karte erkannt.

<p align="center"><img src="../../screenshots/tembed-cc1101.png" alt="T-Embed CC1101 hochkant"> <img src="../../screenshots/tembed-cc1101-einstellungen.png" alt="Einstellungen am T-Embed CC1101"></p>

### CYD 2,8" und 3,5" („Cheap Yellow Display")

- **CYD 2,8"** = ESP32-2432S028R mit resistivem Touch (Stift oder Fingernagel geht am besten).
- **CYD 3,5"** = ESP32-3248S035**C** mit kapazitivem Touch. Die Ausführung mit resistivem Touch (…035**R**)
  wird noch nicht unterstützt.
- **Lautsprecher**: einen kleinen Lautsprecher (8 Ω, 0,5–1 W) an den Stecker **SPEAK** anschließen.
- **Mikrofon**: hat das CYD nicht. Beim Drücken von PTT erscheint *Kein Mikrofon*, Hören geht trotzdem.
  Beim 2,8" lässt sich ein I2S-Mikrofon **INMP441** nachrüsten (Image `cyd28-mic`):

  | INMP441 | CYD 2,8" |
  |---|---|
  | VDD | 3,3 V |
  | GND und L/R | GND |
  | SCK | GPIO 22 |
  | WS | GPIO 27 |
  | SD | GPIO 35 |

  Ob L/R an GND oder an 3,3 V hängt, ist egal: Die Software nimmt selbst den Kanal, auf dem Ton ankommt.

- **RGB-LED** auf der Rückseite: blau bei Empfang, rot beim Senden.
- **BOOT-Taste** gedrückt halten sendet.
- Keine Akku-Anzeige.
- Das CYD hat wenig Arbeitsspeicher (kein PSRAM). Die Puffer sind deshalb kleiner als bei den anderen Geräten.

---

## 11. Wenn etwas nicht stimmt

### 11.1 Häufige Probleme

| Problem | Lösung |
|---|---|
| Nach dem Flashen bleibt das Display schwarz | Image an der falschen Adresse: Der Flasher schlägt 0x1000 vor, richtig ist **0x0** (3.2) |
| PC findet das Gerät nicht | Download-Modus (3.3), anderes USB-Kabel (manche laden nur), Treiber beim CYD |
| Display bleibt dunkel | Ein/Aus-Knopf oben rechts antippen; Helligkeit prüfen |
| *WLAN … verbinde* bleibt stehen | Name und Passwort prüfen; nur 2,4-GHz-WLAN geht |
| *Server nicht erreichbar* | Server und Port prüfen; das Gerät versucht es selbst weiter |
| *falsches Passwort* | Zugangsdaten korrigieren, **Speichern und verbinden** |
| Andere hören mich nicht | Betriebsart **QRV**? Pegel beim Sprechen sichtbar? **Audio → Mikrofon** erhöhen |
| Andere hören mich verzerrt oder kratzig | **Audio → Ton testen**: meldet es *Bits gestört*, stellt das Gerät den Takt selbst um – noch einmal testen. Sonst **Audio → Mikrofon** verringern (9.3) |
| Autoupdate klappt nicht | Text unter **Update & Version** ansehen (3.4); bis dahin das `…-ota.bin` an 0x10000 von Hand |
| SD-Karte wird nicht erkannt | FAT32/exFAT? Fest eingesteckt? **Neu einlesen**; sonst **Formatieren** |
| Ich höre nichts | **Audio → Ton testen**: Piept es? Dann liegt es an der Verbindung, nicht am Lautsprecher. Im Demo-Betrieb gibt es keinen Empfangston. Betriebsart nicht **QRT**? Beim CYD Lautsprecher an SPEAK? |
| Mikrofon prüfen | **Audio → Ton testen**: Nach dem Piepen 3 s sprechen. Die Meldung nennt die Spitze; *keine Daten* oder *nur Stille* bitte mit der USB-Ausgabe melden |
| Empfang stottert | WLAN-Empfang verbessern; der Vorlauf von 0,4 s fängt nur kurze Aussetzer ab |
| Chat fehlt | Tastatur richtig gesteckt? Sonst **Chat: Immer an** |
| *Kein Mikrofon* | CYD hat keins (Kapitel 10) |

### 11.2 Bild, Farben oder Touch falsch

Die Displays gibt es in leicht unterschiedlichen Ausführungen. Wenn das Bild gespiegelt, auf dem Kopf oder
in Negativfarben erscheint, lässt sich das beim Selbstbauen in `platformio.ini` unter `build_flags` anpassen:

| Gerät | gespiegelt / gedreht | Farben invertiert | Rot und Blau vertauscht |
|---|---|---|---|
| T-Deck | `-DTDECK_MADCTL=0xA0` (180° gedreht) | `-DTDECK_INVERT=0` | – |
| CYD | `-DCYD_MADCTL=0x88` (180°) oder `0x08` | `-DCYD_INVERT=1` | `-DCYD_MADCTL=0x40` |
| T-Embed | `-DTEMBED_MADCTL=0x60` | `-DTEMBED_INVERT=0` | – |

Trifft der Touch am CYD 2,8" daneben, helfen `-DCYD_TOUCH_X_MIN=…`, `…_X_MAX`, `…_Y_MIN`, `…_Y_MAX`.

Am besten aber: als **Issue auf GitHub** melden, mit Foto und Gerätebezeichnung. Dann wird es für alle behoben.

### 11.3 Serielle Ausgabe

Beim Start schreibt das Gerät über USB, was es gefunden hat, z. B.:

```
Ton: ES7210 bereit, Takte 0x00, Format 0x60, Verstärkung 10 10 1E 1E
Ton: Lautsprecher an, Mikrofon an (ES7210)
N8-WalkiTalki auf T-Deck (320x240), Tastatur: ja, FRN
```

Solange das Mikrofon läuft, kommt alle 10 Sekunden eine Zeile wie
`Mikrofon: Spitze links 0 %, rechts 23 %, benutzt rechts`. Steht dort auf beiden Seiten 0, kommt vom
Mikrofon nichts an.

Ansehen mit `pio device monitor` oder im ESP Web Flasher unter **Console** (115200 Baud).
Diese Zeilen helfen bei jeder Fehlermeldung.

### 11.4 Alles zurücksetzen

Zum Löschen aller Einstellungen im ESP Web Flasher **Erase Flash** ausführen und danach das Image neu
aufspielen. Danach startet das Gerät wieder im Demo-Betrieb.

---

## 12. Technik

### 12.1 Aufbau

| Teil | Aufgabe |
|---|---|
| Oberfläche (LVGL 9) | läuft auf Kern 1, zeichnet nur, was sich ändert |
| Netzwerk-Task | WLAN, Uhrzeit, TCP-Verbindung zum FRN-Server – auf Kern 0 |
| Ton-Tasks | Lautsprecher und Mikrofon – auf Kern 0 |
| FRN-Protokoll | Anmeldung, Räume, Stationen, Chat, Sprache – ohne Geräte-Code, mit Tests |
| Geräte-Schicht | je Gerät eine Datei für Display, Touch, Tasten, Akku, LEDs und Ton |

### 12.2 Sprache

FRN überträgt Sprache mit **GSM 06.10** bei 8 kHz. Ein Paket enthält 10 GSM-Rahmen (325 Byte) und damit
200 ms Sprache. Der Codec ist die bewährte *libgsm* der TU Berlin; geprüft wird er gegen dieselben
Referenzdaten wie im N8-Client. Mikrofone, die nur höhere Raten können, laufen mit 16 kHz; das Gerät rechnet
mit einem Tiefpass auf 8 kHz herunter und bereitet den Ton danach auf (Kapitel 9.3).

### 12.3 Bildrate

Die Displays hängen am SPI-Bus. Ein komplettes Bild (320×240) dauert rund 31 ms. Im Betrieb ändern sich aber nur
kleine Bereiche – Pegel, LEDs, Laufzeit. Diese zeichnet LVGL alle 16 ms neu, die Übertragung läuft per DMA im
Hintergrund. So wirkt die Anzeige flüssig wie 60 Bilder pro Sekunde. Beim E-Paper gilt das nicht (Kapitel 10).

### 12.4 Gespeicherte Daten

WLAN-Passwort und FRN-Passwort liegen **unverschlüsselt** im Flash des Geräts. Wer das Gerät in die Hand
bekommt, kann sie auslesen. Vor dem Weitergeben deshalb **Erase Flash** ausführen (11.4).
Dasselbe gilt für die Sicherung auf der SD-Karte (`n8-walkitalki/einstellungen.txt`).

### 12.5 Umbau auf Rust

Seit 0.5.0 entsteht die Firmware neu in Rust (Plan und Stand: `docs/rust/plan.md`):

| Teil | Ort | Stand |
|---|---|---|
| FRN-Protokoll und GSM-Codec | `crates/n8-core` | fertig, bitgenau gegen dieselben Referenzdaten geprüft |
| Oberfläche (Slint) | `crates/n8-ui` | fertig, mit PC-Simulator (`cargo run --features sim --bin n8-sim`) |
| Firmware (ESP-IDF) | `firmware/` | Display, Touch, Tastatur, Trackball, Einstellungen – Vorschau für T-Deck |
| WLAN, FRN, Ton | | folgt |
| Autoupdate, SD-Karte, weitere Geräte | | folgt |

Die Oberfläche zeichnet Zeile für Zeile direkt ins Display (per DMA) und nur die Bereiche, die sich geändert
haben. Erst wenn alles wie bisher funktioniert, wird die Rust-Firmware zur normalen Firmware.

---

## 13. Begriffe

| Begriff | Bedeutung |
|---|---|
| **FRN** | FreeRadioNetwork – verbindet Funk und Internet in Räumen auf FRN-Servern |
| **Raum** | Gesprächsgruppe auf einem FRN-Server; man hört alle im selben Raum |
| **PTT** | Push-to-talk, die Sendetaste |
| **RX / TX** | Empfang / Senden |
| **QRV** | Funkabkürzung: bereit, hören und senden |
| **QRL** | Funkabkürzung: beschäftigt – hier: nur hören |
| **QRT** | Funkabkürzung: Betrieb eingestellt – hier: stumm |
| **Rufzeichen** | eigener Name im Funk, z. B. DO1ABC |
| **GSM 06.10** | Sprach-Codec, mit dem FRN Sprache überträgt |
| **SSID** | Name des WLANs |
| **NTP** | Protokoll, mit dem das Gerät die Uhrzeit aus dem Internet holt |
| **E-Paper** | stromsparendes Display wie bei E-Book-Readern; langsam beim Neuzeichnen |
| **CYD** | „Cheap Yellow Display": günstige ESP32-Platinen mit Display, meist mit gelber Platine |
| **Image** | die Firmware-Datei zum Aufspielen |

---

N8-WalkiTalki steht unter der GNU GPL v3. Verwendete fremde Bestandteile und ihre Lizenzen:
siehe [THIRD_PARTY_NOTICES.md](../../../THIRD_PARTY_NOTICES.md).
