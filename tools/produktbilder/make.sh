#!/usr/bin/env bash
# Erzeugt die Produktbilder in docs/galerie/:
#   1. Simulator-Screenshots bauen (build/sim/n8sim)
#   2. Gezeichnete Geräte-Mockups (geraete.html) mit Playwright/Chromium rendern
#   3. Mit Hintergrund als JPG (2400×1800), freigestellt als PNG (1600×1200) speichern
#   4. Animation (Empfang, Senden) aus dem Simulator in echte Gerätefotos einsetzen → *-foto.gif/.jpg
set -euo pipefail
cd "$(dirname "$0")/../.."
cmake -S sim -B build/sim -DCMAKE_BUILD_TYPE=Release >/dev/null
cmake --build build/sim -j >/dev/null
rm -rf build/produktbilder && mkdir -p build/produktbilder/shots build/produktbilder/roh docs/galerie
build/sim/n8sim build/produktbilder/shots >/dev/null
node tools/produktbilder/make_produktbilder.js build/produktbilder/shots build/produktbilder/roh
python3 - <<'PY'
import glob, os
from PIL import Image
for f in sorted(glob.glob("build/produktbilder/roh/*.png")):
    name = os.path.basename(f)[:-4]
    im = Image.open(f)
    if name.endswith("-freigestellt"):
        out = f"docs/galerie/{name}.png"
        im.resize((1600, 1200), Image.LANCZOS).save(out, optimize=True)
    else:
        out = f"docs/galerie/{name}.jpg"
        im.convert("RGB").save(out, quality=90, optimize=True, progressive=True)
    print(out)
PY

# Animierte Fotos: Simulator-Bilder in echte Gerätefotos (Quellen: tools/produktbilder/QUELLEN.md)
mkdir -p build/produktbilder/anim build/produktbilder/fotos
build/sim/n8sim --anim build/produktbilder/anim tdeck 320 240 1 0 >/dev/null
build/sim/n8sim --anim build/produktbilder/anim cyd 240 320 0 0 >/dev/null
build/sim/n8sim --anim build/produktbilder/anim tembed 170 320 0 1 >/dev/null
RAW=https://raw.githubusercontent.com
[ -f build/produktbilder/fotos/t-deck.webp ] || curl -fsSL -o build/produktbilder/fotos/t-deck.webp \
  $RAW/meshtastic/meshtastic/master/static/img/hardware/LILYGO-T-DECK.webp
[ -f build/produktbilder/fotos/t-embed-cc1101.png ] || curl -fsSL -o build/produktbilder/fotos/t-embed-cc1101.png \
  $RAW/Xinyuan-LilyGO/T-Embed-CC1101/master/docs/README_img/image.png
[ -f build/produktbilder/fotos/cyd.jpg ] || curl -fsSL -o build/produktbilder/fotos/cyd.jpg \
  $RAW/witnessmenow/ESP32-Cheap-Yellow-Display/main/Examples/NanoFramework/GraphicsExample.jpg
python3 -c "from PIL import Image; Image.open('build/produktbilder/fotos/t-deck.webp').convert('RGB').save('build/produktbilder/fotos/t-deck.png')"
python3 tools/produktbilder/fotos.py build/produktbilder/anim build/produktbilder/fotos docs/galerie
