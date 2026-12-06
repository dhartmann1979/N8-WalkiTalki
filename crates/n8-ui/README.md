# n8-ui – Oberfläche in Rust (Slint)

Die Oberfläche des N8-WalkiTalki als Slint-Oberfläche mit dem Software-Renderer: dieselben Farbprofile
und Funkgerät-Designs wie der N8-Client, Layout passend zur Displaygröße (quer, hochkant, Streifen),
gezeichnet wird nur, was sich ändert.

- `ui/*.slint` – Aufbau (Kopfzeile, Statusleiste, Funk-Ansicht mit Funkgerät und PTT-Fläche)
- `src/theme.rs` – Farbprofile und Designs (aus `src/ui/n8_theme.c`)
- `src/scope.rs` – Oszilloskop-Kurve
- `src/bin/n8-sim.rs` – PC-Simulator, schreibt Bildschirmfotos als PNG

```sh
cargo run --release --features sim --bin n8-sim -- sim-shots
```

Schriften werden als Bitmaps eingebettet (alle Größen aus `SLINT_FONT_SIZES` in `build.rs`, Zeichen:
ASCII, Latin-1 und die Zeichen aus `Charset` in `ui/theme.slint`).
