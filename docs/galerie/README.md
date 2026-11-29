# Galerie – Produktbilder

So sieht N8-WalkiTalki auf den unterstützten Geräten aus. Die Geräte sind gezeichnete
Mockups (keine Herstellerfotos); auf den Displays sind echte Bildschirmfotos aus dem Simulator.

Jedes Bild gibt es zweimal:
- **`.jpg`** mit dunklem Hintergrund, 2400×1800 – fertig für Galerie, Webseite oder Handbuch
- **`-freigestellt.png`** mit transparentem Hintergrund, 1600×1200 – zum Einsetzen auf eigene Hintergründe

## Alle Geräte

![CYD, T-Deck und T-Embed mit N8-WalkiTalki](familie.jpg)

[familie.jpg](familie.jpg) · [freigestellt](familie-freigestellt.png)

## LilyGO T-Deck / T-Deck Plus

| Empfang | Senden |
|---|---|
| ![T-Deck – Funk-Ansicht](tdeck.jpg) | ![T-Deck – Senden](tdeck-senden.jpg) |
| [tdeck.jpg](tdeck.jpg) · [freigestellt](tdeck-freigestellt.png) | [tdeck-senden.jpg](tdeck-senden.jpg) · [freigestellt](tdeck-senden-freigestellt.png) |

## CYD 2,8" (ESP32-2432S028R)

![CYD 2,8" – Funk-Ansicht hochkant](cyd.jpg)

[cyd.jpg](cyd.jpg) · [freigestellt](cyd-freigestellt.png)

## LilyGO T-Embed CC1101

![T-Embed CC1101 – Funk-Ansicht hochkant](tembed.jpg)

[tembed.jpg](tembed.jpg) · [freigestellt](tembed-freigestellt.png)

## Neu erzeugen

Die Bilder entstehen automatisch aus den aktuellen Simulator-Bildschirmfotos:

```bash
tools/produktbilder/make.sh
```

Das Skript baut den Simulator, rendert die Geräte aus
[`tools/produktbilder/geraete.html`](../../tools/produktbilder/geraete.html) mit Playwright/Chromium
und legt die Bilder hier ab. Nötig sind CMake, libpng, Node.js mit Playwright und Python mit Pillow.
