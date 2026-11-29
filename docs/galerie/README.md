# Galerie – Produktbilder

So sieht N8-WalkiTalki auf den unterstützten Geräten aus.

## Live auf echten Geräten

Animiert: erst empfängt das Gerät (DL2XYZ spricht, Pegel und Oszilloskop laufen mit), dann sendet
es selbst (magenta). Die Displays stammen aus dem Simulator und sind perspektivisch in Fotos der
Geräte eingesetzt.

| LilyGO T-Deck | CYD 2,8" | LilyGO T-Embed CC1101 |
|:---:|:---:|:---:|
| ![T-Deck mit N8-WalkiTalki, animiert](tdeck-foto.gif) | ![CYD mit N8-WalkiTalki, animiert](cyd-foto.gif) | ![T-Embed CC1101 mit N8-WalkiTalki, animiert](tembed-foto.gif) |
| [GIF](tdeck-foto.gif) · [Standbild](tdeck-foto.jpg) | [GIF](cyd-foto.gif) · [Standbild](cyd-foto.jpg) | [GIF](tembed-foto.gif) · [Standbild](tembed-foto.jpg) |

Gerätefotos: T-Deck und T-Embed © LILYGO (Herstellerfotos), CYD aus
[ESP32-Cheap-Yellow-Display](https://github.com/witnessmenow/ESP32-Cheap-Yellow-Display) (MIT).
Details in [QUELLEN.md](../../tools/produktbilder/QUELLEN.md).

## Gezeichnete Mockups

Die Geräte hier sind selbst gezeichnet (frei von fremden Bildrechten); auf den Displays sind
echte Bildschirmfotos aus dem Simulator.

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
und legt die Bilder hier ab. Für die Foto-GIFs schreibt `n8sim --anim` 96 Bilder (Empfang, Senden),
die [`fotos.py`](../../tools/produktbilder/fotos.py) perspektivisch in die Gerätefotos einsetzt;
ffmpeg baut daraus das GIF. Nötig sind CMake, libpng, Node.js mit Playwright, Python mit Pillow und
NumPy sowie ffmpeg.
