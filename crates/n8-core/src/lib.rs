//! Kern von N8-WalkiTalki ohne Plattform-Code.
//!
//! - [`frn`]: FreeRadioNetwork-Client (Protokoll wie im N8-Client), bekommt empfangene Bytes und liefert
//!   zu sendende Bytes und Ereignisse über [`frn::Host`]. Läuft auf dem ESP32 und im Test auf dem PC.
//! - [`gsm`]: GSM 06.10 Full Rate im WAV49-Format, bit-genau wie libgsm.
//! - [`text`]: Latin-1/UTF-8 und kleine Textwerkzeuge für das FRN-Protokoll.
#![cfg_attr(not(feature = "std"), no_std)]
#![forbid(unsafe_code)]

extern crate alloc;

pub mod frn;
pub mod gsm;
pub mod text;
