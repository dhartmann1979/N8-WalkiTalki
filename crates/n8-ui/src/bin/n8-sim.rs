//! PC-Simulator der Slint-Oberfläche: rendert Szenen mit demselben Software-Renderer wie das Gerät
//! und speichert sie als PNG.
//!
//! Aufruf: `cargo run --release --features sim --bin n8-sim -- [Zielordner]`

use n8_ui::{scope, theme, App, ChatLine, Look, RadioState, Station, M};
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
    for (i, name) in ["bernstein", "gruen", "oled", "feldfunk", "arktis", "roehre"]
        .iter()
        .enumerate()
    {
        v.push(Scene {
            skin: i + 1,
            ..sc(leak(format!("design-{name}")), 320, 240, St::Rx)
        });
    }
    v.push(Scene {
        preset: 1,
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
        ui.set_ptt_key(if s.ptt_key { "Taste".into() } else { "".into() });
        ui.set_wifi(s.state != St::Offline);
        ui.set_wifi_bars(if s.state == St::Offline { 0 } else { 3 });
        ui.set_chat_enabled(s.chat);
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
        window.set_size(slint::PhysicalSize::new(s.w, s.h));
        window.request_redraw();
        slint::platform::update_timers_and_animations();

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
