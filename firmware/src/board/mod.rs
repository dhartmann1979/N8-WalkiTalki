//! Geräte-Schicht: je Gerät ein Modul, ausgewählt über Cargo-Features (wie `src/board/` der Arduino-Firmware).

pub mod lcd_spi;

#[cfg(feature = "tdeck")]
pub mod tdeck;
#[cfg(feature = "tdeck")]
pub use tdeck::TDeck as Board;

/// Was das Gerät kann
#[derive(Clone, Debug)]
pub struct Device {
    pub name: &'static str,
    pub width: u16,
    pub height: u16,
    pub has_touch: bool,
    pub has_keyboard: bool,
    /// PTT über eine Taste am Gerät (Trackball, Seitentaste …)
    pub has_ptt_key: bool,
    pub has_battery: bool,
    /// E-Paper: schwarz-weiß, keine Animation
    pub monochrome: bool,
    /// Tastatur meldet auch das Loslassen (sonst schaltet die PTT-Taste um)
    pub kb_release: bool,
}

#[derive(Clone, Copy, Debug)]
pub struct Touch {
    pub x: i32,
    pub y: i32,
    pub down: bool,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Key {
    Char(char),
    Enter,
    Backspace,
    Escape,
}

impl Key {
    /// Code wie in den Einstellungen gespeichert („pttk_v“, LVGL-Tastencodes der C-Firmware)
    pub fn code(self) -> u32 {
        match self {
            Key::Char(c) => c as u32,
            Key::Enter => 10,
            Key::Backspace => 8,
            Key::Escape => 27,
        }
    }

    /// Name für die Anzeige („Leertaste“, „Taste A“ …)
    pub fn name_of(code: u32) -> String {
        match code {
            32 => "Leertaste".into(),
            10 => "Enter".into(),
            8 => "Rücktaste".into(),
            27 => "Esc".into(),
            c if (33..127).contains(&c) => format!("Taste {}", char::from_u32(c).unwrap_or('?')),
            c => format!("Taste {c}"),
        }
    }
}

#[derive(Clone, Copy, Debug)]
pub enum Input {
    Touch(Touch),
    Key(Key),
    /// Trackball/Drehknopf: Schritte in x und y
    Trackball(i32, i32),
    /// Taste am Gerät, die PTT auslöst (Trackball-Klick …)
    PttButton(bool),
}
