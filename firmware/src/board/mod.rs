//! Geräte-Schicht: je Gerät ein Modul, ausgewählt über Cargo-Features (wie `src/board/` der Arduino-Firmware).

use std::sync::atomic::{AtomicU32, Ordering};

#[cfg(feature = "tdeck")]
pub mod tdeck;
#[cfg(feature = "tdeck")]
pub use tdeck::TDeck as Board;

/// Taste der Tastatur, die als PTT dient (0 = keine)
pub static PTT_KEY: AtomicU32 = AtomicU32::new(0);
/// Zustand der PTT-Taste der Tastatur
pub static PTT_KEY_DOWN: std::sync::atomic::AtomicBool = std::sync::atomic::AtomicBool::new(false);

/// Jede Taste der Tastatur geht zuerst hierher. `true` = Taste ist verbraucht (PTT) und geht nicht an die
/// Oberfläche. Die T-Deck-Tastatur meldet kein Loslassen, die PTT-Taste schaltet daher um.
pub fn key_hook(key: u32, down: bool) -> bool {
    let k = PTT_KEY.load(Ordering::Relaxed);
    if k == 0 || key != k || unsafe { crate::ui::sys::n8_ui_typing() } {
        return false;
    }
    if down {
        PTT_KEY_DOWN.fetch_xor(true, Ordering::Relaxed);
    }
    true
}
