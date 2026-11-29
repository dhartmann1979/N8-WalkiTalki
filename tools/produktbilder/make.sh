#!/usr/bin/env bash
# Erzeugt die Produktbilder in docs/galerie/:
#   1. Simulator-Screenshots bauen (build/sim/n8sim)
#   2. Gezeichnete Geräte-Mockups (geraete.html) mit Playwright/Chromium rendern
#   3. Mit Hintergrund als JPG (2400×1800), freigestellt als PNG (1600×1200) speichern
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
