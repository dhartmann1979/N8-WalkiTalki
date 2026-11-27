#!/usr/bin/env python3
"""Erzeugt src/ui/n8_images.c (Logo in mehreren Größen, ARGB8888) aus assets/brand/n8-client-256.png."""
import os
from PIL import Image

ROOT = os.path.join(os.path.dirname(__file__), "..")
SRC = os.path.join(ROOT, "assets/brand/n8-client-256.png")
OUT = os.path.join(ROOT, "src/ui/n8_images.c")
SIZES = [26, 36]

lines = ["// Automatisch erzeugt von tools/make_images.py – nicht von Hand ändern.", '#include "lvgl.h"', ""]
img = Image.open(SRC).convert("RGBA")
for s in SIZES:
    im = img.resize((s, s), Image.LANCZOS)
    data = bytearray()
    for r, g, b, a in im.getdata():
        data += bytes((b, g, r, a))
    name = f"n8_logo_{s}"
    lines.append(f"static const uint8_t {name}_map[] = {{")
    for i in range(0, len(data), 24):
        lines.append("  " + ",".join(f"0x{x:02x}" for x in data[i:i + 24]) + ",")
    lines.append("};")
    lines.append(f"const lv_image_dsc_t {name} = {{")
    lines.append(f"  .header = {{ .magic = LV_IMAGE_HEADER_MAGIC, .cf = LV_COLOR_FORMAT_ARGB8888, .w = {s}, .h = {s}, .stride = {s * 4} }},")
    lines.append(f"  .data_size = sizeof({name}_map),")
    lines.append(f"  .data = {name}_map,")
    lines.append("};")
    lines.append("")
open(OUT, "w").write("\n".join(lines))
print("geschrieben:", OUT)
