//! FRN-Protokoll gegen einen kleinen Test-Server im Speicher – dieselben Fälle wie im N8-Client
//! (test/frn_client_test.dart dort) und in test/test_frn.c.

use n8_core::frn::{Client, Event, Host, Login, Reconnect, State, Tx};
use n8_core::gsm::{Encoder, PACKET_BYTES, PACKET_SAMPLES};

#[derive(Default)]
struct Srv {
    inp: Vec<u8>,
    voice_packets: usize,
    cmds: Vec<Vec<u8>>,
    // Ereignisse
    stations: usize,
    rooms: usize,
    texts: usize,
    rx_start: usize,
    rx_audio: usize,
    rx_end: usize,
    tx_on: usize,
    errors: usize,
    rx_index: u16,
    text: String,
    from: String,
    fatal: bool,
}

impl Host for Srv {
    fn send(&mut self, d: &[u8]) {
        self.inp.extend_from_slice(d);
    }
    fn event(&mut self, e: Event<'_>) {
        match e {
            Event::State { fatal, .. } => self.fatal = fatal,
            Event::Stations => self.stations += 1,
            Event::Rooms => self.rooms += 1,
            Event::Text { from_id, text, .. } => {
                self.texts += 1;
                self.text = text.into();
                self.from = from_id.into();
            }
            Event::RxStart { index } => {
                self.rx_start += 1;
                self.rx_index = index;
            }
            Event::RxAudio { .. } => self.rx_audio += 1,
            Event::RxEnd => self.rx_end += 1,
            Event::Tx { tx: Tx::On, .. } => self.tx_on += 1,
            Event::Tx { .. } => {}
            Event::Info { level, .. } => {
                if level == 2 {
                    self.errors += 1
                }
            }
        }
    }
}

impl Srv {
    /// Vom Client gesendete Zeilen auswerten (TX1 + 325 Byte Sprache zählen)
    fn drain(&mut self) {
        let mut pos = 0;
        while let Some(nl) = self.inp[pos..].iter().position(|&b| b == b'\n') {
            let mut line = &self.inp[pos..pos + nl];
            if line.last() == Some(&b'\r') {
                line = &line[..line.len() - 1];
            }
            let line = line.to_vec();
            pos += nl + 1;
            if line == b"TX1" {
                self.voice_packets += 1;
                pos += PACKET_BYTES;
                continue;
            }
            if line == b"P" {
                continue;
            }
            self.cmds.push(line);
        }
        self.inp.drain(..pos);
    }
    fn has_cmd(&self, prefix: &[u8]) -> bool {
        self.cmds.iter().any(|c| c.starts_with(prefix))
    }
}

struct T {
    cl: Client,
    srv: Srv,
    now: u32,
    access: &'static str,
}

impl T {
    fn setup(access: &'static str) -> T {
        let mut t = T {
            cl: Client::new(),
            srv: Srv::default(),
            now: 1000,
            access,
        };
        let l = Login {
            host: "127.0.0.1".into(),
            port: 10024,
            email: "daniel@example.org".into(),
            password: "geheim".into(),
            callsign: "DO1ADN".into(),
            name: "Daniel".into(),
            band: "PC Only".into(),
            description: "N8 WalkiTalki".into(),
            country: "Germany".into(),
            city: "Minden - JO42".into(),
            room: "Test".into(),
        };
        t.cl.begin(&mut t.srv, &l, t.now);
        t
    }
    fn feed(&mut self, d: &[u8]) -> Result<(), Reconnect> {
        self.cl.feed(&mut self.srv, d, self.now)
    }
    fn login_ok(&mut self) -> Result<(), Reconnect> {
        let r = format!(
            "2014003\r\n<MT>Willkommen</MT><SV>4.15.0</SV><AL>{}</AL><BN>backup.example</BN><BP>10025</BP><ID>me1</ID><NT>Test</NT>\r\n",
            self.access
        );
        self.feed(r.as_bytes())
    }
    fn list(&mut self, kind: u8, lines: &[&[u8]]) {
        let mut b = vec![kind];
        b.extend_from_slice(format!("{}\r\n", lines.len()).as_bytes());
        for l in lines {
            b.extend_from_slice(l);
            b.extend_from_slice(b"\r\n");
        }
        self.feed(&b).unwrap();
    }
    fn clients(&mut self, talker: u16) {
        let l: [&[u8]; 3] = [
            b"<S>0</S><M>0</M><NN>Germany</NN><CT>Minden - JO42</CT><BC>PC Only</BC><CL>2</CL><ON>DO1ADN, Daniel</ON><ID>me1</ID><DS>N8</DS><IP>ip1</IP>",
            b"<S>2</S><M>1</M><NN>Germany</NN><CT>Bielefeld - Mitte</CT><BC>446.00625FM CTC88.5</BC><CL>1</CL><ON>DL2XYZ, Anke</ON><ID>c2</ID><DS></DS><IP>ip2</IP>",
            b"<S>0</S><M>0</M><NN>Germany</NN><CT>L\xFCbbecke</CT><BC>PC Only</BC><CL>2</CL><ON>DF3OPS, J\xFCrgen</ON><ID>c3</ID><DS></DS><IP>ip3</IP>",
        ];
        let mut b = vec![3u8];
        b.extend_from_slice(&talker.to_be_bytes());
        b.extend_from_slice(b"3\r\n");
        for x in l {
            b.extend_from_slice(x);
            b.extend_from_slice(b"\r\n");
        }
        self.feed(&b).unwrap();
    }
    fn voice(&mut self, index: u16) {
        let mut b = vec![2u8];
        b.extend_from_slice(&index.to_be_bytes());
        let mut tone = [0i16; PACKET_SAMPLES];
        for (i, s) in tone.iter_mut().enumerate() {
            *s = if i % 16 < 8 { 6000 } else { -6000 };
        }
        let mut pkt = [0u8; PACKET_BYTES];
        Encoder::new().encode_packet(&tone, &mut pkt);
        b.extend_from_slice(&pkt);
        // in zwei Teilen, wie über TCP üblich
        self.feed(&b[..100]).unwrap();
        self.feed(&b[100..]).unwrap();
    }
}

#[test]
fn frn_ablauf() {
    // Anmeldung, Räume und Stationsliste
    let mut t = T::setup("OK");
    t.srv.drain();
    assert!(
        t.srv.has_cmd(b"CT:<VX>2014003</VX><EA>daniel@example.org</EA><PW>geheim</PW><ON>DO1ADN, Daniel</ON><CL>2</CL>"),
        "Anmeldezeile im FRN-Format"
    );
    assert!(
        String::from_utf8_lossy(&t.srv.cmds[0]).contains("<NT>Test</NT>"),
        "Raum in der Anmeldung"
    );
    assert!(
        t.login_ok().is_ok() && t.cl.state == State::Online,
        "Anmeldung angenommen"
    );
    assert!(
        t.cl.own_id == "me1" && t.cl.backup_host == "backup.example" && t.cl.backup_port == 10025
    );
    t.srv.drain();
    assert!(t.srv.has_cmd(b"RX0"), "RX0 nach der Anmeldung");
    t.list(5, &[b"Test", b"Nachtschicht"]);
    assert!(
        t.srv.rooms == 1 && t.cl.rooms.len() == 2 && t.cl.rooms[1] == "Nachtschicht",
        "Räume"
    );
    t.clients(0);
    assert!(
        t.srv.stations == 1 && t.cl.stations.len() == 3,
        "Stationsliste"
    );
    let s = &t.cl.stations[1];
    assert!(
        s.callsign == "DL2XYZ" && s.name == "Anke",
        "Rufzeichen und Name getrennt"
    );
    assert!(
        s.muted && s.status == '2' && s.kind == '1' && s.ip == "ip2",
        "Status, stumm, Typ, IP"
    );
    assert!(
        t.cl.stations[2].name == "Jürgen" && t.cl.stations[2].city == "Lübbecke",
        "Umlaute (Latin-1 → UTF-8)"
    );
    assert_eq!(t.cl.station_by_index(2).unwrap().callsign, "DL2XYZ");
    assert_eq!(t.cl.station_by_id("c3").unwrap().callsign, "DF3OPS");

    // Empfang
    t.voice(2);
    t.voice(2);
    assert!(
        t.srv.rx_start == 1 && t.srv.rx_index == 2 && t.srv.rx_audio == 2,
        "Sprache: Beginn, Sprecher, zwei Pakete"
    );
    t.now += 1000;
    t.cl.tick(&mut t.srv, t.now).unwrap();
    assert_eq!(
        t.srv.rx_end, 1,
        "Ende des Durchgangs nach Zeitüberschreitung"
    );

    // Text
    t.list(4, &[b"c2", b"Hallo <b>Runde</b> \xE4\xF6\xFC", b"A"]);
    assert!(
        t.srv.texts == 1 && t.srv.from == "c2" && t.srv.text == "Hallo Runde äöü",
        "Text ohne HTML, mit Umlauten"
    );
    t.srv.cmds.clear();
    t.cl.send_text(&mut t.srv, "Grüße <an> alle", "");
    t.srv.drain();
    assert!(
        t.srv.has_cmd(b"TM:<ID></ID><MS>Gr\xFC\xDFe  an  alle</MS>"),
        "Text senden (Latin-1, ohne < >)"
    );

    // Senden: TX0, Freigabe, TX1 + 325 Byte, RX0
    t.srv.cmds.clear();
    t.srv.voice_packets = 0;
    t.cl.tx_begin(&mut t.srv);
    let z = [0i16; 2500];
    t.cl.tx_audio(&mut t.srv, &z[..800]); // vor der Freigabe: wird vorgehalten
    t.srv.drain();
    assert!(
        t.srv.has_cmd(b"TX0") && t.srv.voice_packets == 0,
        "TX0, noch keine Sprache vor der Freigabe"
    );
    t.feed(&[1, 0, 1]).unwrap();
    assert!(t.srv.tx_on == 1 && t.cl.tx == Tx::On, "Sendefreigabe");
    t.cl.tx_audio(&mut t.srv, &z);
    t.cl.tx_end(&mut t.srv);
    t.srv.drain();
    assert_eq!(
        t.srv.voice_packets, 3,
        "800 + 2500 Samples = 2 volle Pakete + aufgefüllter Rest"
    );
    assert!(t.srv.has_cmd(b"RX0") && t.cl.tx == Tx::Idle, "RX0 am Ende");

    // Keine Freigabe
    t.cl.tx_begin(&mut t.srv);
    t.now += 3500;
    let _ = t.cl.tick(&mut t.srv, t.now);
    assert_eq!(t.cl.tx, Tx::Idle, "ohne Freigabe nach 3 s abgebrochen");

    // Unbekannter Pakettyp
    assert_eq!(
        t.feed(&[77]),
        Err(Reconnect),
        "unbekannter Pakettyp → neu verbinden"
    );
}

#[test]
fn falsches_passwort() {
    let mut t = T::setup("WRONG");
    assert!(
        t.login_ok().is_err() && t.cl.state == State::Error && t.srv.fatal && t.srv.errors == 1
    );
}

#[test]
fn spaete_freigabe_sendet_vorrat() {
    let mut t = T::setup("OK");
    t.login_ok().unwrap();
    t.srv.drain();
    t.srv.cmds.clear();
    t.cl.tx_begin(&mut t.srv);
    t.cl.tx_audio(&mut t.srv, &[0i16; 2000]);
    t.cl.tx_end(&mut t.srv); // Taste los, bevor die Freigabe da ist
    t.feed(&[1, 0, 1]).unwrap();
    t.srv.drain();
    assert_eq!(t.srv.voice_packets, 2, "Vorrat nach der Freigabe gesendet");
    assert!(t.srv.has_cmd(b"RX0") && t.cl.tx == Tx::Idle);
}
