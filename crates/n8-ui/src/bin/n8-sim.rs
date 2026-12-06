//! PC-Simulator der Slint-Oberfläche: rendert Szenen mit demselben Software-Renderer wie das Gerät
//! und speichert sie als PNG.
//!
//! Aufruf: `cargo run --release --features sim --bin n8-sim -- [Zielordner]`

use n8_ui::{scope, settings, theme, App, Cfg, ChatLine, Look, RadioState, Station, M};
use slint::platform::software_renderer::{MinimalSoftwareWindow, RepaintBufferType, Rgb565Pixel};
use slint::ComponentHandle;
use slint::{ModelRc, SharedString, VecModel};
use std::rc::Rc;

struct Sim {
    window: Rc<MinimalSoftwareWindow>,
}

impl slint::platform::Platform for Sim {
    fn create_window_adapter(
        &self,
    ) -> Result<Rc<dyn slint::platform::WindowAdapter>, slint::PlatformError> {
        Ok(self.window.clone())
    }
}

#[derive(Clone, Copy, PartialEq)]
enum Ex {
    None,
    Rooms,
    Dtmf,
    Toast,
}

#[derive(Clone, Copy, PartialEq)]
enum St {
    Idle,
    Rx,
    Tx,
    Offline,
}

struct Scene {
    file: &'static str,
    w: u32,
    h: u32,
    state: St,
    mode: i32,
    preset: usize,
    skin: usize,
    mono: bool,
    ptt_key: bool,
    battery: bool,
    chat: bool,
    page: i32,
    ex: Ex,
    cat: i32,
    scroll: f32,
    ptt_name: &'static str,
    forced: bool,
    click: Option<(f32, f32)>,
}

const fn sc(file: &'static str, w: u32, h: u32, state: St) -> Scene {
    Scene {
        file,
        w,
        h,
        state,
        mode: 0,
        preset: 0,
        skin: 0,
        mono: false,
        ptt_key: false,
        battery: true,
        chat: matches!(file.as_bytes()[1], b'd' | b'e'),
        page: 0,
        ex: Ex::None,
        cat: -1,
        scroll: 0.0,
        ptt_name: "",
        forced: false,
        click: None,
    }
}

fn scenes() -> Vec<Scene> {
    let mut v = vec![
        sc("tdeck-funk", 320, 240, St::Rx),
        sc("tdeck-bereit", 320, 240, St::Idle),
        sc("tdeck-senden", 320, 240, St::Tx),
        sc("tdeck-offline", 320, 240, St::Offline),
        Scene {
            mode: 1,
            ..sc("tdeck-qrl", 320, 240, St::Idle)
        },
        Scene {
            mode: 2,
            ..sc("tdeck-qrt", 320, 240, St::Idle)
        },
        sc("tdeck-hochkant", 240, 320, St::Rx),
        Scene {
            page: 1,
            ..sc("tdeck-chat", 320, 240, St::Idle)
        },
        Scene {
            page: 1,
            ..sc("tdeck-hochkant-chat", 240, 320, St::Idle)
        },
        Scene {
            page: 2,
            ..sc("tdeck-stationen", 320, 240, St::Rx)
        },
        Scene {
            ex: Ex::Rooms,
            ..sc("tdeck-raum", 320, 240, St::Idle)
        },
        Scene {
            ex: Ex::Dtmf,
            ..sc("tdeck-dtmf", 320, 240, St::Tx)
        },
        Scene {
            ex: Ex::Toast,
            ..sc("tdeck-meldung", 320, 240, St::Idle)
        },
        Scene {
            ex: Ex::Dtmf,
            battery: false,
            chat: false,
            ..sc("cyd-dtmf", 240, 320, St::Idle)
        },
        Scene {
            ptt_key: true,
            ptt_name: "Leertaste",
            forced: true,
            ..sc("tdeck-ptt-taste", 320, 240, St::Rx)
        },
        Scene {
            battery: false,
            ..sc("cyd-240x320", 240, 320, St::Rx)
        },
        Scene {
            battery: false,
            ..sc("cyd-240x320-senden", 240, 320, St::Tx)
        },
        Scene {
            battery: false,
            ..sc("cyd-480x320", 480, 320, St::Rx)
        },
        Scene {
            battery: false,
            preset: 1,
            ..sc("cyd-320x480", 320, 480, St::Rx)
        },
        Scene {
            ptt_key: true,
            ..sc("tembed-320x170", 320, 170, St::Rx)
        },
        Scene {
            mono: true,
            ..sc("tdeckpro-epaper", 240, 320, St::Rx)
        },
    ];
    let set = |file: &'static str, w, h, cat: i32, scroll: f32| Scene {
        page: 3,
        cat,
        scroll,
        ..sc(file, w, h, St::Idle)
    };
    v.extend([
        set("tdeck-einstellungen", 320, 240, -1, 0.0),
        set("tdeck-konto", 320, 240, settings::ACCOUNT, 0.0),
        set("tdeck-netz", 320, 240, settings::NET, 0.0),
        set("tdeck-wlan", 320, 240, settings::NET, -140.0),
        set("tdeck-audio", 320, 240, settings::AUDIO, 0.0),
        set("tdeck-ton", 320, 240, settings::AUDIO, -190.0),
        Scene {
            ptt_name: "GPIO 0",
            ..set("tdeck-ptt-einstellung", 320, 240, settings::PTT, 0.0)
        },
        set("tdeck-darstellung", 320, 240, settings::LOOK, -230.0),
        set("tdeck-update", 320, 240, settings::UPDATE, 0.0),
        set("tdeck-sd", 320, 240, settings::DATA, 0.0),
        set("tdeck-hardware", 320, 240, settings::HARDWARE, 0.0),
        Scene {
            battery: false,
            ..set("cyd-einstellungen", 240, 320, -1, 0.0)
        },
        Scene {
            battery: false,
            ..set("cyd-sd", 240, 320, settings::DATA, 0.0)
        },
        Scene {
            battery: false,
            ..set("cyd-hardware", 320, 480, settings::HARDWARE, 0.0)
        },
        Scene {
            battery: false,
            ..set("cyd-ueber", 320, 480, settings::ABOUT, -330.0)
        },
        Scene {
            battery: false,
            chat: false,
            click: Some((120.0, 175.0)),
            ..set("cyd-tastatur", 240, 320, settings::ACCOUNT, -200.0)
        },
        Scene {
            battery: false,
            ..set("cyd-480x320-konto", 480, 320, settings::ACCOUNT, -60.0)
        },
    ]);
    for (i, name) in ["bernstein", "gruen", "oled", "feldfunk", "arktis", "roehre"]
        .iter()
        .enumerate()
    {
        // wie im C-Simulator: Arktis mit hellem Profil, Röhre beim Senden mit Bernstein-Profil
        let (preset, state) = match *name {
            "arktis" => (6, St::Rx),
            "roehre" => (3, St::Tx),
            _ => (0, St::Rx),
        };
        v.push(Scene {
            skin: i + 1,
            preset,
            ..sc(leak(format!("design-{name}")), 320, 240, state)
        });
    }
    v.push(Scene {
        preset: 6,
        ..sc("tdeck-daylight", 320, 240, St::Rx)
    });
    v
}

fn leak(s: String) -> &'static str {
    Box::leak(s.into_boxed_str())
}

fn model<T: Clone + 'static>(v: Vec<T>) -> ModelRc<T> {
    ModelRc::new(VecModel::from(v))
}

fn chat() -> ModelRc<ChatLine> {
    let l = |from: &str, time: &str, text: &str, own, system| ChatLine {
        from: from.into(),
        time: time.into(),
        text: text.into(),
        own,
        system,
    };
    model(vec![
        l(
            "",
            "",
            "Willkommen auf der NachtSchicht – Runde jeden Abend ab 21 Uhr.",
            false,
            true,
        ),
        l(
            "DG9ABC · Jürgen",
            "18:56",
            "n'Abend in die Runde! Wer ist heute alles dabei?",
            false,
            false,
        ),
        l(
            "",
            "18:57",
            "Moin Jürgen, ich höre dich 5/9 hier in Minden.",
            true,
            false,
        ),
        l(
            "DL2XYZ · Anke",
            "18:59",
            "Bin auch da – komme gleich über das Relais rein.",
            false,
            false,
        ),
    ])
}

fn stations(rx: bool) -> ModelRc<Station> {
    let list = [
        ("DL2XYZ", "Anke", "Bielefeld - Mitte", false, false),
        ("DG9ABC", "Jürgen", "Minden", false, false),
        ("13DE123", "Mike", "Hannover", false, true),
        ("DO1ADN", "Daniel", "Minden", false, false),
        ("DB0NS", "Relais", "Porta Westfalica", false, false),
        ("DK7QRT", "Petra", "Herford", true, false),
        ("DF3OPS", "Uwe", "Lübbecke", false, false),
    ];
    model(
        list.iter()
            .enumerate()
            .map(|(i, &(call, name, city, muted, away))| Station {
                callsign: call.into(),
                initials: call.chars().take(2).collect::<String>().into(),
                info: format!("{name} · {city}").into(),
                talking: rx && i == 0,
                muted,
                away,
            })
            .collect(),
    )
}

fn state(s: &Scene) -> RadioState {
    let mut st = RadioState {
        net: 2,
        rx: false,
        tx: false,
        bt: true,
        callsign: "".into(),
        info: "".into(),
        talk: "".into(),
        level: 0,
        last: "Zuletzt: DG9ABC · 0:42 · vor 1 Min.".into(),
        mode: s.mode,
        room: "Nachtschicht".into(),
        stations: 7,
        battery: if s.battery { 82 } else { -1 },
        clock: "19:09".into(),
    };
    match s.state {
        St::Rx => {
            st.rx = true;
            st.callsign = "DL2XYZ".into();
            st.info = "Anke · Bielefeld - Mitte".into();
            st.talk = "0:21".into();
            st.level = 80;
        }
        St::Tx => {
            st.tx = true;
            st.callsign = "DO1ADN".into();
            st.info = "Du sendest".into();
            st.talk = "0:14".into();
            st.level = 86;
        }
        St::Offline => st.net = 0,
        St::Idle => {}
    }
    st
}

const HW_DEMO: &str =
    "#Gerät\nModell\tLilyGO T-Deck Plus\nDisplay\t320×240, Touch\nTastatur\tja (I2C 0x55)\n\
PTT-Taste\tTrackball-Klick\n#Prozessor & Speicher\nChip\tESP32-S3 Rev. 0.2, 2 Kerne, 240 MHz\n\
Flash\t16 MB\nPSRAM\t8 MB, frei 7,6 MB\nArbeitsspeicher\tfrei 142 kB (kleinster 98 kB)\n\
Laufzeit\t2 h 14 min\n#Mikrofon\nWandler\tES7210 · 16 kHz → 8 kHz\nKanal\tlinks · Takt normal\n\
Verstärkung\t+30 dB (30 dB Chip + 0 dB digital)\nBit-Güte\t3,41 (sauber)\n#Akku & Netz\n\
Akku\t78 % · 3,98 V\nWLAN\tFunkbude · −58 dBm · Kanal 6\nIP-Adresse\t192.168.1.42\n\
MAC\t34:85:18:A1:B2:C3\nSD-Karte\tSDHC 14,8 GB";

fn device(s: &Scene) -> &'static str {
    match s.file.split('-').next() {
        Some("cyd") if s.w.max(s.h) >= 480 => "CYD 3,5\"",
        Some("cyd") => "CYD 2,8\"",
        Some("tembed") => "T-Embed",
        Some("tdeckpro") => "T-Deck Pro",
        _ => "T-Deck Plus",
    }
}

/// Einstellungen mit denselben Beispieldaten wie der C-Simulator
fn setup_cfg(ui: &App, s: &Scene) {
    let c = ui.global::<Cfg>();
    settings::init(&c);
    c.set_has_keyboard(s.chat);
    c.set_has_touch(true);
    c.set_has_ptt_key(s.ptt_key);
    c.set_version("v0.5.0".into());
    c.set_preset(s.preset as i32);
    c.set_skin(s.skin as i32);
    c.set_volume(80);
    c.set_mic_gain(60);
    // Mikrofon: bis 30 dB im Chip (3-dB-Schritte), der Rest digital
    let want = 60 / 2;
    let a = (want / 3 * 3).min(30);
    c.set_mic_value(format!("+{want} dB").into());
    c.set_mic_detail(
        format!("{a} dB im Mikrofon-Chip + {} dB digital. Normale Sprache: um +12 dB; kratzt es, zurücknehmen.", want - a)
            .into(),
    );
    c.set_ptt_key(s.ptt_name.into());
    c.set_ptt_toggle_forced(s.forced);
    c.set_ptt_toggle(s.forced);
    c.set_wifi_ssid("Funkbude".into());
    c.set_wifi_pass("geheim123".into());
    c.set_server("frn.die-n8schicht.de".into());
    c.set_port("10024".into());
    c.set_email("do1adn@example.org".into());
    c.set_password("geheim".into());
    c.set_callsign("DO1ADN".into());
    c.set_name("Daniel".into());
    c.set_city("Minden - JO42".into());
    c.set_country("Germany".into());
    c.set_band("PC Only".into());
    c.set_room("Nachtschicht".into());
    c.set_net_text(
        "WLAN Funkbude verbunden (192.168.1.42) · FRN online, Server 4.15.0 · Zugang OK".into(),
    );
    c.set_sig_text("WLAN-Signal: −58 dBm (gut)".into());
    c.set_sd_text(
        "SDHC-Karte · 14,8 GB, davon 0,3 GB belegt\nDatenbank: 214 Durchgänge (heute 12), 37 Stationen\nLetzte Sicherung: 28.11. 19:05"
            .into(),
    );
    settings::set_hw(&c, HW_DEMO);
    settings::set_search(&c, "");
    settings::refresh_notes(
        &c,
        &settings::NoteState {
            wifi_up: s.state != St::Offline,
            device: device(s),
            width: s.w,
            height: s.h,
        },
    );
}

fn main() {
    let out = std::env::args()
        .nth(1)
        .unwrap_or_else(|| "sim-shots".into());
    std::fs::create_dir_all(&out).expect("Zielordner anlegen");

    let window = MinimalSoftwareWindow::new(RepaintBufferType::NewBuffer);
    slint::platform::set_platform(Box::new(Sim {
        window: window.clone(),
    }))
    .expect("Plattform");
    let ui = App::new().expect("Oberfläche anlegen");
    ui.show().expect("anzeigen");
    let weak = ui.as_weak();
    ui.on_kb_key(move |k| {
        if let Some(ui) = weak.upgrade() {
            n8_ui::kb_key(&ui, &k);
        }
    });

    for s in scenes() {
        theme::apply(&ui.global::<Look>(), s.preset, s.skin, s.mono);
        n8_ui::set_metrics(&ui.global::<M>(), s.w, s.h);
        let st = state(&s);
        let sstate = if st.tx {
            scope::State::Tx
        } else if st.rx {
            scope::State::Rx
        } else {
            scope::State::Idle
        };
        ui.set_scope_curve(scope::path(&scope::synth(sstate, st.level as u8, 1234)).into());
        ui.set_st(st);
        ui.set_has_battery(s.battery);
        ui.set_has_ptt_key(s.ptt_key);
        ui.set_ptt_key(s.ptt_name.into());
        setup_cfg(&ui, &s);
        ui.set_wifi(s.state != St::Offline);
        ui.set_wifi_bars(if s.state == St::Offline { 0 } else { 3 });
        ui.set_chat_enabled(s.chat);
        ui.set_hw_keyboard(s.chat);
        ui.set_unread(1);
        ui.set_page(s.page);
        ui.set_chat(chat());
        ui.set_stations(stations(s.state == St::Rx));
        let rooms: Vec<SharedString> = ["Test", "Nachtschicht", "Ruhrgebiet", "Hamburg"]
            .map(Into::into)
            .into();
        ui.set_rooms(model(rooms));
        ui.set_rooms_open(s.ex == Ex::Rooms);
        ui.set_dtmf(s.ex == Ex::Dtmf);
        ui.set_toast(if s.ex == Ex::Toast {
            "Passwort falsch – bitte in Konto & Server prüfen".into()
        } else {
            "".into()
        });
        ui.set_toast_error(s.ex == Ex::Toast);
        ui.set_settings_cat(s.cat);
        window.set_size(slint::PhysicalSize::new(s.w, s.h));
        window.request_redraw();
        slint::platform::update_timers_and_animations();
        // Erst nach dem Layout blättern
        window.draw_if_needed(|_| {});
        ui.set_settings_scroll(s.scroll);
        ui.set_kb_hidden(false);
        if let Some((x, y)) = s.click {
            use slint::platform::{PointerEventButton, WindowEvent};
            let position = slint::LogicalPosition::new(x, y);
            window.draw_if_needed(|_| {});
            window.dispatch_event(WindowEvent::PointerPressed {
                position,
                button: PointerEventButton::Left,
            });
            window.dispatch_event(WindowEvent::PointerReleased {
                position,
                button: PointerEventButton::Left,
            });
            slint::platform::update_timers_and_animations();
            window.draw_if_needed(|_| {});
        }
        window.request_redraw();

        let (w, h) = (s.w as usize, s.h as usize);
        let mut buf = vec![Rgb565Pixel(0); w * h];
        window.draw_if_needed(|r| {
            r.render(&mut buf, w);
        });
        // Wie auf dem Gerät in RGB565 rendern, für das PNG auf 8 Bit pro Farbe erweitern
        let mut rgb = Vec::with_capacity(w * h * 3);
        for p in &buf {
            let v = p.0;
            let (r, g, b) = ((v >> 11) & 31, (v >> 5) & 63, v & 31);
            rgb.extend_from_slice(&[
                (r << 3 | r >> 2) as u8,
                (g << 2 | g >> 4) as u8,
                (b << 3 | b >> 2) as u8,
            ]);
        }
        let path = format!("{out}/{}.png", s.file);
        let f = std::io::BufWriter::new(std::fs::File::create(&path).expect("PNG anlegen"));
        let mut enc = png::Encoder::new(f, s.w, s.h);
        enc.set_color(png::ColorType::Rgb);
        enc.set_depth(png::BitDepth::Eight);
        enc.write_header()
            .and_then(|mut wr| wr.write_image_data(&rgb))
            .expect("PNG schreiben");
        println!("{path}");
    }
}
