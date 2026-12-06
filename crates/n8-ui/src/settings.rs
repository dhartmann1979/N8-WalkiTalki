//! Einstellungen: Hinweise der Übersicht, Suche und Hardware-Seite (wie in `src/ui/n8_ui.c`).

use crate::{theme, Cfg, HwSection, Kv};
use slint::{Model, ModelRc, SharedString, VecModel};

/// Seiten der Einstellungen (Reihenfolge wie in `Pages` in `ui/settings.slint`)
pub const ACCOUNT: i32 = 0;
pub const NET: i32 = 1;
pub const AUDIO: i32 = 2;
pub const PTT: i32 = 3;
pub const LOOK: i32 = 4;
pub const UPDATE: i32 = 5;
pub const DATA: i32 = 6;
pub const HARDWARE: i32 = 7;
pub const ABOUT: i32 = 8;
pub const COUNT: usize = 9;

/// Titel, Hinweis und Suchbegriffe je Seite
const SEARCH: [(&str, &str, &str); COUNT] = [
    ("Konto & Server", "FRN-Konto, Server, Verbinden", "rufzeichen passwort e-mail raum frn"),
    ("Netz & WLAN", "WLAN, Verbindung, Signal", "wlan wifi ssid internet"),
    ("Audio", "Lautstärke, Mikrofon, Test", "ton lautsprecher mikrofon test verstärkung"),
    ("PTT & Tasten", "Sendetaste, Halten oder Umschalten", "sendetaste taste umschalten halten"),
    (
        "Darstellung",
        "Stilvorlagen, Funk-Ansicht, Chat, Display",
        "farbe design farbprofil funkgerät chat helligkeit display drehen ausrichtung hochkant quer",
    ),
    ("Update & Version", "Version, automatische Updates", "update version firmware"),
    ("Daten & SD-Karte", "Sichern, Wiederherstellen, Datenbank", "sd karte sichern backup datenbank formatieren"),
    ("Hardware", "Gerät, Prozessor, Speicher, Mikrofon", "hardware chip speicher psram akku mac"),
    ("Über", "Version, Lizenzen, Impressum, Datenschutz", "über lizenz projekt impressum datenschutz"),
];

fn model<T: Clone + 'static>(v: Vec<T>) -> ModelRc<T> {
    ModelRc::new(VecModel::from(v))
}

/// Namen der Farbprofile und Designs eintragen
pub fn init(cfg: &Cfg<'_>) {
    cfg.set_preset_names(model(
        theme::PRESETS
            .iter()
            .map(|p| SharedString::from(p.name))
            .collect(),
    ));
    cfg.set_skin_names(model(
        theme::SKINS
            .iter()
            .map(|s| SharedString::from(s.name))
            .collect(),
    ));
}

/// Treffer der Suche je Seite (Groß-/Kleinschreibung egal)
pub fn search(q: &str) -> [bool; COUNT] {
    let q = q.trim().to_lowercase();
    core::array::from_fn(|i| {
        let (t, n, k) = SEARCH[i];
        q.is_empty()
            || t.to_lowercase().contains(&q)
            || n.to_lowercase().contains(&q)
            || k.contains(&q)
    })
}

pub fn set_search(cfg: &Cfg<'_>, q: &str) {
    cfg.set_hits(model(search(q).to_vec()));
}

/// Was die Hinweise der Übersicht brauchen, das nicht in `Cfg` steht
pub struct NoteState<'a> {
    pub wifi_up: bool,
    pub device: &'a str,
    pub width: u32,
    pub height: u32,
}

/// Hinweise unter den Namen der Übersicht – wie im N8-Client teils mit dem aktuellen Stand
pub fn refresh_notes(cfg: &Cfg<'_>, s: &NoteState<'_>) {
    let mut notes: Vec<SharedString> = vec![SharedString::new(); COUNT];
    let call = cfg.get_callsign();
    if !call.is_empty() {
        let name = cfg.get_name();
        notes[ACCOUNT as usize] = if name.is_empty() {
            call.clone()
        } else {
            format!("{call} · {name}").into()
        };
    }
    let ssid = cfg.get_wifi_ssid();
    if !ssid.is_empty() {
        notes[NET as usize] = format!(
            "{ssid} · {}",
            if s.wifi_up {
                "verbunden"
            } else {
                "nicht verbunden"
            }
        )
        .into();
    }
    notes[AUDIO as usize] = format!(
        "Lautstärke {} % · Mikrofon {} · Test",
        cfg.get_volume(),
        cfg.get_mic_value()
    )
    .into();
    let key = cfg.get_ptt_key();
    notes[PTT as usize] = if key.is_empty() {
        "PTT auf dem Display · Taste anlernen".into()
    } else {
        format!(
            "{key} · {}",
            if cfg.get_ptt_toggle() {
                "Umschalten"
            } else {
                "Halten"
            }
        )
        .into()
    };
    let p = cfg.get_preset().clamp(0, theme::PRESETS.len() as i32 - 1) as usize;
    let k = cfg.get_skin().clamp(0, theme::SKINS.len() as i32 - 1) as usize;
    notes[LOOK as usize] = format!("{} · {}", theme::PRESETS[p].name, theme::SKINS[k].name).into();
    notes[UPDATE as usize] = format!(
        "Version {} · automatisch {}",
        cfg.get_version(),
        if cfg.get_auto_update() { "an" } else { "aus" }
    )
    .into();
    let sd = cfg.get_sd_text();
    if let Some(first) = sd.lines().next().filter(|l| !l.is_empty()) {
        notes[DATA as usize] = first.into();
    }
    notes[HARDWARE as usize] = format!("{} · {}×{}", s.device, s.width, s.height).into();
    cfg.set_notes(model(notes));
}

fn hw_icon(title: &str) -> &'static str {
    if title.contains("Mikrofon") || title.contains("Ton") {
        "\u{f130}"
    } else if title.contains("Akku") {
        "\u{f240}"
    } else if title.contains("Netz") || title.contains("WLAN") {
        "\u{f1eb}"
    } else if title.contains("Speicher") || title.contains("Prozessor") {
        "\u{f2db}"
    } else if title.contains("SD") {
        "\u{f7c2}"
    } else {
        "\u{f013}"
    }
}

/// Hardware-Infos: „#Titel“ beginnt einen Abschnitt, „Name\tWert“ ist eine Zeile darin
pub fn parse_hw(text: &str) -> Vec<HwSection> {
    let mut out: Vec<(String, Vec<Kv>)> = Vec::new();
    for line in text.lines() {
        if let Some(t) = line.strip_prefix('#') {
            out.push((t.to_string(), Vec::new()));
        } else if let (Some((k, v)), Some(sec)) = (line.split_once('\t'), out.last_mut()) {
            sec.1.push(Kv {
                key: k.into(),
                value: v.into(),
            });
        }
    }
    out.into_iter()
        .map(|(t, rows)| HwSection {
            icon: hw_icon(&t).into(),
            title: t.into(),
            rows: model(rows),
        })
        .collect()
}

/// Hardware-Seite setzen. Bei gleichem Aufbau werden nur die Werte erneuert (kein Neuaufbau).
pub fn set_hw(cfg: &Cfg<'_>, text: &str) {
    let new = parse_hw(text);
    let cur = cfg.get_hw();
    let same = cur.row_count() == new.len()
        && cur.iter().zip(&new).all(|(a, b)| {
            a.title == b.title
                && a.rows.row_count() == b.rows.row_count()
                && a.rows
                    .iter()
                    .zip(b.rows.iter())
                    .all(|(x, y)| x.key == y.key)
        });
    if same {
        for (a, b) in cur.iter().zip(&new) {
            for (i, r) in b.rows.iter().enumerate() {
                if a.rows.row_data(i).is_some_and(|o| o.value != r.value) {
                    a.rows.set_row_data(i, r);
                }
            }
        }
        return;
    }
    cfg.set_hw(model(new));
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn search_finds_keywords() {
        let h = search("wlan");
        assert!(h[NET as usize] && !h[AUDIO as usize]);
        assert!(search("").iter().all(|&b| b));
        assert!(search("Helligkeit")[LOOK as usize]);
    }

    #[test]
    fn hw_sections() {
        let s = parse_hw("#Gerät\nModell\tT-Deck\nDisplay\t320×240\n#Akku & Netz\nAkku\t78 %");
        assert_eq!(s.len(), 2);
        assert_eq!(s[0].rows.row_count(), 2);
        assert_eq!(s[1].icon, "\u{f240}");
    }
}
