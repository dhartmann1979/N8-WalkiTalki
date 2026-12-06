//! N8-WalkiTalki: Oberfläche in Slint.
//!
//! Die Oberfläche ist reines Rust/Slint und läuft gleich auf dem Gerät (Software-Renderer, Zeile für
//! Zeile ins Display) und im PC-Simulator (`n8-sim`, Bildschirmfotos als PNG).

slint::include_modules!();

pub mod scope;
pub mod settings;
pub mod theme;

/// Maße an die Displaygröße anpassen (wie `metrics()` der C-Oberfläche).
pub fn set_metrics(m: &M<'_>, w: u32, h: u32) {
    let big = w.min(h) >= 300;
    let strip = h < 200;
    m.set_big(big);
    m.set_header_h(if strip {
        28.0
    } else if big {
        44.0
    } else {
        36.0
    });
    m.set_strip_h(if strip {
        0.0
    } else if big {
        20.0
    } else {
        16.0
    });
    m.set_f_call(if big {
        28.0
    } else if w < 200 {
        14.0
    } else {
        20.0
    });
}
