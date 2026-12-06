//! N8-WalkiTalki – Firmware in Rust (ESP-IDF). Schritt R2 des Rust-Umbaus, siehe docs/rust/plan.md.
//!
//! Aufbau: `n8-core` (FRN-Protokoll, GSM) ist reines Rust; die Oberfläche ist dieselbe C/LVGL-Oberfläche
//! wie in der Arduino-Firmware (Komponente `components/n8ui`); Geräte, Einstellungen und Ablauf sind Rust.

mod board;
mod settings;
mod ui;

use std::ffi::CString;
use std::time::{Duration, Instant};

use esp_idf_svc::hal::peripherals::Peripherals;
use esp_idf_svc::log::EspLogger;
use esp_idf_svc::nvs::EspDefaultNvsPartition;
use log::{info, warn};

/// Version aus der CI (z. B. „v0.5.0“), lokal „dev“
pub const VERSION: &str = match option_env!("N8_VERSION") {
    Some(v) => v,
    None => "dev",
};
/// Gerät (Release-Dateien n8-walkitalki-<env>.bin)
pub const ENV: &str = match option_env!("N8_ENV") {
    Some(v) => v,
    None => {
        if cfg!(feature = "tdeck-plus") {
            "tdeck-plus"
        } else {
            "tdeck"
        }
    }
};

fn main() -> anyhow::Result<()> {
    esp_idf_svc::sys::link_patches();
    EspLogger::initialize_default();
    info!("N8-WalkiTalki {VERSION} ({ENV}, Rust)");

    let nvs = EspDefaultNvsPartition::take()?;
    let mut store = settings::Store::open(nvs)?;
    let mut s = store.load();
    info!(
        "Einstellungen: WLAN „{}“, Server {}:{}, Rufzeichen {}, Raum „{}“",
        s.account.wifi_ssid,
        s.account.login.host,
        s.account.login.port,
        s.account.login.callsign,
        s.account.login.room
    );

    ui::lvgl_init();
    let p = Peripherals::take()?;
    let (mut board, dev) = board::Board::init(p)?;
    let group_indevs = board.create_indevs();
    board.set_brightness(s.brightness.max(5));

    // Version für die Oberfläche („Rust“ dazu, solange die Rust-Firmware eine Vorschau ist)
    let version: &'static std::ffi::CStr =
        Box::leak(CString::new(format!("{VERSION} (Rust)"))?.into_boxed_c_str());
    ui::init(&dev, &s, version);
    ui::attach_group(&group_indevs);
    ui::set_net_info("Rust-Vorschau: WLAN und FRN folgen im nächsten Schritt");

    let mut model: ui::sys::n8_model_t = unsafe { core::mem::zeroed() };
    model.battery = -1;
    model.mode = s.mode as _;
    ui::set_cstr(&mut model.own_call, &s.account.login.callsign);
    ui::set_cstr(&mut model.room, &s.account.login.room);
    ui::set_cstr(&mut model.server, &s.account.login.host);
    ui::set_cstr(&mut model.last, "Rust-Firmware läuft");

    let mut kb_check = Instant::now();
    let mut kb = dev.has_keyboard;
    loop {
        for e in ui::take_events() {
            match e {
                ui::UiEvent::AccountChanged(a) => {
                    s.account = ui::account_from_c(&a);
                    if let Err(e) = store.save_account(&s.account) {
                        warn!("Konto speichern: {e}");
                    }
                    ui::toast("Gespeichert", false);
                }
                ui::UiEvent::Mode(m) => {
                    model.mode = m as _;
                    let _ = store.save_u8("mode", m as u8);
                }
                ui::UiEvent::Ptt(on) => {
                    model.tx = on;
                    ui::set_cstr(
                        &mut model.callsign,
                        if on {
                            s.account.login.callsign.as_str()
                        } else {
                            ""
                        },
                    );
                }
                _ => ui::toast("Kommt im nächsten Schritt der Rust-Firmware", false),
            }
        }
        if kb_check.elapsed() > Duration::from_secs(3) {
            kb_check = Instant::now();
            let now = board.keyboard_present();
            if now != kb {
                kb = now;
                unsafe { ui::sys::n8_ui_set_keyboard(kb) };
            }
        }
        ui::update(&model);
        let wait = ui::lvgl_handler().clamp(1, 10);
        std::thread::sleep(Duration::from_millis(wait as u64));
    }
}
