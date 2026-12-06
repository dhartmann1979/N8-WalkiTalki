//! N8-WalkiTalki: Oberfläche in Slint.
//!
//! Die Oberfläche ist reines Rust/Slint und läuft gleich auf dem Gerät (Software-Renderer, Zeile für
//! Zeile ins Display) und im PC-Simulator (`n8-sim`, Bildschirmfotos als PNG).

pub use slint;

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

/// Taste der Bildschirmtastatur an das Eingabefeld mit Fokus geben
pub fn kb_key(ui: &App, k: &str) {
    use slint::platform::{Key, WindowEvent};
    use slint::ComponentHandle;
    let text: slint::SharedString = match k {
        "BS" => Key::Backspace.into(),
        "ENTER" => Key::Return.into(),
        "LEFT" => Key::LeftArrow.into(),
        "RIGHT" => Key::RightArrow.into(),
        "HIDE" => {
            ui.set_kb_hidden(true);
            return;
        }
        "OK" => {
            kb_key(ui, "ENTER");
            ui.set_kb_hidden(true);
            return;
        }
        t => t.into(),
    };
    let w = ui.window();
    w.dispatch_event(WindowEvent::KeyPressed { text: text.clone() });
    w.dispatch_event(WindowEvent::KeyReleased { text });
}
