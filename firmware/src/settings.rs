//! Einstellungen im NVS – gleiche Namen und Typen wie die Arduino-Firmware (`Preferences`, Namensraum
//! „n8“). So behält ein Update von der C- auf die Rust-Firmware WLAN, FRN-Konto und alle Einstellungen.

use esp_idf_svc::nvs::{EspDefaultNvsPartition, EspNvs, NvsDefault};
use n8_core::frn::Login;

pub const NAMESPACE: &str = "n8";

/// Betriebsart wie im N8-Client
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Mode {
    /// senden und hören
    Qrv = 0,
    /// nur hören
    Qrl = 1,
    /// stumm
    Qrt = 2,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum ChatMode {
    Auto = 0,
    On = 1,
    Off = 2,
}

#[derive(Clone, Debug, Default)]
pub struct Account {
    pub wifi_ssid: String,
    pub wifi_pass: String,
    pub login: Login,
}

#[derive(Clone, Debug)]
pub struct Settings {
    pub account: Account,
    pub mode: Mode,
    pub chat: ChatMode,
    pub preset: u8,
    pub skin: u8,
    pub brightness: u8,
    pub volume: u8,
    pub mic_gain: u8,
    pub auto_update: bool,
    pub rotation: u8,
    pub mic_clock: u8,
    pub ptt_mode_toggle: bool,
    pub ptt_key_type: u8,
    pub ptt_key_value: u32,
}

pub struct Store {
    nvs: EspNvs<NvsDefault>,
}

impl Store {
    pub fn open(part: EspDefaultNvsPartition) -> anyhow::Result<Self> {
        Ok(Self {
            nvs: EspNvs::new(part, NAMESPACE, true)?,
        })
    }

    fn str(&self, key: &str) -> String {
        let mut buf = [0u8; 128];
        self.nvs
            .get_str(key, &mut buf)
            .ok()
            .flatten()
            .unwrap_or("")
            .to_string()
    }
    fn u8(&self, key: &str, def: u8) -> u8 {
        self.nvs.get_u8(key).ok().flatten().unwrap_or(def)
    }
    /// `Preferences::putBool` speichert ein u8
    fn bool(&self, key: &str, def: bool) -> bool {
        self.u8(key, def as u8) != 0
    }

    pub fn load(&self) -> Settings {
        let login = Login {
            host: self.str("server"),
            port: self.nvs.get_u16("port").ok().flatten().unwrap_or(10024),
            email: self.str("email"),
            password: self.str("pass"),
            callsign: self.str("call"),
            name: self.str("name"),
            city: self.str("city"),
            country: self.str("country"),
            band: self.str("band"),
            room: self.str("room"),
            description: String::new(),
        };
        Settings {
            account: Account {
                wifi_ssid: self.str("ssid"),
                wifi_pass: self.str("wpass"),
                login,
            },
            mode: match self.u8("mode", 0) {
                1 => Mode::Qrl,
                2 => Mode::Qrt,
                _ => Mode::Qrv,
            },
            chat: match self.u8("chat", 0) {
                1 => ChatMode::On,
                2 => ChatMode::Off,
                _ => ChatMode::Auto,
            },
            preset: self.u8("preset", 0),
            skin: self.u8("skin", 0),
            brightness: self.u8("bright", 80),
            volume: self.u8("vol", 80),
            mic_gain: self.u8("micgain", 60),
            auto_update: self.bool("autoupd", true),
            rotation: self.u8("rot", 0) & 3,
            mic_clock: self.u8("micclk", 0),
            ptt_mode_toggle: self.bool("pttmode", false),
            ptt_key_type: self.u8("pttk_t", 0),
            ptt_key_value: self.nvs.get_u32("pttk_v").ok().flatten().unwrap_or(0),
        }
    }

    pub fn save_account(&mut self, a: &Account) -> anyhow::Result<()> {
        let l = &a.login;
        for (k, v) in [
            ("ssid", &a.wifi_ssid),
            ("wpass", &a.wifi_pass),
            ("server", &l.host),
            ("email", &l.email),
            ("pass", &l.password),
            ("call", &l.callsign),
            ("name", &l.name),
            ("city", &l.city),
            ("country", &l.country),
            ("band", &l.band),
            ("room", &l.room),
        ] {
            self.nvs.set_str(k, v)?;
        }
        self.nvs.set_u16("port", l.port)?;
        Ok(())
    }

    pub fn save_u8(&mut self, key: &str, v: u8) -> anyhow::Result<()> {
        Ok(self.nvs.set_u8(key, v)?)
    }

    /// Wahrheitswert wie `Preferences::putBool` (als u8)
    pub fn save_bool(&mut self, key: &str, v: bool) -> anyhow::Result<()> {
        self.save_u8(key, v as u8)
    }

    pub fn save_u32(&mut self, key: &str, v: u32) -> anyhow::Result<()> {
        Ok(self.nvs.set_u32(key, v)?)
    }
}
