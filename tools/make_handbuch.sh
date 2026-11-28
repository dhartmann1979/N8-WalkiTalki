#!/bin/sh
# Handbuch als PDF bauen: docs/handbuch/de/Handbuch.md → build/N8-WalkiTalki-Handbuch.pdf
# Braucht pandoc und WeasyPrint (pip install weasyprint).
set -e
ROOT=$(cd "$(dirname "$0")/.." && pwd)
OUT=${1:-$ROOT/build/N8-WalkiTalki-Handbuch.pdf}
mkdir -p "$(dirname "$OUT")"
cd "$ROOT/docs/handbuch/de"
pandoc Handbuch.md --from gfm+yaml_metadata_block --to html5 --standalone \
  --metadata title="N8-WalkiTalki – Handbuch" --css ../handbuch.css -o "$ROOT/build/handbuch.html"
# Bilder relativ zur Markdown-Datei auflösen
python3 -m weasyprint --base-url "$ROOT/docs/handbuch/de/" "$ROOT/build/handbuch.html" "$OUT"
echo "Handbuch: $OUT"
