#!/usr/bin/env bash
# Erzeugt die LVGL-Schriften in src/ui/fonts/ aus den TTF-Dateien in assets/fonts/.
# Benötigt: npm i -g lv_font_conv@1.5.3   (oder: npx lv_font_conv@1.5.3)
set -euo pipefail
cd "$(dirname "$0")/.."
CONV=${LV_FONT_CONV:-"npx --yes lv_font_conv@1.5.3"}
OUT=src/ui/fonts
A=assets/fonts
mkdir -p "$OUT"
# Latein + deutsche Umlaute, Gradzeichen, Mittelpunkt, Pfeile/Striche
LATIN="0x20-0x7E,0xA0-0xFF,0x2013,0x2014,0x2026,0x201E,0x201C,0x2022"
# Icons (Font Awesome 6 Free, solid): Sendemast, Chat, Personen, Statistik, Zahnrad, Ein/Aus,
# Mikrofon, Papierflieger, WLAN, Akku 0-4, Pfeile, Funkgerät, Lautsprecher, Ohr, stumm, Tastatur,
# Papierkorb, Palette, Sonne, Kreis, Häkchen, Kreuz, Zurück, Person, Chip, Info, SD-Karte, Neu laden,
# Lupe, Winkel rechts/unten/oben, Regler
ICONS="0xf519,0xf086,0xf0c0,0xf201,0xf013,0xf011,0xf130,0xf1d8,0xf1eb,0xf240,0xf241,0xf242,0xf243,0xf244,0xf0d7,0xf0d8,0xf0da,0xf8ef,0xf8d7,0xf028,0xf2a2,0xf6a9,0xf11c,0xf1f8,0xf53f,0xf185,0xf111,0xf00c,0xf00d,0xf060,0xf007,0xf2db,0xf05a,0xf7c2,0xf021,0xf002,0xf054,0xf078,0xf077,0xf1de"
BT="0xf294" # bluetooth-b (brands)

font() { # name size bpp args...
  local name=$1 size=$2; shift 2
  echo "  $name"
  $CONV --no-compress --no-prefilter --bpp 4 --size "$size" --format lvgl --lv-include lvgl.h \
    --lv-font-name "$name" "$@" -o "$OUT/$name.c" >/dev/null
}

echo "Schriften:"
for s in 12 14; do font n8_sans_$s $s --font $A/IBMPlexSans-400.ttf -r $LATIN; done
for s in 12 14 16 20; do font n8_sans_bold_$s $s --font $A/IBMPlexSans-700.ttf -r $LATIN; done
for s in 12 14 20 28; do font n8_mono_$s $s --font $A/JetBrainsMono-700.ttf -r $LATIN; done
for s in 16 20 28; do font n8_seg_$s $s --font $A/DSEG7Classic-Bold.ttf -r "0x20,0x2D,0x2E,0x30-0x3A"; done
for s in 14 18 24 40; do
  font n8_icons_$s $s --font $A/fa-solid-900.ttf -r $ICONS --font $A/fa-brands-400.ttf -r $BT
done
echo "fertig."
