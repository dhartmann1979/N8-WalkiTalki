//! N8-WalkiTalki – Firmware in Rust (ESP-IDF). Rust-Umbau, siehe docs/rust/plan.md.
//!
//! Aufbau: `n8-core` (FRN-Protokoll, GSM) und `n8-ui` (Oberfläche in Slint) sind reines Rust und laufen
//! auch auf dem PC; hier kommen Gerät, Einstellungen und Ablauf dazu.

mod board;
mod settings;
mod ui;

use std::time::{Duration, Instant};

use esp_idf_svc::hal::peripherals::Peripherals;
use esp_idf_svc::log::EspLogger;
use esp_idf_svc::nvs::EspDefaultNvsPartition;
use log::{info, warn};
use n8_ui::slint;
use n8_ui::{scope, RadioState};

use board::{Input, Key};
use settings::{ChatMode, Mode, Settings, Store};
use ui::{Ui, UiEvent};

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

/// PTT-Taste: 0 keine, 1 Tastatur, 2 GPIO („pttk_t“)
const PK_NONE: u8 = 0;
const PK_KEY: u8 = 1;

struct AppState {
    s: Settings,
    store: Store,
    /// Senden: seit wann (für die Laufzeit)
    tx_since: Option<Instant>,
    /// PTT über die Taste am Gerät oder die Tastatur
    ptt_key_down: bool,
    ptt_screen: bool,
    learn_until: Option<Instant>,
    started: Instant,
}

impl AppState {
    fn save_u8(&mut self, k: &str, v: u8) {
        if let Err(e) = self.store.save_u8(k, v) {
            warn!("Einstellung {k} speichern: {e}");
        }
    }
    fn save_bool(&mut self, k: &str, v: bool) {
        if let Err(e) = self.store.save_bool(k, v) {
            warn!("Einstellung {k} speichern: {e}");
        }
    }

    fn ptt_key_name(&self) -> String {
        if self.s.ptt_key_type == PK_KEY {
            Key::name_of(self.s.ptt_key_value)
        } else {
            String::new()
        }
    }
}

fn mode_of(i: i32) -> Mode {
    match i {
        1 => Mode::Qrl,
        2 => Mode::Qrt,
        _ => Mode::Qrv,
    }
}

fn fmt_dur(d: Duration) -> String {
    let s = d.as_secs();
    format!("{}:{:02}", s / 60, s % 60)
}

fn apply_ptt_key(ui: &Ui, a: &AppState) {
    let name = a.ptt_key_name();
    let forced = a.s.ptt_key_type == PK_KEY && !ui.dev.kb_release;
    let c = ui.cfg();
    c.set_ptt_key(name.as_str().into());
    c.set_ptt_toggle_forced(forced);
    c.set_ptt_toggle(forced || a.s.ptt_mode_toggle);
    ui.app.set_ptt_key(name.as_str().into());
}

/// Einstellung aus der Oberfläche übernehmen, anwenden und speichern
fn on_setting(ui: &mut Ui, a: &mut AppState, board: &mut board::Board, which: &str) {
    let c = ui.cfg();
    match which {
        "preset" => {
            a.s.preset = c.get_preset() as u8;
            a.save_u8("preset", a.s.preset);
            ui.apply_look(&a.s);
        }
        "skin" => {
            a.s.skin = c.get_skin() as u8;
            a.save_u8("skin", a.s.skin);
            ui.apply_look(&a.s);
        }
        "chat-mode" => {
            a.s.chat = match c.get_chat_mode() {
                1 => ChatMode::On,
                2 => ChatMode::Off,
                _ => ChatMode::Auto,
            };
            a.save_u8("chat", a.s.chat as u8);
            ui.update_chat_enabled(a.s.chat);
        }
        "brightness" => {
            a.s.brightness = c.get_brightness().clamp(5, 100) as u8;
            board.set_brightness(a.s.brightness);
            a.save_u8("bright", a.s.brightness);
        }
        "volume" => {
            a.s.volume = c.get_volume().clamp(0, 100) as u8;
            a.save_u8("vol", a.s.volume);
        }
        "mic-gain" => {
            a.s.mic_gain = c.get_mic_gain().clamp(0, 100) as u8;
            a.save_u8("micgain", a.s.mic_gain);
            ui.set_mic_text(a.s.mic_gain);
        }
        "rotation" => {
            a.s.rotation = (c.get_rotation() & 3) as u8;
            a.save_u8("rot", a.s.rotation);
            let (w, h) = board.set_rotation(a.s.rotation);
            ui.set_size(w, h);
        }
        "auto-update" => {
            a.s.auto_update = c.get_auto_update();
            a.save_bool("autoupd", a.s.auto_update);
        }
        "ptt-mode" => {
            a.s.ptt_mode_toggle = c.get_ptt_mode_toggle();
            a.save_bool("pttmode", a.s.ptt_mode_toggle);
            apply_ptt_key(ui, a);
        }
        _ => {}
    }
}

fn main() -> anyhow::Result<()> {
    esp_idf_svc::sys::link_patches();
    EspLogger::initialize_default();
    info!("N8-WalkiTalki {VERSION} ({ENV}, Rust)");

    let nvs = EspDefaultNvsPartition::take()?;
    let store = Store::open(nvs)?;
    let s = store.load();
    info!(
        "Einstellungen: WLAN „{}“, Server {}:{}, Rufzeichen {}, Raum „{}“",
        s.account.wifi_ssid,
        s.account.login.host,
        s.account.login.port,
        s.account.login.callsign,
        s.account.login.room
    );

    let p = Peripherals::take()?;
    let (mut board, dev) = board::Board::init(p)?;
    if s.rotation != 0 {
        board.set_rotation(s.rotation);
    }
    let mut ui = Ui::new(dev, &s, &format!("{VERSION} (Rust)"))?;
    if s.rotation != 0 {
        let (w, h) = (board.lcd.width, board.lcd.height);
        ui.set_size(w, h);
    }
    ui.render(&mut board.lcd);
    board.set_brightness(s.brightness.max(5));

    let mut a = AppState {
        s,
        store,
        tx_since: None,
        ptt_key_down: false,
        ptt_screen: false,
        learn_until: None,
        started: Instant::now(),
    };
    apply_ptt_key(&ui, &a);
    ui.cfg()
        .set_net_text("Rust-Vorschau: WLAN und FRN folgen im nächsten Schritt".into());
    ui.refresh_notes(false);
    ui.chat_add(
        "",
        "",
        "Rust-Firmware: Chat, Stationen und Funk kommen mit der FRN-Verbindung.",
        false,
        true,
    );
    ui.app.set_unread(0);

    let mut st = RadioState {
        net: 0,
        callsign: "".into(),
        last: "Rust-Firmware läuft".into(),
        mode: a.s.mode as i32,
        room: a.s.account.login.room.as_str().into(),
        battery: -1,
        clock: "".into(),
        ..Default::default()
    };
    ui.set_rooms(&[a.s.account.login.room.clone()]);

    let mut inputs = Vec::new();
    let mut kb_check = Instant::now();
    let mut last_scope = Instant::now();
    let mut scope_flat = false;
    loop {
        // ---- Eingaben vom Gerät
        inputs.clear();
        board.poll(&mut inputs);
        for &i in &inputs {
            match i {
                Input::PttButton(down) => a.ptt_key_down = down,
                Input::Key(k) if a.learn_until.is_some() => {
                    a.learn_until = None;
                    if k == Key::Escape {
                        ui.toast("Anlernen abgebrochen", false);
                    } else {
                        a.s.ptt_key_type = PK_KEY;
                        a.s.ptt_key_value = k.code();
                        a.save_u8("pttk_t", PK_KEY);
                        let _ = a.store.save_u32("pttk_v", k.code());
                        apply_ptt_key(&ui, &a);
                        ui.toast(&format!("PTT liegt jetzt auf {}", a.ptt_key_name()), false);
                        ui.refresh_notes(false);
                    }
                }
                Input::Key(k)
                    if a.s.ptt_key_type == PK_KEY
                        && k.code() == a.s.ptt_key_value
                        && !ui.typing() =>
                {
                    // Die T-Deck-Tastatur meldet kein Loslassen: die Taste schaltet um
                    a.ptt_key_down = !a.ptt_key_down;
                }
                i => ui.input(i),
            }
        }
        if a.learn_until.is_some_and(|t| Instant::now() > t) {
            a.learn_until = None;
            ui.toast("Keine Taste erkannt", true);
        }

        // ---- Ereignisse der Oberfläche
        for e in ui.take_events() {
            match e {
                UiEvent::Ptt(on) => a.ptt_screen = on,
                UiEvent::ModeNext => {
                    a.s.mode = mode_of((a.s.mode as i32 + 1) % 3);
                    a.save_u8("mode", a.s.mode as u8);
                }
                UiEvent::Setting(w) => {
                    on_setting(&mut ui, &mut a, &mut board, &w);
                    ui.refresh_notes(false);
                }
                UiEvent::SaveAccount => {
                    ui.read_account(&mut a.s);
                    match a.store.save_account(&a.s.account) {
                        Ok(()) => ui.toast("Gespeichert", false),
                        Err(e) => ui.toast(&format!("Speichern fehlgeschlagen: {e}"), true),
                    }
                    st.room = a.s.account.login.room.as_str().into();
                    ui.set_rooms(&[a.s.account.login.room.clone()]);
                    ui.refresh_notes(false);
                }
                UiEvent::SendText(t) => {
                    ui.chat_add("", "", &t, true, false);
                    ui.toast(
                        "Noch keine FRN-Verbindung – kommt im nächsten Schritt",
                        false,
                    );
                }
                UiEvent::PttLearn => {
                    a.learn_until = Some(Instant::now() + Duration::from_secs(10));
                    ui.toast("PTT anlernen: jetzt die Taste drücken (10 s)", false);
                }
                UiEvent::PttClear => {
                    a.s.ptt_key_type = PK_NONE;
                    a.s.ptt_key_value = 0;
                    a.save_u8("pttk_t", PK_NONE);
                    let _ = a.store.save_u32("pttk_v", 0);
                    apply_ptt_key(&ui, &a);
                    ui.toast("PTT-Taste gelöscht – PTT wieder auf dem Display", false);
                    ui.refresh_notes(false);
                }
                UiEvent::Dtmf(_) if a.s.mode != Mode::Qrv => {
                    ui.toast("DTMF nur in Betriebsart QRV", true)
                }
                UiEvent::Power => ui.toast("Ausschalten folgt mit der Energieverwaltung", false),
                _ => ui.toast("Kommt im nächsten Schritt der Rust-Firmware", false),
            }
        }

        // ---- Zustand: Senden nur in QRV
        let tx = (a.ptt_screen || a.ptt_key_down) && a.s.mode == Mode::Qrv;
        match (tx, a.tx_since) {
            (true, None) => a.tx_since = Some(Instant::now()),
            (false, Some(_)) => a.tx_since = None,
            _ => {}
        }
        st.tx = tx;
        st.mode = a.s.mode as i32;
        st.callsign = if tx {
            a.s.account.login.callsign.as_str().into()
        } else {
            "".into()
        };
        st.info = if tx { "Du sendest".into() } else { "".into() };
        st.talk = a
            .tx_since
            .map(|t| fmt_dur(t.elapsed()))
            .unwrap_or_default()
            .into();
        st.level = if tx { 70 } else { 0 };
        ui.set_state(st.clone());

        // Oszilloskop: ~30 Bilder/s, nur solange gesendet oder empfangen wird
        let active = st.rx || st.tx;
        if active && last_scope.elapsed() >= Duration::from_millis(33) {
            last_scope = Instant::now();
            scope_flat = false;
            let state = if st.tx {
                scope::State::Tx
            } else {
                scope::State::Rx
            };
            ui.set_scope(
                state,
                st.level as u8,
                a.started.elapsed().as_millis() as u32,
            );
        } else if !active && !scope_flat {
            // Ruhe: einmal die flache Linie, danach nichts mehr zeichnen
            scope_flat = true;
            ui.set_scope(scope::State::Idle, 0, 0);
        }

        // Tastatur ab- oder angesteckt?
        if kb_check.elapsed() > Duration::from_secs(3) {
            kb_check = Instant::now();
            let present = board.keyboard_present();
            if present != ui.dev.has_keyboard {
                ui.set_keyboard(present, a.s.chat);
            }
        }

        // ---- Zeichnen
        slint::platform::update_timers_and_animations();
        ui.render(&mut board.lcd);
        let wait = if ui.animating() || active {
            Duration::from_millis(5)
        } else {
            slint::platform::duration_until_next_timer_update()
                .unwrap_or(Duration::from_millis(10))
                .min(Duration::from_millis(10))
        };
        std::thread::sleep(wait.max(Duration::from_millis(1)));
    }
}
