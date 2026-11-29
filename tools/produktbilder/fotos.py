#!/usr/bin/env python3
"""Setzt animierte Simulator-Bilder perspektivisch in echte Gerätefotos ein.

  python3 tools/produktbilder/fotos.py <frames-ordner> <fotos-ordner> <ausgabe-ordner>

<frames-ordner> enthält <gerät>-000.png … aus `n8sim --anim`, <fotos-ordner> die Gerätefotos
(Quellen und Rechte: QUELLEN.md). Ergebnis je Gerät: <gerät>-foto.gif (animiert) und <gerät>-foto.jpg
(Standbild beim Empfang). Das GIF baut ffmpeg mit eigener Farbpalette.
"""
import glob, os, subprocess, sys
import numpy as np
from PIL import Image, ImageFilter

# Foto, Ausschnitt (l, o, r, u), Bildschirm-Ecken im Foto (oben links, oben rechts, unten rechts,
# unten links), Ausgabebreite
GERAETE = {
    "tdeck":  dict(foto="t-deck.png", crop=(20, 160, 500, 830),
                   quad=[(68, 197), (427, 197), (427, 470), (68, 470)], breite=600),
    "cyd":    dict(foto="cyd.jpg", crop=(0, 900, 2560, 3900),
                   quad=[(734, 1317), (2017, 1395), (1869, 3292), (321, 3069)], breite=560),
    "tembed": dict(foto="t-embed-cc1101.png", crop=(18, 18, 228, 445),
                   quad=[(73, 87), (172, 87), (172, 272), (73, 272)], breite=420),
}


def koeffizienten(ziel, quelle):
    """Perspektiv-Koeffizienten für Image.transform: bildet Ziel-Punkte auf Quell-Punkte ab."""
    a = []
    for (x, y), (u, v) in zip(ziel, quelle):
        a.append([x, y, 1, 0, 0, 0, -u * x, -u * y])
        a.append([0, 0, 0, x, y, 1, -v * x, -v * y])
    b = np.array(quelle, dtype=float).reshape(8)
    return np.linalg.solve(np.array(a, dtype=float), b).tolist()


def einsetzen(foto, quad, frame):
    """frame perspektivisch in quad von foto setzen, mit leichtem Glanz und weicher Kante."""
    W, H = foto.size
    gross = frame.convert("RGB").resize((frame.width * 4, frame.height * 4), Image.LANCZOS)
    fw, fh = gross.size
    c = koeffizienten(quad, [(0, 0), (fw, 0), (fw, fh), (0, fh)])
    bild = gross.transform((W, H), Image.PERSPECTIVE, c, Image.BICUBIC)
    maske = Image.new("L", gross.size, 255).transform((W, H), Image.PERSPECTIVE, c, Image.BILINEAR)
    maske = maske.filter(ImageFilter.GaussianBlur(0.6))
    # Glanz: diagonaler, schwacher Lichtstreifen über dem Glas
    yy, xx = np.mgrid[0:H, 0:W].astype(np.float32)
    x0, y0 = quad[0]
    x1, y1 = quad[2]
    t = ((xx - x0) / max(1, x1 - x0) * 0.6 + (yy - y0) / max(1, y1 - y0) * 0.4)
    glanz = np.clip(0.10 - np.abs(t - 0.32) * 0.5, 0, 0.10) + 0.025
    arr = np.asarray(bild, dtype=np.float32)
    arr = arr * 0.96 + 255 * glanz[..., None]
    bild = Image.fromarray(np.clip(arr, 0, 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(0.35))
    out = foto.copy()
    out.paste(bild, (0, 0), maske)
    return out


def main(frames, fotos, aus):
    os.makedirs(aus, exist_ok=True)
    for name, g in GERAETE.items():
        bilder = sorted(glob.glob(os.path.join(frames, f"{name}-[0-9][0-9][0-9].png")))
        if not bilder:
            continue
        foto = Image.open(os.path.join(fotos, g["foto"])).convert("RGB")
        l, o, r, u = g["crop"]
        foto = foto.crop(g["crop"])
        k = g["breite"] / foto.width
        foto = foto.resize((g["breite"], round(foto.height * k)), Image.LANCZOS)
        quad = [((x - l) * k, (y - o) * k) for x, y in g["quad"]]
        tmp = os.path.join(aus, f".{name}-tmp")
        os.makedirs(tmp, exist_ok=True)
        for i, f in enumerate(bilder):
            einsetzen(foto, quad, Image.open(f)).save(os.path.join(tmp, f"{i:03d}.png"))
        # Standbild mitten im Empfang
        Image.open(os.path.join(tmp, "025.png")).save(os.path.join(aus, f"{name}-foto.jpg"), quality=92)
        gif = os.path.join(aus, f"{name}-foto.gif")
        subprocess.run(["ffmpeg", "-loglevel", "error", "-y", "-framerate", "10", "-i", os.path.join(tmp, "%03d.png"),
                        "-vf", "split[a][b];[a]palettegen=max_colors=192:stats_mode=full[p];[b][p]paletteuse=dither=sierra2_4a",
                        "-loop", "0", gif], check=True)
        for f in glob.glob(os.path.join(tmp, "*.png")):
            os.remove(f)
        os.rmdir(tmp)
        print(gif, os.path.getsize(gif) // 1024, "kB")


if __name__ == "__main__":
    main(*sys.argv[1:4])
