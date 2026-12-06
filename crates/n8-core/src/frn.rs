//! FreeRadioNetwork-Client – Protokoll wie im N8-Client (`lib/frn/frn_client.dart`), SvxLink QsoFrn und
//! N8 Crosslink. Ohne Netzwerk-Code: Die Plattform verbindet den TCP-Socket, reicht empfangene Bytes an
//! [`Client::feed`] weiter und verschickt, was der Client über [`Host::send`] liefert.
//!
//! ```text
//! Anmeldung:  CT:<VX>2014003</VX><EA>…</EA><PW>…</PW><ON>Rufzeichen, Name</ON><CL>2</CL><BC>…</BC>
//!             <DS>…</DS><NN>Land</NN><CT>Ort</CT><NT>Raum</NT>\r\n
//! Server:     Protokollversion, dann <MT>…</MT><SV>…</SV><AL>OK|ADMIN|OWNER|NETOWNER|WRONG|BLOCK</AL><BN>…</BN><BP>…</BP><ID>…</ID>
//! Danach fragt der Client mit „P“ ab; der Server antwortet mit einem Typ-Byte:
//!   0 nichts · 1 Sendefreigabe (+2 Byte) · 2 Sprache (+2 Byte Sprecher +325 Byte GSM)
//!   3 Client-Liste (+2 Byte, Zähler, Zeilen) · 4 Text (3 Zeilen: Absender-ID, Text, A|P)
//!   5 Räume · 6 Admins · 7 Zugangsliste · 8 Sperrliste · 9 Stummliste · 10 Zugangsmodus
//! Senden:     TX0 → Freigabe (Typ 1) → je 200 ms „TX1\r\n“ + 325 Byte GSM → RX0
//! Text:       TM:<ID>Client-ID oder leer</ID><MS>Text</MS>
//! ```

use alloc::boxed::Box;
use alloc::format;
use alloc::string::String;
use alloc::vec::Vec;

use crate::gsm::{self, PACKET_BYTES, PACKET_SAMPLES};
use crate::text::{
    self, atoi, latin1_to_utf8, strip_html, tag, tag_str, tag_utf8, trim_spaces, utf8_to_latin1,
};

pub const MAX_STATIONS: usize = 64;
pub const MAX_ROOMS: usize = 32;
const MAX_LINES: usize = 96;
const MAX_BUFFER: usize = 65536; // so groß wird kein FRN-Paket

const RX_TIMEOUT_MS: u32 = 900;
const KEEPALIVE_MS: u32 = 1000;
const DEAD_MS: u32 = 30000;
const TX_GRANT_MS: u32 = 3000;
const POLL_IDLE_MS: u32 = 20;
const LOGIN_TIMEOUT_MS: u32 = 15000;

/// Eine Station in der Client-Liste des Raums.
#[derive(Clone, Debug, Default, PartialEq, Eq)]
pub struct Station {
    pub callsign: String,
    pub name: String,
    pub city: String,
    pub country: String,
    pub band: String,
    pub id: String,
    pub ip: String,
    /// `'0'` Crosslink, `'1'` Gateway, `'2'` PC
    pub kind: char,
    /// `'0'` da, `'1'` nicht verfügbar, `'2'` abwesend
    pub status: char,
    pub muted: bool,
}

/// Anmeldedaten (UTF-8, der Client wandelt nach Latin-1).
#[derive(Clone, Debug, Default)]
pub struct Login {
    pub host: String,
    pub port: u16,
    pub email: String,
    pub password: String,
    pub callsign: String,
    pub name: String,
    pub band: String,
    pub description: String,
    pub country: String,
    pub city: String,
    pub room: String,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq, Default)]
pub enum State {
    #[default]
    Offline,
    Connecting,
    LoggingIn,
    Online,
    Error,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq, Default)]
pub enum Tx {
    #[default]
    Idle,
    Waiting,
    On,
}

/// Ereignisse an die Plattform. Listen (Stationen, Räume) liest sie danach über den Client.
#[derive(Debug)]
pub enum Event<'a> {
    State {
        state: State,
        text: &'a str,
        fatal: bool,
    },
    Stations,
    Rooms,
    Text {
        from_id: &'a str,
        text: &'a str,
        private: bool,
    },
    /// Sprecher als Index (1-basiert) in der Stationsliste
    RxStart {
        index: u16,
    },
    RxAudio {
        index: u16,
        pcm: &'a [i16; PACKET_SAMPLES],
    },
    RxEnd,
    Tx {
        tx: Tx,
        reason: &'a str,
    },
    /// level 0 Info, 1 Warnung, 2 Fehler
    Info {
        level: u8,
        text: &'a str,
    },
}

/// Verbindung zur Plattform: Bytes verschicken und Ereignisse annehmen.
pub trait Host {
    fn send(&mut self, data: &[u8]);
    fn event(&mut self, ev: Event<'_>);
}

/// Die Verbindung muss neu aufgebaut werden (Protokollfehler, Zeitüberschreitung, Anmeldung abgelehnt).
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct Reconnect;

#[derive(Default)]
pub struct Client {
    pub login: Login,
    pub state: State,
    pub access: String,
    pub server_version: String,
    pub own_id: String,
    pub backup_host: String,
    pub backup_port: u16,
    pub net_info: String,
    pub stations: Vec<Station>,
    pub rooms: Vec<String>,
    pub talker_from_list: u16,
    pub rtt_ms: f32,
    pub tx: Tx,
    pub tx_packets: u32,

    buf: Vec<u8>,
    phase: u8, // 0 Version, 1 Antwort, 2 online
    last_rx_ms: u32,
    rx_last_voice_ms: u32,
    p_due_ms: u32,
    p_sent_ms: u32,
    rx_active: bool,
    rx_index: u16,
    pcm: Option<Box<[i16; PACKET_SAMPLES]>>,
    gsm_rx: Option<Box<gsm::Decoder>>,
    gsm_tx: Option<Box<gsm::Encoder>>,

    tx_wait_since: u32,
    tx_buf: Vec<i16>,
    tx_pending: Vec<[u8; PACKET_BYTES]>,
    tx_late_end: bool,
    now: u32,
}

/// Zeile ab `off`: (Länge inkl. Zeilenende, Textlänge ohne CR/LF) oder None, wenn unvollständig.
fn line_at(buf: &[u8], off: usize) -> Option<(usize, usize)> {
    let nl = buf.get(off..)?.iter().position(|&b| b == b'\n')?;
    let mut l = nl;
    if l > 0 && buf[off + l - 1] == b'\r' {
        l -= 1;
    }
    Some((nl + 1, l))
}

/// Liste ab `off`: „N\r\n“ + N Zeilen. Liefert Gesamtlänge und die Zeilen (höchstens MAX_LINES).
fn list_at(buf: &[u8], off: usize) -> Option<(usize, Vec<(usize, usize)>)> {
    let (n0, tl) = line_at(buf, off)?;
    let n = atoi(&buf[off..off + tl]).max(0) as usize;
    let mut pos = off + n0;
    let mut lines = Vec::new();
    for _ in 0..n {
        let (used, l) = line_at(buf, pos)?;
        if lines.len() < MAX_LINES {
            lines.push((pos, l));
        }
        pos += used;
    }
    Some((pos - off, lines))
}

fn parse_station(line: &[u8]) -> Station {
    let on = tag_utf8(line, "ON");
    let (call, name) = match on.find(',') {
        Some(i) => (&on[..i], trim_spaces(&on[i + 1..])),
        None => (&on[..], ""),
    };
    let first = |t: &str, d: char| {
        tag(line, t)
            .and_then(|b| b.first().copied())
            .map(|b| b as char)
            .unwrap_or(d)
    };
    Station {
        callsign: trim_spaces(call).into(),
        name: name.into(),
        city: tag_utf8(line, "CT"),
        country: tag_utf8(line, "NN"),
        band: tag_utf8(line, "BC"),
        id: tag_str(line, "ID"),
        ip: tag_str(line, "IP"),
        kind: first("CL", '2'),
        status: first("S", '0'),
        muted: first("M", '0') == '1',
    }
}

impl Client {
    pub fn new() -> Self {
        Self {
            buf: Vec::with_capacity(8192),
            ..Default::default()
        }
    }

    fn cmd(&mut self, host: &mut impl Host, text: &[u8]) {
        if text == b"P" && self.p_sent_ms == 0 {
            self.p_sent_ms = if self.now != 0 { self.now } else { 1 };
        }
        host.send(text);
        host.send(b"\r\n");
    }

    fn set_state(&mut self, host: &mut impl Host, s: State, text: &str, fatal: bool) {
        self.state = s;
        host.event(Event::State {
            state: s,
            text,
            fatal,
        });
    }

    fn rx_stop(&mut self, host: &mut impl Host) {
        if !self.rx_active {
            return;
        }
        self.rx_active = false;
        host.event(Event::RxEnd);
    }

    fn on_voice(&mut self, host: &mut impl Host, index: u16, data: &[u8; PACKET_BYTES]) {
        if self.rx_active && index != self.rx_index {
            self.rx_stop(host);
        }
        if !self.rx_active {
            self.rx_active = true;
            self.rx_index = index;
            self.gsm_rx = Some(Box::new(gsm::Decoder::new()));
            host.event(Event::RxStart { index });
        }
        self.rx_last_voice_ms = self.now;
        let pcm = self
            .pcm
            .get_or_insert_with(|| Box::new([0; PACKET_SAMPLES]));
        if let Some(dec) = self.gsm_rx.as_mut() {
            dec.decode_packet(data, pcm);
        }
        host.event(Event::RxAudio { index, pcm });
    }

    fn send_voice(&mut self, host: &mut impl Host, pkt: &[u8; PACKET_BYTES]) {
        host.send(b"TX1\r\n");
        host.send(pkt);
        self.tx_packets += 1;
    }

    fn tx_close(&mut self, host: &mut impl Host, reason: &str) {
        self.cmd(host, b"RX0");
        self.tx = Tx::Idle;
        self.tx_late_end = false;
        self.tx_pending.clear();
        self.tx_buf.clear();
        host.event(Event::Tx {
            tx: Tx::Idle,
            reason,
        });
    }

    fn on_do_tx(&mut self, host: &mut impl Host) {
        match self.tx {
            Tx::Waiting => {
                self.tx = Tx::On;
                host.event(Event::Tx {
                    tx: Tx::On,
                    reason: "",
                });
                for pkt in core::mem::take(&mut self.tx_pending) {
                    self.send_voice(host, &pkt);
                }
                if self.tx_late_end {
                    self.tx_close(host, "");
                }
            }
            Tx::Idle => self.cmd(host, b"RX0"), // verspätete Freigabe – sofort wieder abgeben
            Tx::On => {}
        }
    }

    /// Verarbeitet ein vollständiges Paket am Pufferanfang; Some(verbrauchte Bytes), Some(0) = unvollständig.
    fn parse_one(&mut self, host: &mut impl Host) -> Result<usize, Reconnect> {
        if self.phase < 2 {
            let Some((used, tl)) = line_at(&self.buf, 0) else {
                return Ok(0);
            };
            let line: Vec<u8> = self.buf[..tl].to_vec();
            if self.phase == 0 {
                self.server_version = String::from_utf8_lossy(&line).into_owned();
                self.phase = 1;
                return Ok(used);
            }
            self.access = tag_str(&line, "AL");
            if let Some(sv) = tag(&line, "SV") {
                self.server_version = String::from_utf8_lossy(sv).into_owned();
            }
            self.own_id = tag_str(&line, "ID");
            self.backup_host = tag_str(&line, "BN");
            self.backup_port = tag(&line, "BP").map(atoi).unwrap_or(0) as u16;
            self.net_info = strip_html(&tag_utf8(&line, "MT"));
            let refused = match self.access.as_str() {
                "WRONG" => Some("FRN-Anmeldung abgelehnt: E-Mail oder Passwort falsch (oder Konto noch nicht freigeschaltet)."),
                "BLOCK" => Some("FRN-Anmeldung abgelehnt: dieses Konto ist auf dem Server gesperrt."),
                _ => None,
            };
            if let Some(m) = refused {
                host.event(Event::Info { level: 2, text: m });
                self.set_state(host, State::Error, m, true);
                return Err(Reconnect);
            }
            if self.access.is_empty() {
                host.event(Event::Info {
                    level: 2,
                    text: "Unerwartete Antwort des FRN-Servers",
                });
                self.set_state(host, State::Error, "Unerwartete Antwort des Servers", false);
                return Err(Reconnect);
            }
            self.phase = 2;
            let t = format!("{} · {}", self.login.room, self.access);
            self.set_state(host, State::Online, &t, false);
            self.cmd(host, b"RX0");
            self.cmd(host, b"P");
            return Ok(used);
        }

        let Some(&kind) = self.buf.first() else {
            return Ok(0);
        };
        match kind {
            0 => {
                self.p_due_ms = self.now.wrapping_add(POLL_IDLE_MS);
                Ok(1)
            }
            1 => {
                if self.buf.len() < 3 {
                    return Ok(0);
                }
                self.on_do_tx(host);
                Ok(3)
            }
            2 => {
                if self.buf.len() < 3 + PACKET_BYTES {
                    return Ok(0);
                }
                let index = u16::from_be_bytes([self.buf[1], self.buf[2]]);
                let mut data = [0u8; PACKET_BYTES];
                data.copy_from_slice(&self.buf[3..3 + PACKET_BYTES]);
                self.on_voice(host, index, &data);
                self.cmd(host, b"P");
                Ok(3 + PACKET_BYTES)
            }
            3 => {
                if self.buf.len() < 3 {
                    return Ok(0);
                }
                let Some((used, lines)) = list_at(&self.buf, 3) else {
                    return Ok(0);
                };
                self.talker_from_list = u16::from_be_bytes([self.buf[1], self.buf[2]]);
                if self.talker_from_list == 0
                    && self.rx_active
                    && self.now.wrapping_sub(self.rx_last_voice_ms) > 400
                {
                    self.rx_stop(host);
                }
                self.stations = lines
                    .iter()
                    .take(MAX_STATIONS)
                    .map(|&(o, l)| parse_station(&self.buf[o..o + l]))
                    .collect();
                host.event(Event::Stations);
                self.cmd(host, b"P");
                Ok(3 + used)
            }
            4 => {
                let Some((used, lines)) = list_at(&self.buf, 1) else {
                    return Ok(0);
                };
                if lines.len() >= 2 {
                    let field = |i: usize| &self.buf[lines[i].0..lines[i].0 + lines[i].1];
                    let from = String::from_utf8_lossy(field(0)).into_owned();
                    let msg = strip_html(&latin1_to_utf8(field(1)));
                    let private = lines.len() > 2
                        && matches!(text::trim_spaces_bytes(field(2)).first(), Some(b'P' | b'p'));
                    host.event(Event::Text {
                        from_id: &from,
                        text: &msg,
                        private,
                    });
                }
                self.cmd(host, b"P");
                Ok(1 + used)
            }
            5 => {
                let Some((used, lines)) = list_at(&self.buf, 1) else {
                    return Ok(0);
                };
                self.rooms = lines
                    .iter()
                    .map(|&(o, l)| strip_html(&latin1_to_utf8(&self.buf[o..o + l])))
                    .filter(|r| !r.is_empty())
                    .take(MAX_ROOMS)
                    .collect();
                host.event(Event::Rooms);
                self.cmd(host, b"P");
                Ok(1 + used)
            }
            6..=10 => {
                // Moderationslisten: hier nicht angezeigt, nur überspringen
                let Some((used, _)) = list_at(&self.buf, 1) else {
                    return Ok(0);
                };
                self.cmd(host, b"P");
                Ok(1 + used)
            }
            t => {
                let m = format!("Unbekannter FRN-Pakettyp {t} – Verbindung wird neu aufgebaut");
                host.event(Event::Info { level: 1, text: &m });
                Err(Reconnect)
            }
        }
    }

    /// TCP steht: Anmeldung senden.
    pub fn begin(&mut self, host: &mut impl Host, login: &Login, now: u32) {
        self.login = login.clone();
        self.now = now;
        self.buf.clear();
        self.phase = 0;
        self.access.clear();
        self.own_id.clear();
        self.stations.clear();
        self.rooms.clear();
        self.last_rx_ms = now;
        self.p_due_ms = 0;
        self.p_sent_ms = 0;
        self.tx = Tx::Idle;
        self.rx_active = false;
        self.set_state(host, State::LoggingIn, &login.room, false);

        let l = |s: &str| utf8_to_latin1(s, true);
        let who = format!("{}, {}", login.callsign, login.name);
        let mut line = Vec::with_capacity(256);
        let mut field = |t: &str, v: &[u8]| {
            line.extend_from_slice(b"<");
            line.extend_from_slice(t.as_bytes());
            line.extend_from_slice(b">");
            line.extend_from_slice(v);
            line.extend_from_slice(b"</");
            line.extend_from_slice(t.as_bytes());
            line.extend_from_slice(b">");
        };
        field("VX", b"2014003");
        field("EA", &l(&login.email));
        field("PW", &l(&login.password));
        field("ON", &l(&who));
        field("CL", b"2");
        field("BC", &l(&login.band));
        field("DS", &l(&login.description));
        field("NN", &l(&login.country));
        field("CT", &l(&login.city));
        field("NT", &l(&login.room));
        let mut out = b"CT:".to_vec();
        out.extend_from_slice(&line);
        self.cmd(host, &out);
    }

    /// TCP getrennt.
    pub fn end(&mut self, host: &mut impl Host, reason: &str) {
        self.rx_stop(host);
        if self.tx != Tx::Idle {
            self.tx = Tx::Idle;
            host.event(Event::Tx {
                tx: Tx::Idle,
                reason: "Verbindung getrennt",
            });
        }
        self.stations.clear();
        host.event(Event::Stations);
        self.buf.clear();
        self.phase = 0;
        if self.state != State::Error {
            self.set_state(host, State::Offline, reason, false);
        }
    }

    /// Empfangene Bytes. `Err` = Protokollfehler, Verbindung neu aufbauen.
    pub fn feed(&mut self, host: &mut impl Host, data: &[u8], now: u32) -> Result<(), Reconnect> {
        self.now = now;
        self.last_rx_ms = now;
        if self.p_sent_ms != 0 {
            let ms = now.wrapping_sub(self.p_sent_ms) as f32;
            self.rtt_ms = if self.rtt_ms == 0.0 {
                ms
            } else {
                self.rtt_ms * 0.9 + ms * 0.1
            };
            self.p_sent_ms = 0;
        }
        if self.buf.len() + data.len() > MAX_BUFFER {
            return Err(Reconnect);
        }
        self.buf.extend_from_slice(data);
        loop {
            let used = self.parse_one(host)?;
            if used == 0 {
                break;
            }
            self.buf.drain(..used);
        }
        Ok(())
    }

    /// Regelmäßig aufrufen (alle 10–50 ms). `Err`, wenn der Server nicht mehr antwortet.
    pub fn tick(&mut self, host: &mut impl Host, now: u32) -> Result<(), Reconnect> {
        self.now = now;
        let since_rx = now.wrapping_sub(self.last_rx_ms);
        if self.phase != 2 {
            return if since_rx > LOGIN_TIMEOUT_MS {
                Err(Reconnect)
            } else {
                Ok(())
            };
        }
        if self.p_due_ms != 0 && now.wrapping_sub(self.p_due_ms) as i32 >= 0 {
            self.p_due_ms = 0;
            self.cmd(host, b"P");
        } else if since_rx > KEEPALIVE_MS && self.p_sent_ms == 0 {
            self.cmd(host, b"P");
        }
        if self.rx_active && now.wrapping_sub(self.rx_last_voice_ms) > RX_TIMEOUT_MS {
            self.rx_stop(host);
        }
        if self.tx == Tx::Waiting && now.wrapping_sub(self.tx_wait_since) > TX_GRANT_MS {
            host.event(Event::Info {
                level: 1,
                text: "Keine Sendefreigabe vom Server (Raum belegt oder stumm geschaltet)",
            });
            self.tx_close(host, "keine Freigabe");
        }
        if since_rx > DEAD_MS {
            return Err(Reconnect);
        }
        Ok(())
    }

    /// Senden beginnen (TX0); Sprache wird bis zur Freigabe vorgehalten.
    pub fn tx_begin(&mut self, host: &mut impl Host) {
        if self.state != State::Online {
            return;
        }
        self.gsm_tx = Some(Box::new(gsm::Encoder::new()));
        self.tx_buf.clear();
        self.tx_pending.clear();
        self.tx_late_end = false;
        self.tx_packets = 0;
        self.tx = Tx::Waiting;
        self.tx_wait_since = self.now;
        host.event(Event::Tx {
            tx: Tx::Waiting,
            reason: "",
        });
        self.cmd(host, b"TX0");
    }

    fn tx_packet(&mut self, host: &mut impl Host) {
        let mut pcm = [0i16; PACKET_SAMPLES];
        pcm[..self.tx_buf.len()].copy_from_slice(&self.tx_buf);
        self.tx_buf.clear();
        let mut pkt = [0u8; PACKET_BYTES];
        if let Some(enc) = self.gsm_tx.as_mut() {
            enc.encode_packet(&pcm, &mut pkt);
        }
        if self.tx == Tx::On {
            self.send_voice(host, &pkt);
        } else if self.tx_pending.len() < 8 {
            self.tx_pending.push(pkt);
        }
    }

    /// Mikrofon-Samples (8 kHz, 16 Bit mono) beim Senden.
    pub fn tx_audio(&mut self, host: &mut impl Host, mut pcm: &[i16]) {
        if self.tx == Tx::Idle || self.gsm_tx.is_none() {
            return;
        }
        while !pcm.is_empty() {
            let k = (PACKET_SAMPLES - self.tx_buf.len()).min(pcm.len());
            self.tx_buf.extend_from_slice(&pcm[..k]);
            pcm = &pcm[k..];
            if self.tx_buf.len() == PACKET_SAMPLES {
                self.tx_packet(host);
            }
        }
    }

    /// Senden beenden: Rest auffüllen und schicken, dann RX0.
    pub fn tx_end(&mut self, host: &mut impl Host) {
        if self.tx == Tx::Idle {
            return;
        }
        if !self.tx_buf.is_empty() && self.gsm_tx.is_some() {
            self.tx_packet(host);
        }
        if self.tx == Tx::Waiting {
            self.tx_late_end = true; // Freigabe kommt evtl. noch – dann Vorrat senden und beenden
            return;
        }
        self.tx_close(host, "");
    }

    /// Textnachricht an alle (`to_id` leer) oder privat.
    pub fn send_text(&mut self, host: &mut impl Host, msg: &str, to_id: &str) {
        let m = utf8_to_latin1(msg, true);
        let m = text::trim_spaces_bytes(&m);
        if m.is_empty() {
            return;
        }
        let mut line = b"TM:<ID>".to_vec();
        line.extend_from_slice(to_id.as_bytes());
        line.extend_from_slice(b"</ID><MS>");
        line.extend_from_slice(m);
        line.extend_from_slice(b"</MS>");
        self.cmd(host, &line);
    }

    /// Eigener Status: 0 da, 1 nicht verfügbar, 2 abwesend.
    pub fn set_status(&mut self, host: &mut impl Host, status: u8) {
        self.cmd(host, format!("ST:{status}").as_bytes());
    }

    /// Station nach Index (1-basiert, wie im Sprachpaket).
    pub fn station_by_index(&self, index: u16) -> Option<&Station> {
        (index as usize)
            .checked_sub(1)
            .and_then(|i| self.stations.get(i))
    }

    pub fn station_by_id(&self, id: &str) -> Option<&Station> {
        self.stations.iter().find(|s| s.id == id)
    }

    pub fn is_receiving(&self) -> bool {
        self.rx_active
    }
}
