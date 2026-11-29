# N8-WalkiTalki: günstige Boards mit Lautsprecher und Mikrofon

Stand: 29.11.2026. Preise sind grobe Richtwerte in EUR (Hersteller-Shop bzw. AliExpress, ohne Versand/Zoll) und schwanken stark. Vor dem Kauf bitte aktuell prüfen.

Alle Kandidaten haben WLAN (ESP32 bzw. ESP32-S3). Für Push-to-Talk mit Opus/Codec2 ist ein **ESP32-S3 mit PSRAM** klar zu empfehlen.

## Top-Empfehlungen

| # | Gerät | ca. Preis | Display | Audio (Mic / Codec / Verstärker) | Eingabe | Aufwand für N8-WalkiTalki |
|---|---|---|---|---|---|---|
| 1 | **M5Stack Cardputer-Adv** (ESP32-S3) | 30–35 € | 1,14" 240×135 | ES8311 Codec, MEMS-Mic, NS4150B Amp + Lautsprecher, 1750 mAh Akku | **echte Tastatur** (56 Tasten) | Gering bis mittel. Kleines Querformat-Layout, Chat sofort möglich (Tastatur). Sehr guter Preis pro Funktion. |
| 2 | **M5Stack StickS3** (ESP32-S3, 8 MB PSRAM) | 20–25 € | 1,14" 135×240 | ES8311 Codec, MEMS-Mic, Amp + Lautsprecher, Akku | 2–3 Tasten | Gering. Ideales „Taschenfunkgerät“, eine Taste als PTT. |
| 3 | **M5Stack CoreS3 SE** (ESP32-S3) | 40–45 € | 2,0" 320×240 Touch | ES7210 (2 Mics), AW88298 Amp + 1 W Lautsprecher | Touch | Mittel. Layout ähnlich CYD (320×240), Akku optional über Bottom. |
| 4 | **Espressif ESP32-S3-BOX-3** | 40–50 € | 2,4" 320×240 Touch | ES7210 (2 Mics), ES8311 Codec + Amp/Lautsprecher | Touch, Mute-Taste | Mittel. Offizielles Espressif-Board, BSP vorhanden, sehr gut dokumentiert. Kein Akku. |
| 5 | **LilyGO T-Lora Pager** (ESP32-S3) | 55–70 € | 2,33" 480×222 | ES8311 Codec, Mic, Amp + Lautsprecher, Akku | Tastatur + Drehrad | Mittel. Hat zusätzlich **LoRa** (SX1262) und GPS: spannend als Funkgerät auch ohne WLAN. Teuerster Kandidat. |

## Sehr günstige Alternativen

| Gerät | ca. Preis | Display | Audio | Hinweis |
|---|---|---|---|---|
| **LilyGO T-Circle-S3** | 15–20 € | 0,75" rund 160×160 Touch | PDM-Mic + MAX98357A Amp + Lautsprecher | Winzig, sehr billig. Display reicht nur für Kanal/Status, eher „Funk-Button“. |
| **Waveshare ESP32-S3-Touch-LCD-1.85B / 1.83 / 1.54** (Xiaozhi-Klasse) | 15–25 € | 1,5–1,85" Touch | ES8311 + Mic + Amp (je nach Variante) | Viele Varianten. Vor Kauf auf „Speaker + Mic onboard“ achten, nicht jede Version hat beides. |
| **„Xiaozhi AI“-Boards von AliExpress** (ESP32-S3, 1,3–2" LCD) | 8–15 € | 1,3–2" | meist INMP441 I2S-Mic + MAX98357A + Lautsprecher | Billigste Option. Pinbelegung oft undokumentiert, Qualität schwankt. Gut für Tests, nicht als Referenzgerät. |
| **M5Stack Atom Echo / AtomS3R + Atomic Echo Base** | 13–25 € | keins bzw. 0,85" | SPM1423 bzw. ES8311 + Lautsprecher | Ohne/mit Mini-Display. Nur als Headless-Funkknopf sinnvoll. |
| **LilyGO T-Watch S3** | 35–45 € | 1,54" 240×240 Touch | PDM-Mic + MAX98357A + Lautsprecher, LoRa | Funkgerät am Handgelenk. Eher Spielerei, aber machbar. |

## Bereits unterstützte Geräte im Vergleich

- **CYD (ESP32-2432S028)**: hat nur einen Lautsprecher-Ausgang, **kein Mikrofon**. Für Senden muss ein I2S-Mic (z. B. INMP441, ca. 2 €) extern angelötet werden.
- **T-Deck / T-Deck Plus**: ES7210 Mic + MAX98357A, passt.
- **T-Embed (CC1101)**: Mic + Lautsprecher vorhanden, passt.

## Empfehlung

1. **M5Stack Cardputer-Adv** als nächstes Zielgerät: günstig, Tastatur (Chat), Akku, ES8311 wie bei vielen anderen Boards. Ein ES8311-Treiber deckt danach auch StickS3, BOX-3, T-Lora Pager und viele Waveshare-Boards ab.
2. **M5Stack StickS3** als billigstes vollwertiges Handfunkgerät.
3. **ESP32-S3-BOX-3** oder **CoreS3 SE**, wenn ein größeres Touch-Display gewünscht ist (Layout wie CYD wiederverwendbar).

## Quellen

- Cardputer-Adv: https://docs.m5stack.com/en/core/Cardputer-Adv · https://www.cnx-software.com/2025/10/23/m5stack-cardputer-adv-esp32-s3-computer-gains-improved-antenna-larger-1750-mah-battery-es8311-audio-codec/
- StickS3: https://docs.m5stack.com/en/core/StickS3 · https://www.cnx-software.com/2026/01/23/m5stack-sticks3-esp32-s3-mini-iot-dev-kit-features-1-14-inch-color-display-speaker-and-mic-for-voice-interaction/
- CoreS3 SE: https://docs.m5stack.com/ja/core/CoreS3-SE · https://www.cnx-software.com/2024/05/31/m5stack-cores3-se-cost-down-esp32-s3-iot-controller-features-a-2-inch-touch-display-a-microsd-card-slot-a-speaker-two-microphones/
- ESP32-S3-BOX-3: https://www.espboards.dev/esp32/esp32s3box/ · https://components.espressif.com/components/espressif/esp-box-3/versions/3.1.0/readme
- T-Lora Pager: https://meshtastic.org/docs/hardware/devices/lilygo/tpager/ · https://www.hackster.io/news/lilygo-s-latest-t-device-is-the-compact-all-in-one-t-lora-pager-8187d3892d6d
- T-Circle-S3: https://wiki.lilygo.cc/get_started/en/AI/T-Circle-S3/T-Circle-S3.html · https://www.cnx-software.com/2025/08/26/lilygo-t-circle-s3-an-esp32-s3-devkit-with-0-75-inch-circular-touch-display-microphone-and-speaker/
- Waveshare: https://www.waveshare.com/wiki/ESP32-S3-AUDIO-Board · https://www.waveshare.com/product/arduino/esp32-s3-touch-lcd-1.85b.htm
