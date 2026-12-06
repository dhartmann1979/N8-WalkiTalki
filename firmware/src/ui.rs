//! Anbindung der Slint-Oberfläche (`crates/n8-ui`) an das Gerät: Plattform für Slint, Eingaben vom
//! Gerät als Fenster-Ereignisse, Rückrufe der Oberfläche als `UiEvent` für die Programmlogik.
//! Alles läuft im Haupt-Task.

use std::cell::RefCell;
use std::rc::Rc;
use std::time::{Duration, Instant};

use n8_ui::slint::platform::software_renderer::{MinimalSoftwareWindow, RepaintBufferType};
use n8_ui::slint::platform::{Key as SKey, PointerEventButton, WindowAdapter, WindowEvent};
use n8_ui::slint::{
    self, ComponentHandle, LogicalPosition, Model, ModelRc, SharedString, VecModel,
};
use n8_ui::{scope, settings as sv, theme, App, Cfg, ChatLine, Look, RadioState, Station, M};

use crate::board::lcd_spi::LcdSpi;
use crate::board::{Device, Input, Key};
use crate::settings::{ChatMode, Settings};

/// Was die Oberfläche von der Programmlogik will
#[derive(Debug, Clone)]
pub enum UiEvent {
    Ptt(bool),
    ModeNext,
    Power,
    SendText(String),
    RoomSelected(String),
    Dtmf(String),
    /// Einstellung geändert (Name wie in `Cfg.changed`)
    Setting(String),
    SaveAccount,
    FrnConnect(bool),
    WifiScan,
    AudioTest,
    UpdateCheck,
    PttLearn,
    PttClear,
    SdAction(i32),
}

struct Platform {
    window: Rc<MinimalSoftwareWindow>,
    start: Instant,
}

impl slint::platform::Platform for Platform {
    fn create_window_adapter(&self) -> Result<Rc<dyn WindowAdapter>, slint::PlatformError> {
        Ok(self.window.clone())
    }
    fn duration_since_start(&self) -> Duration {
        self.start.elapsed()
    }
}

pub struct Ui {
    pub app: App,
    window: Rc<MinimalSoftwareWindow>,
    events: Rc<RefCell<Vec<UiEvent>>>,
    chat: Rc<VecModel<ChatLine>>,
    pub dev: Device,
    width: u16,
    height: u16,
    touch_down: bool,
    last_touch: LogicalPosition,
}

fn model<T: Clone + 'static>(v: Vec<T>) -> ModelRc<T> {
    ModelRc::new(VecModel::from(v))
}

impl Ui {
    pub fn new(dev: Device, s: &Settings, version: &str) -> anyhow::Result<Self> {
        let window = MinimalSoftwareWindow::new(RepaintBufferType::ReusedBuffer);
        slint::platform::set_platform(Box::new(Platform {
            window: window.clone(),
            start: Instant::now(),
        }))
        .map_err(|e| anyhow::anyhow!("Slint-Plattform: {e:?}"))?;
        let app = App::new().map_err(|e| anyhow::anyhow!("Oberfläche: {e}"))?;
        let events: Rc<RefCell<Vec<UiEvent>>> = Rc::default();
        let chat = Rc::new(VecModel::<ChatLine>::default());

        let mut ui = Ui {
            app,
            window,
            events,
            chat,
            width: dev.width,
            height: dev.height,
            dev,
            touch_down: false,
            last_touch: LogicalPosition::new(0.0, 0.0),
        };
        ui.connect();

        let a = &ui.app;
        a.set_chat(ModelRc::from(ui.chat.clone()));
        a.set_has_battery(ui.dev.has_battery);
        a.set_has_ptt_key(ui.dev.has_ptt_key);
        a.set_hw_keyboard(ui.dev.has_keyboard);
        a.set_wifi(false);
        a.set_wifi_bars(0);

        let c = a.global::<Cfg>();
        sv::init(&c);
        c.set_has_keyboard(ui.dev.has_keyboard);
        c.set_has_touch(ui.dev.has_touch);
        c.set_has_ptt_key(ui.dev.has_ptt_key);
        c.set_version(version.into());
        c.set_preset(s.preset as i32);
        c.set_skin(s.skin as i32);
        c.set_chat_mode(s.chat as i32);
        c.set_brightness(s.brightness as i32);
        c.set_volume(s.volume as i32);
        c.set_mic_gain(s.mic_gain as i32);
        c.set_rotation(s.rotation as i32);
        c.set_auto_update(s.auto_update);
        c.set_ptt_mode_toggle(s.ptt_mode_toggle);
        ui.set_account(s);
        ui.apply_look(s);
        ui.update_chat_enabled(s.chat);
        ui.set_mic_text(s.mic_gain);

        let (w, h) = (ui.width, ui.height);
        ui.set_size(w, h);
        ui.app
            .show()
            .map_err(|e| anyhow::anyhow!("anzeigen: {e}"))?;
        Ok(ui)
    }

    /// Rückrufe der Oberfläche sammeln
    fn connect(&self) {
        let a = &self.app;
        let ev = self.events.clone();
        let push = move |e: UiEvent| ev.borrow_mut().push(e);
        macro_rules! on {
            ($set:ident, || $e:expr) => {{
                let p = push.clone();
                a.$set(move || p($e));
            }};
            ($set:ident, |$($arg:ident),*| $e:expr) => {{
                let p = push.clone();
                a.$set(move |$($arg),*| p($e));
            }};
        }
        on!(on_ptt, |on| UiEvent::Ptt(on));
        on!(on_mode_next, || UiEvent::ModeNext);
        on!(on_power, || UiEvent::Power);
        on!(on_send_text, |t| UiEvent::SendText(t.into()));
        on!(on_room_selected, |r| UiEvent::RoomSelected(r.into()));
        on!(on_dtmf_key, |k| UiEvent::Dtmf(k.into()));
        let weak = a.as_weak();
        a.on_kb_key(move |k| {
            if let Some(a) = weak.upgrade() {
                n8_ui::kb_key(&a, &k);
            }
        });

        let c = a.global::<Cfg>();
        macro_rules! cfg_on {
            ($set:ident, || $e:expr) => {{
                let p = push.clone();
                c.$set(move || p($e));
            }};
            ($set:ident, |$($arg:ident),*| $e:expr) => {{
                let p = push.clone();
                c.$set(move |$($arg),*| p($e));
            }};
        }
        cfg_on!(on_changed, |w| UiEvent::Setting(w.into()));
        cfg_on!(on_save_account, || UiEvent::SaveAccount);
        cfg_on!(on_frn_connect, |on| UiEvent::FrnConnect(on));
        cfg_on!(on_wifi_scan, || UiEvent::WifiScan);
        cfg_on!(on_audio_test, || UiEvent::AudioTest);
        cfg_on!(on_update_check, || UiEvent::UpdateCheck);
        cfg_on!(on_ptt_learn, || UiEvent::PttLearn);
        cfg_on!(on_ptt_clear, || UiEvent::PttClear);
        cfg_on!(on_sd_action, |i| UiEvent::SdAction(i));
        let weak = a.as_weak();
        c.on_search_changed(move |q| {
            if let Some(a) = weak.upgrade() {
                sv::set_search(&a.global::<Cfg>(), &q);
            }
        });
    }

    pub fn take_events(&self) -> Vec<UiEvent> {
        std::mem::take(&mut *self.events.borrow_mut())
    }

    pub fn cfg(&self) -> Cfg<'_> {
        self.app.global::<Cfg>()
    }

    /// Größe nach Drehung: Maße und Layout folgen
    pub fn set_size(&mut self, w: u16, h: u16) {
        self.width = w;
        self.height = h;
        n8_ui::set_metrics(&self.app.global::<M>(), w as u32, h as u32);
        self.window
            .set_size(slint::PhysicalSize::new(w as u32, h as u32));
        self.window.request_redraw();
    }

    pub fn apply_look(&self, s: &Settings) {
        theme::apply(
            &self.app.global::<Look>(),
            s.preset as usize,
            s.skin as usize,
            self.dev.monochrome,
        );
        self.window.request_redraw();
    }

    pub fn update_chat_enabled(&self, mode: ChatMode) {
        let kb = self.app.get_hw_keyboard();
        let on = match mode {
            ChatMode::On => true,
            ChatMode::Off => false,
            ChatMode::Auto => kb,
        };
        self.app.set_chat_enabled(on);
        if !on && self.app.get_page() == 1 {
            self.app.set_page(0);
        }
    }

    pub fn set_keyboard(&mut self, present: bool, mode: ChatMode) {
        self.dev.has_keyboard = present;
        self.app.set_hw_keyboard(present);
        self.cfg().set_has_keyboard(present);
        self.update_chat_enabled(mode);
    }

    pub fn set_mic_text(&self, p: u8) {
        // Die Aufteilung Chip/digital kommt mit dem Ton (R3)
        self.cfg().set_mic_value(format!("{p} %").into());
        self.cfg().set_mic_detail("".into());
    }

    pub fn set_account(&self, s: &Settings) {
        let c = self.cfg();
        let a = &s.account;
        let l = &a.login;
        c.set_wifi_ssid(a.wifi_ssid.as_str().into());
        c.set_wifi_pass(a.wifi_pass.as_str().into());
        c.set_server(l.host.as_str().into());
        c.set_port(l.port.to_string().into());
        c.set_email(l.email.as_str().into());
        c.set_password(l.password.as_str().into());
        c.set_callsign(l.callsign.as_str().into());
        c.set_name(l.name.as_str().into());
        c.set_city(l.city.as_str().into());
        c.set_country(l.country.as_str().into());
        c.set_band(l.band.as_str().into());
        c.set_room(l.room.as_str().into());
    }

    /// Konto aus den Eingabefeldern in die Einstellungen übernehmen
    pub fn read_account(&self, s: &mut Settings) {
        let c = self.cfg();
        let a = &mut s.account;
        a.wifi_ssid = c.get_wifi_ssid().trim().into();
        a.wifi_pass = c.get_wifi_pass().into();
        let l = &mut a.login;
        l.host = c.get_server().trim().into();
        l.port = c.get_port().trim().parse().unwrap_or(10024);
        l.email = c.get_email().trim().into();
        l.password = c.get_password().into();
        l.callsign = c.get_callsign().trim().into();
        l.name = c.get_name().trim().into();
        l.city = c.get_city().trim().into();
        l.country = c.get_country().trim().into();
        l.band = c.get_band().trim().into();
        l.room = c.get_room().trim().into();
    }

    pub fn refresh_notes(&self, wifi_up: bool) {
        sv::refresh_notes(
            &self.cfg(),
            &sv::NoteState {
                wifi_up,
                device: self.dev.name,
                width: self.width as u32,
                height: self.height as u32,
            },
        );
    }

    pub fn toast(&self, text: &str, error: bool) {
        self.app.set_toast_error(error);
        // gleiche Meldung noch einmal: Zeit neu starten
        self.app.set_toast("".into());
        self.app.set_toast(text.into());
    }

    pub fn chat_add(&self, from: &str, time: &str, text: &str, own: bool, system: bool) {
        const MAX: usize = 50;
        if self.chat.row_count() >= MAX {
            self.chat.remove(0);
        }
        self.chat.push(ChatLine {
            from: from.into(),
            time: time.into(),
            text: text.into(),
            own,
            system,
        });
        if !own && self.app.get_page() != 1 {
            self.app.set_unread(self.app.get_unread() + 1);
        }
    }

    pub fn set_stations(&self, list: Vec<Station>) {
        self.app.set_stations(model(list));
    }

    pub fn set_rooms(&self, rooms: &[String]) {
        self.app.set_rooms(model(
            rooms
                .iter()
                .map(|r| SharedString::from(r.as_str()))
                .collect(),
        ));
    }

    pub fn set_state(&self, st: RadioState) {
        if self.app.get_st() != st {
            self.app.set_st(st);
        }
    }

    pub fn state(&self) -> RadioState {
        self.app.get_st()
    }

    pub fn set_scope(&self, state: scope::State, level: u8, t_ms: u32) {
        self.app
            .set_scope_curve(scope::path(&scope::synth(state, level, t_ms)).into());
    }

    /// Wird gerade Text eingegeben?
    pub fn typing(&self) -> bool {
        self.app.get_typing()
    }

    fn dispatch_key(&self, text: SharedString) {
        self.window
            .dispatch_event(WindowEvent::KeyPressed { text: text.clone() });
        self.window
            .dispatch_event(WindowEvent::KeyReleased { text });
    }

    /// Eingabe vom Gerät an die Oberfläche geben (PTT-Tasten erledigt die Programmlogik vorher)
    pub fn input(&mut self, i: Input) {
        match i {
            Input::Touch(t) => {
                let position = LogicalPosition::new(t.x as f32, t.y as f32);
                let button = PointerEventButton::Left;
                if t.down && !self.touch_down {
                    self.window
                        .dispatch_event(WindowEvent::PointerPressed { position, button });
                } else if t.down {
                    self.window
                        .dispatch_event(WindowEvent::PointerMoved { position });
                } else if self.touch_down {
                    self.window.dispatch_event(WindowEvent::PointerReleased {
                        position: self.last_touch,
                        button,
                    });
                    self.window.dispatch_event(WindowEvent::PointerExited);
                }
                self.touch_down = t.down;
                self.last_touch = position;
            }
            Input::Key(k) => {
                // Esc schließt Raumwahl und Bildschirmtastatur
                if k == Key::Escape && self.app.get_rooms_open() {
                    self.app.set_rooms_open(false);
                    return;
                }
                let text: SharedString = match k {
                    Key::Char(c) => c.to_string().into(),
                    Key::Enter => SKey::Return.into(),
                    Key::Backspace => SKey::Backspace.into(),
                    Key::Escape => SKey::Escape.into(),
                };
                self.dispatch_key(text);
            }
            Input::Trackball(dx, dy) => {
                // hoch/runter blättert die Seite, links/rechts wechselt die Seite
                if dy != 0 {
                    let position =
                        LogicalPosition::new(self.width as f32 / 2.0, self.height as f32 * 0.6);
                    self.window.dispatch_event(WindowEvent::PointerScrolled {
                        position,
                        delta_x: 0.0,
                        delta_y: -dy as f32 * 24.0,
                    });
                    self.window.dispatch_event(WindowEvent::PointerExited);
                }
                if dx != 0 && !self.typing() {
                    let chat = self.app.get_chat_enabled();
                    let pages: &[i32] = if chat { &[0, 1, 2, 3] } else { &[0, 2, 3] };
                    let cur = pages
                        .iter()
                        .position(|&p| p == self.app.get_page())
                        .unwrap_or(0) as i32;
                    let n = pages.len() as i32;
                    let next = (cur + dx.signum()).rem_euclid(n);
                    self.app.set_page(pages[next as usize]);
                    if pages[next as usize] == 1 {
                        self.app.set_unread(0);
                    }
                }
            }
            Input::PttButton(_) => {}
        }
    }

    /// Zeichnen, was sich geändert hat (Zeile für Zeile direkt ins Display)
    pub fn render(&self, lcd: &mut LcdSpi) {
        self.window.draw_if_needed(|r| {
            r.render_by_line(&mut *lcd);
            lcd.finish();
        });
    }

    pub fn animating(&self) -> bool {
        self.window.has_active_animations()
    }
}
