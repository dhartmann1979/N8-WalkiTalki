//! Anbindung der N8-Oberfläche (C + LVGL in `src/ui`, gebaut als ESP-IDF-Komponente `n8ui`).
//!
//! Rust besitzt die Hardware und die Programmlogik; die Oberfläche bleibt dieselbe wie in der
//! Arduino-Firmware und im Simulator. Alles hier läuft im Haupt-Task (LVGL ist nicht threadsicher).

use core::ffi::{c_char, CStr};
use std::collections::VecDeque;
use std::sync::Mutex;

pub use esp_idf_svc::sys::n8ui as sys;

// Werte aus LVGL 9.2 (als Zahlen, damit sie nicht von der Namensgebung von bindgen abhängen)
pub const INDEV_POINTER: u32 = 1;
pub const INDEV_KEYPAD: u32 = 2;
pub const INDEV_ENCODER: u32 = 4;
pub const STATE_RELEASED: u32 = 0;
pub const STATE_PRESSED: u32 = 1;
pub const KEY_BACKSPACE: u32 = 8;
pub const KEY_ENTER: u32 = 10;
pub const KEY_ESC: u32 = 27;
pub const COLOR_FORMAT_RGB565: u32 = 0x12;
pub const RENDER_PARTIAL: u32 = 0;

/// Was die Oberfläche von der Programmlogik will (aus den C-Rückrufen eingesammelt).
pub enum UiEvent {
    Ptt(bool),
    Mode(u32),
    SendText(String),
    SettingsChanged,
    Power,
    AccountChanged(Box<sys::n8_account_t>),
    RoomSelected(String),
    WifiScan,
    AudioTest,
    UpdateCheck,
    Dtmf(char),
    PttLearn,
    PttClear,
    FrnConnect(bool),
    SdAction(u32),
}

static EVENTS: Mutex<VecDeque<UiEvent>> = Mutex::new(VecDeque::new());

fn push(e: UiEvent) {
    EVENTS.lock().unwrap().push_back(e);
}

/// Gesammelte Ereignisse abholen.
pub fn take_events() -> Vec<UiEvent> {
    EVENTS.lock().unwrap().drain(..).collect()
}

unsafe fn cstr(p: *const c_char) -> String {
    if p.is_null() {
        String::new()
    } else {
        CStr::from_ptr(p).to_string_lossy().into_owned()
    }
}

/// C-Zeichenkette in ein festes Feld schreiben (abgeschnitten, immer mit 0 am Ende).
pub fn set_cstr(dst: &mut [c_char], s: &str) {
    let n = s.len().min(dst.len().saturating_sub(1));
    let mut n2 = n;
    while n2 > 0 && !s.is_char_boundary(n2) {
        n2 -= 1;
    }
    for (d, b) in dst.iter_mut().zip(s.as_bytes()[..n2].iter()) {
        *d = *b as c_char;
    }
    if !dst.is_empty() {
        dst[n2] = 0;
    }
}

pub fn get_cstr(src: &[c_char]) -> String {
    let bytes: Vec<u8> = src
        .iter()
        .take_while(|&&c| c != 0)
        .map(|&c| c as u8)
        .collect();
    String::from_utf8_lossy(&bytes).into_owned()
}

// ---------------------------------------------------------------- Rückrufe der Oberfläche

unsafe extern "C" fn cb_ptt(pressed: bool) {
    push(UiEvent::Ptt(pressed));
}
unsafe extern "C" fn cb_mode(m: sys::n8_mode_t) {
    push(UiEvent::Mode(m as u32));
}
unsafe extern "C" fn cb_send_text(t: *const c_char) {
    push(UiEvent::SendText(cstr(t)));
}
unsafe extern "C" fn cb_settings(_cfg: *const sys::n8_ui_config_t) {
    push(UiEvent::SettingsChanged);
}
unsafe extern "C" fn cb_power() {
    push(UiEvent::Power);
}
unsafe extern "C" fn cb_account(a: *const sys::n8_account_t) {
    if let Some(a) = a.as_ref() {
        push(UiEvent::AccountChanged(Box::new(core::ptr::read(a))));
    }
}
unsafe extern "C" fn cb_room(r: *const c_char) {
    push(UiEvent::RoomSelected(cstr(r)));
}
unsafe extern "C" fn cb_wifi_scan() {
    push(UiEvent::WifiScan);
}
unsafe extern "C" fn cb_audio_test() {
    push(UiEvent::AudioTest);
}
unsafe extern "C" fn cb_update_check() {
    push(UiEvent::UpdateCheck);
}
unsafe extern "C" fn cb_dtmf(k: c_char) {
    push(UiEvent::Dtmf(k as u8 as char));
}
unsafe extern "C" fn cb_ptt_learn() {
    push(UiEvent::PttLearn);
}
unsafe extern "C" fn cb_ptt_clear() {
    push(UiEvent::PttClear);
}
unsafe extern "C" fn cb_frn_connect(on: bool) {
    push(UiEvent::FrnConnect(on));
}
unsafe extern "C" fn cb_sd(a: sys::n8_sd_action_t) {
    push(UiEvent::SdAction(a as u32));
}

// ---------------------------------------------------------------- LVGL

unsafe extern "C" fn tick() -> u32 {
    (esp_idf_svc::sys::esp_timer_get_time() / 1000) as u32
}

/// LVGL starten (vor dem Display).
pub fn lvgl_init() {
    unsafe {
        sys::lv_init();
        sys::lv_tick_set_cb(Some(tick));
    }
}

/// LVGL arbeiten lassen; liefert die Wartezeit bis zum nächsten Aufruf in ms.
pub fn lvgl_handler() -> u32 {
    unsafe { sys::lv_timer_handler() }
}

/// Eingabegerät anlegen und – bei Tastatur und Drehgeber – an die Eingabegruppe der Oberfläche hängen.
pub fn add_indev(
    kind: u32,
    read: unsafe extern "C" fn(*mut sys::lv_indev_t, *mut sys::lv_indev_data_t),
) -> *mut sys::lv_indev_t {
    unsafe {
        let i = sys::lv_indev_create();
        sys::lv_indev_set_type(i, kind as _);
        sys::lv_indev_set_read_cb(i, Some(read));
        i
    }
}

/// Tastatur und Drehgeber an die Eingabegruppe hängen (nach `init`).
pub fn attach_group(indevs: &[*mut sys::lv_indev_t]) {
    unsafe {
        let g = sys::n8_ui_group();
        for &i in indevs {
            sys::lv_indev_set_group(i, g);
        }
    }
}

// ---------------------------------------------------------------- Oberfläche

/// Grunddaten des Geräts für die Oberfläche
pub struct Device {
    pub name: &'static CStr,
    pub width: u16,
    pub height: u16,
    pub has_touch: bool,
    pub has_keyboard: bool,
    pub has_ptt_key: bool,
    pub has_battery: bool,
    pub monochrome: bool,
}

pub fn init(dev: &Device, s: &crate::settings::Settings, version: &'static CStr) {
    unsafe {
        let mut cfg: sys::n8_ui_config_t = core::mem::zeroed();
        cfg.width = dev.width;
        cfg.height = dev.height;
        cfg.rotation = s.rotation;
        cfg.has_touch = dev.has_touch;
        cfg.has_keyboard = dev.has_keyboard;
        cfg.has_ptt_key = dev.has_ptt_key;
        cfg.has_battery = dev.has_battery;
        cfg.monochrome = dev.monochrome;
        cfg.chat_mode = s.chat as _;
        cfg.preset = s.preset as _;
        cfg.skin = s.skin as _;
        cfg.brightness = s.brightness;
        cfg.volume = s.volume;
        cfg.mic_gain = s.mic_gain;
        cfg.device_name = dev.name.as_ptr();
        cfg.version = version.as_ptr();
        cfg.auto_update = s.auto_update;
        cfg.ptt_mode_toggle = s.ptt_mode_toggle;

        let mut cb: sys::n8_ui_callbacks_t = core::mem::zeroed();
        cb.ptt = Some(cb_ptt);
        cb.mode = Some(cb_mode);
        cb.send_text = Some(cb_send_text);
        cb.settings_changed = Some(cb_settings);
        cb.power = Some(cb_power);
        cb.account_changed = Some(cb_account);
        cb.room_selected = Some(cb_room);
        cb.wifi_scan = Some(cb_wifi_scan);
        cb.audio_test = Some(cb_audio_test);
        cb.update_check = Some(cb_update_check);
        cb.dtmf = Some(cb_dtmf);
        cb.ptt_learn = Some(cb_ptt_learn);
        cb.ptt_clear = Some(cb_ptt_clear);
        cb.frn_connect = Some(cb_frn_connect);
        cb.sd_action = Some(cb_sd);
        // n8_ui_init kopiert beides
        sys::n8_ui_init(&cfg, &cb);

        let acc = account_to_c(&s.account);
        sys::n8_ui_set_account(&acc);
    }
}

pub fn account_to_c(a: &crate::settings::Account) -> sys::n8_account_t {
    let mut c: sys::n8_account_t = unsafe { core::mem::zeroed() };
    let l = &a.login;
    set_cstr(&mut c.wifi_ssid, &a.wifi_ssid);
    set_cstr(&mut c.wifi_pass, &a.wifi_pass);
    set_cstr(&mut c.server, &l.host);
    c.port = l.port;
    set_cstr(&mut c.email, &l.email);
    set_cstr(&mut c.password, &l.password);
    set_cstr(&mut c.callsign, &l.callsign);
    set_cstr(&mut c.name, &l.name);
    set_cstr(&mut c.city, &l.city);
    set_cstr(&mut c.country, &l.country);
    set_cstr(&mut c.band, &l.band);
    set_cstr(&mut c.room, &l.room);
    c
}

pub fn account_from_c(c: &sys::n8_account_t) -> crate::settings::Account {
    crate::settings::Account {
        wifi_ssid: get_cstr(&c.wifi_ssid),
        wifi_pass: get_cstr(&c.wifi_pass),
        login: n8_core::frn::Login {
            host: get_cstr(&c.server),
            port: c.port,
            email: get_cstr(&c.email),
            password: get_cstr(&c.password),
            callsign: get_cstr(&c.callsign),
            name: get_cstr(&c.name),
            city: get_cstr(&c.city),
            country: get_cstr(&c.country),
            band: get_cstr(&c.band),
            room: get_cstr(&c.room),
            description: String::new(),
        },
    }
}

/// Neuen Zustand zeigen; die Oberfläche zeichnet nur, was sich geändert hat.
pub fn update(m: &sys::n8_model_t) {
    unsafe { sys::n8_ui_update(m) }
}

pub fn toast(text: &str, error: bool) {
    let c = std::ffi::CString::new(text.replace('\0', "")).unwrap();
    unsafe { sys::n8_ui_toast(c.as_ptr(), error) }
}

pub fn set_net_info(text: &str) {
    let c = std::ffi::CString::new(text.replace('\0', "")).unwrap();
    unsafe { sys::n8_ui_set_net_info(c.as_ptr()) }
}
