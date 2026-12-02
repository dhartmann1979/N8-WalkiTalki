# Fremde Bestandteile und Lizenzen

Das N8-WalkiTalki selbst steht unter der GNU GPL v3 (siehe `LICENSE`). Es enthält bzw. nutzt:

| Bestandteil | Verwendung | Lizenz |
|---|---|---|
| [LVGL](https://lvgl.io) 9.2 | Grafik-Bibliothek (wird beim Bauen geladen) | MIT |
| IBM Plex Sans | Schrift (`assets/fonts`, umgewandelt in `src/ui/fonts`) | SIL OFL 1.1, siehe `assets/fonts/IBMPlexSans-LICENSE.txt` |
| JetBrains Mono | Schrift für Rufzeichen, Uhr, Laufzeit | SIL OFL 1.1, siehe `assets/fonts/JetBrainsMono-LICENSE.txt` |
| DSEG7 Classic | 7-Segment-Ziffern der Funkgerät-Designs | SIL OFL 1.1, siehe `assets/fonts/DSEG-LICENSE.txt` |
| Font Awesome Free 6 | Icons | Icons CC BY 4.0, Schrift SIL OFL 1.1, siehe `assets/fonts/FontAwesome-LICENSE.txt` |
| [libgsm](https://github.com/timothytylee/libgsm) 1.0.16 | GSM 06.10 Sprachcodec (`lib/gsm`) | eigene freie Lizenz (TU Berlin), siehe `lib/gsm/COPYRIGHT` |
| N8-Logo, Farbprofile, Designs | aus dem N8-Client | GPL v3 |
| Mozilla CA Certificate Store (über [ESP-IDF](https://github.com/espressif/esp-idf/tree/master/components/mbedtls/esp_crt_bundle)) | Wurzelzertifikate für die Zertifikatsprüfung beim Autoupdate (`tools/ca_bundle`, `src/ca_bundle.h`) | MPL 2.0 |
